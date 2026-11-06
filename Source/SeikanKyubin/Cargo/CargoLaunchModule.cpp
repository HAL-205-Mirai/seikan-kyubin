#include "Cargo/CargoLaunchModule.h"

#include "Cargo/CargoRing.h"
#include "Cargo/CargoTargetingComponent.h"
#include "EnhancedInputComponent.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Ship/SeikanShipPawn.h"
#include "World/PlanetActor.h"

FVector UCargoLaunchModule::GetAimPoint() const
{
	const AFlightShipPawn* Ship = CastChecked<AFlightShipPawn>(GetOwner());
	const double DistanceCm = AimDistanceM * 100.0;
	const AFCSPlayerController* Controller = Cast<AFCSPlayerController>(Ship->GetController());
	if (Controller && Controller->IsAimHeld())
	{
		FVector Eye;
		FRotator View;
		Controller->GetPlayerViewPoint(Eye, View);
		return Eye + View.Vector() * DistanceCm;
	}
	const USceneComponent* Visual = Ship->GetVisualRoot();
	return Visual->GetComponentLocation() + Visual->GetForwardVector() * DistanceCm;
}

TArray<FVector> UCargoLaunchModule::GetVolleyAimPoints() const
{
	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	TArray<FCargoTarget> Targets = Ship ? Ship->GetTargetingComponent()->GetTargets() : TArray<FCargoTarget>();
	Targets.StableSort([](const FCargoTarget& A, const FCargoTarget& B) { return A.IsLocked() && !B.IsLocked(); });

	// The cone is about the ship's line to the planet; the cargo leaves from the ring a few metres off, close enough.
	const FVector Origin = Ship ? Ship->GetActorLocation() : FVector::ZeroVector;
	const float SpreadHalfAngleRad = FMath::DegreesToRadians(AcquiringSpreadDeg);
	TArray<FVector> AimPoints;
	for (const FCargoTarget& Target : Targets)
	{
		if (const APlanetActor* Planet = Target.Planet.Get())
		{
			const FVector Centre = Planet->GetActorLocation();
			const FVector ToCentre = Centre - Origin;
			AimPoints.Add(Target.IsLocked()
				? Centre
				: Origin + FMath::VRandCone(ToCentre.GetSafeNormal(), SpreadHalfAngleRad) * ToCentre.Size());
		}
	}
	if (AimPoints.IsEmpty())
	{
		return { GetAimPoint() };
	}
	return AimPoints;
}

void UCargoLaunchModule::BindShipInput_Implementation(UEnhancedInputComponent* Input)
{
	if (LaunchAction)
	{
		Input->BindAction(LaunchAction, ETriggerEvent::Triggered, this, &UCargoLaunchModule::QueueVolley);
	}
}

void UCargoLaunchModule::QueueVolley()
{
	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	if (ACargoRing* Ring = Ship ? Ship->GetCargoRing() : nullptr)
	{
		Ring->QueueVolley(GetVolleyAimPoints());
	}
}
