#include "Ship/SeikanShipPawn.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "World/SolarSystemActor.h"

ASeikanShipPawn::ASeikanShipPawn()
{
	ShipModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipModel"));
	ShipModel->SetupAttachment(GetVisualRoot());
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);

	CargoMuzzle = CreateDefaultSubobject<USceneComponent>(TEXT("CargoMuzzle"));
	CargoMuzzle->SetupAttachment(GetBody());

	WingTipLeft = CreateDefaultSubobject<USceneComponent>(TEXT("WingTipLeft"));
	WingTipLeft->SetupAttachment(GetVisualRoot());

	WingTipRight = CreateDefaultSubobject<USceneComponent>(TEXT("WingTipRight"));
	WingTipRight->SetupAttachment(GetVisualRoot());
}

void ASeikanShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Construction writes the authored values onto the components, so a Blueprint only tunes the four properties.
	ShipModel->SetStaticMesh(ShipModelMesh);
	ShipModel->SetRelativeTransform(ShipModelTransform);
	CargoMuzzle->SetRelativeLocation(CargoMuzzleOffset);
	WingTipRight->SetRelativeLocation(WingTipRightOffset);
	// The left wing tip is the right one mirrored across the model's centre plane.
	WingTipLeft->SetRelativeLocation(FVector(WingTipRightOffset.X, -WingTipRightOffset.Y, WingTipRightOffset.Z));
}

ASeikanShipPawn* ASeikanShipPawn::GetPlayerShip(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? Cast<ASeikanShipPawn>(PlayerController->GetPawn()) : nullptr;
}

FTransform ASeikanShipPawn::GetCargoMuzzleTransform() const
{
	return CargoMuzzle ? CargoMuzzle->GetComponentTransform() : FTransform::Identity;
}

float ASeikanShipPawn::GetSystemRadiusM() const
{
	ASolarSystemActor* SolarSystem = CachedSolarSystem.Get();
	if (!IsValid(SolarSystem))
	{
		SolarSystem = nullptr;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ASolarSystemActor> It(World); It; ++It)
			{
				SolarSystem = *It;
				break;
			}
		}
		CachedSolarSystem = SolarSystem;
	}

	// The HUD reads metres, like the rest of the gameplay-facing values; the world is in centimetres.
	const FVector Centre = SolarSystem ? SolarSystem->GetActorLocation() : FVector::ZeroVector;
	return static_cast<float>(FVector::Dist(GetActorLocation(), Centre) / 100.0);
}
