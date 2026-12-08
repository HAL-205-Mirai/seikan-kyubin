#include "Delivery/World/DeliverySite.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/DeliverySiteLook.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/SpecialCargoRun.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Ship/SKKBShipPawn.h"

namespace DeliverySitePrivate
{
	/** First of the three custom primitive data slots the shell material reads as its colour. */
	constexpr int32 ShellColorIndex = 0;
	/** Custom primitive data slot the shell material multiplies its glow by. */
	constexpr int32 ShellFadeIndex = 3;

	/** How far ElapsedS is through DurationS, from 0 to 1; a zero duration is already over. */
	float ShareOf(float ElapsedS, float DurationS)
	{
		return DurationS > 0.f ? FMath::Clamp(ElapsedS / DurationS, 0.f, 1.f) : 1.f;
	}

#if ENABLE_DRAW_DEBUG
	int32 ShowSiteSphere = 0;
	FAutoConsoleVariableRef CVarShowSiteSphere(
		TEXT("skkb.Delivery.ShowSiteSphere"), ShowSiteSphere,
		TEXT("1: draws every delivery site's sphere as a debug sphere, as well as its shell."));
#endif
}

ADeliverySite::ADeliverySite()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));
	Shell->SetupAttachment(GetRootComponent());
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->SetGenerateOverlapEvents(false);
	Shell->SetCanEverAffectNavigation(false);
	Shell->SetCastShadow(false);
	Shell->SetVisibility(false);
}

void ADeliverySite::Initialize(EDeliverySitePurpose InPurpose, float InRadiusCm, FOrderId InOrderId,
	const FDeliveryPlaceRef& InPlace, UOrderBoardComponent* InBoard, UDeliveryRouterComponent* InRouter)
{
	Purpose = InPurpose;
	RadiusCm = InRadiusCm;
	OrderId = InOrderId;
	Place = InPlace;
	Board = InBoard;
	Router = InRouter;
	ApplyShellLook();
}

void ADeliverySite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Dismissal != EDeliverySiteDismissal::None)
	{
		TickDismissal(DeltaSeconds);
		return;
	}
	if (bAppearing)
	{
		TickAppear(DeltaSeconds);
	}
	if (ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
	{
		CheckShipArrival(*Ship);
	}

#if ENABLE_DRAW_DEBUG
	if (!IsActorBeingDestroyed() && (!Look || DeliverySitePrivate::ShowSiteSphere != 0))
	{
		const FColor Color = Purpose == EDeliverySitePurpose::Pickup ? FColor::Green : FColor::Yellow;
		DrawDebugSphere(GetWorld(), GetActorLocation(), RadiusCm, 32, Color, false, -1.f, SDPG_World, 5.f);
	}
#endif
}

void ADeliverySite::CheckShipArrival(APawn& Ship)
{
	if (Dismissal != EDeliverySiteDismissal::None)
	{
		return;
	}
	const FVector ShipLocation = Ship.GetActorLocation();
	const FVector SegmentStart = TrackedShip.Get() == &Ship ? LastShipLocation : ShipLocation;
	TrackedShip = &Ship;
	LastShipLocation = ShipLocation;

	const bool bHit = SpecialCargoRun::SegmentHitsSphere(SegmentStart, ShipLocation, { GetActorLocation(), RadiusCm });
	const bool bJustEntered = bHit && !bShipInside;
	bShipInside = bHit;
	if (!bHit)
	{
		return;
	}
	if (bJustEntered)
	{
		OnShipEntered.Broadcast(*this, Purpose);
	}
	if (Purpose == EDeliverySitePurpose::Pickup)
	{
		if (CanShipHoldOrderCargo(Ship))
		{
			Board->TryPickup(OrderId, &Ship);
		}
		else if (bJustEntered)
		{
			OnPickupRefused.Broadcast(*this);
		}
	}
	else
	{
		Router->ReportShipArrival(&Ship, OrderId, Place);
	}
}

bool ADeliverySite::CanShipHoldOrderCargo(const APawn& Ship) const
{
	const UCargoHoldComponent* Hold = Ship.FindComponentByClass<UCargoHoldComponent>();
	const UDeliveryOrder* Order = Board->FindOrder(OrderId);
	return !Hold || !Order || Hold->CanAccept(Order->GetCargoType());
}

void ADeliverySite::ApplyShellLook()
{
	const UDeliveryOrder* Order = Board ? Board->FindOrder(OrderId) : nullptr;
	const UCargoTypeDefinition* CargoType = Order ? Order->GetCargoType() : nullptr;
	Look = CargoType ? CargoType->SiteLook.Get() : nullptr;
	if (!Look || !Look->Mesh)
	{
		Look = nullptr;
		Shell->SetVisibility(false);
		return;
	}
	Shell->SetStaticMesh(Look->Mesh);
	Shell->SetMaterial(0, Look->Material);
	SetShellRadiusAndFade(RadiusCm, 1.f);
	const FLinearColor& Color = Purpose == EDeliverySitePurpose::Pickup ? Look->PickupColor : Look->DropoffColor;
	Shell->SetCustomPrimitiveDataVector3(DeliverySitePrivate::ShellColorIndex, FVector(Color.R, Color.G, Color.B));
	Shell->SetVisibility(true);
}

void ADeliverySite::Appear(float FromRadiusCm)
{
	if (!Look)
	{
		return;
	}
	bAppearing = true;
	AnimationElapsedS = 0.f;
	AnimationFromRadiusCm = FromRadiusCm;
	SetShellRadiusAndFade(FromRadiusCm, 0.f);
}

void ADeliverySite::Dismiss(EDeliverySiteDismissal Kind)
{
	OnDismissed.Broadcast(*this, Kind);
	if (!Look)
	{
		Destroy();
		return;
	}
	Dismissal = Kind;
	bAppearing = false;
	AnimationElapsedS = 0.f;
	AnimationFromRadiusCm = ShellRadiusCm;
	AnimationFromFade = ShellFade;
}

void ADeliverySite::TickAppear(float DeltaSeconds)
{
	AnimationElapsedS += DeltaSeconds;
	const float Alpha = DeliverySitePrivate::ShareOf(AnimationElapsedS, Look->AppearDurationS);
	SetShellRadiusAndFade(FMath::InterpEaseOut(AnimationFromRadiusCm, RadiusCm, Alpha, 2.f), Alpha);
	bAppearing = Alpha < 1.f;
}

void ADeliverySite::TickDismissal(float DeltaSeconds)
{
	AnimationElapsedS += DeltaSeconds;
	const bool bSuccess = Dismissal == EDeliverySiteDismissal::Success;
	const float Alpha = DeliverySitePrivate::ShareOf(AnimationElapsedS, bSuccess ? Look->SuccessDurationS : Look->DroppedDurationS);
	if (Alpha >= 1.f)
	{
		Destroy();
		return;
	}
	const float HoldShare = bSuccess ? Look->SuccessHoldShare : 0.f;
	const float FadeOutAlpha = FMath::Clamp((Alpha - HoldShare) / (1.f - HoldShare), 0.f, 1.f);
	const float ToRadiusCm = bSuccess ? RadiusCm * Look->SuccessRadiusScale : AnimationFromRadiusCm;
	SetShellRadiusAndFade(FMath::InterpEaseOut(AnimationFromRadiusCm, ToRadiusCm, Alpha, 2.f),
		AnimationFromFade * (1.f - FadeOutAlpha));
}

void ADeliverySite::SetShellRadiusAndFade(float InShellRadiusCm, float InShellFade)
{
	ShellRadiusCm = InShellRadiusCm;
	ShellFade = InShellFade;
	Shell->SetRelativeScale3D(FVector(ShellRadiusCm / Look->Mesh->GetBounds().BoxExtent.X));
	Shell->SetCustomPrimitiveDataFloat(DeliverySitePrivate::ShellFadeIndex, ShellFade);
}

void ADeliverySite::ForgetShipLocation()
{
	TrackedShip.Reset();
}
