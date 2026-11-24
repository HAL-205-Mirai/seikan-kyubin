#include "Delivery/World/ShootingGate.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "Delivery/World/ShootingGateMath.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Flight/Game/SKKBGameState.h"
#include "Ship/SKKBShipPawn.h"

AShootingGate::AShootingGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(RootComponent);
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetGenerateOverlapEvents(false);
	// The ring mesh's front, which is its opening's axis, is local +Y; yaw -90 turns it onto the gate's +X.
	Ring->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RingFinder(
		TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateRing.SM_SKKBWarpGateRing"));
	if (RingFinder.Succeeded())
	{
		Ring->SetStaticMesh(RingFinder.Object);
	}
}

void AShootingGate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const bool bHasRadius = Tuning && Tuning->OpeningRadiusCm > 0.f;
	Ring->SetRelativeScale3D(FVector(bHasRadius ? Tuning->OpeningRadiusCm / RingMeshOpeningRadiusCm : 1.f));
}

void AShootingGate::BeginPlay()
{
	Super::BeginPlay();

	if (UDeliveryRouterComponent* Router = FindRouter())
	{
		Router->RegisterShootingGate(this);
	}
}

void AShootingGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryRouterComponent* Router = FindRouter())
	{
		Router->UnregisterShootingGate(this);
	}
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &AShootingGate::HandleShipReset);
	}
	BoundShip.Reset();
	Super::EndPlay(EndPlayReason);
}

void AShootingGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	if (Ship != BoundShip.Get())
	{
		BindToPlayerShip(Ship);
	}
	if (Ship)
	{
		CheckShipCrossing(*Ship);
	}

#if ENABLE_DRAW_DEBUG
	if (Tuning && !IsActorBeingDestroyed())
	{
		DrawDebugCircle(GetWorld(), GetActorLocation(), Tuning->OpeningRadiusCm, 48, FColor::Cyan, false, -1.f, SDPG_World,
			5.f, GetActorRightVector(), GetActorUpVector(), false);
	}
#endif
}

void AShootingGate::CheckShipCrossing(APawn& Ship)
{
	if (!Tuning)
	{
		if (!bWarnedNoTuning)
		{
			bWarnedNoTuning = true;
			UE_LOG(LogSpecialCargo, Warning, TEXT("Shooting gate %s has no Tuning; it launches nothing"), *GetName());
		}
		return;
	}

	const FVector ShipLocation = Ship.GetActorLocation();
	const FVector SegmentStart = TrackedShip.Get() == &Ship ? LastShipLocation : ShipLocation;
	TrackedShip = &Ship;
	LastShipLocation = ShipLocation;

	const ShootingGateMath::FDisc Disc{ GetActorLocation(), GetActorForwardVector(), Tuning->OpeningRadiusCm };
	const EGateCrossing Crossing = ShootingGateMath::Crossing(SegmentStart, ShipLocation, Disc);
	if (Crossing == EGateCrossing::None)
	{
		return;
	}

	UDeliveryRouterComponent* Router = FindRouter();
	const bool bLaunched = Router && Router->ReportGatePass(&Ship, GetActorLocation());
	UE_LOG(LogSpecialCargo, Log, TEXT("Ship crossed shooting gate %s %s the axis; cargo %s"), *GetName(),
		Crossing == EGateCrossing::AlongAxis ? TEXT("along") : TEXT("against"), bLaunched ? TEXT("launched") : TEXT("not launched"));
}

void AShootingGate::ForgetShipLocation()
{
	TrackedShip.Reset();
}

void AShootingGate::HandleShipReset()
{
	ForgetShipLocation();
}

void AShootingGate::BindToPlayerShip(ASKKBShipPawn* Ship)
{
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &AShootingGate::HandleShipReset);
	}
	BoundShip = Ship;
	if (Ship)
	{
		Ship->OnReset.AddDynamic(this, &AShootingGate::HandleShipReset);
	}
	ForgetShipLocation();
}

UDeliveryRouterComponent* AShootingGate::FindRouter() const
{
	const ASKKBGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ASKKBGameState>() : nullptr;
	return GameState ? GameState->GetDeliveryRouter() : nullptr;
}
