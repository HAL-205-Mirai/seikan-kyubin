#include "Delivery/Presentation/CargoHandoverMotionComponent.h"

#include "Algo/Count.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "Engine/World.h"
#include "FlightCoreMath.h"
#include "FlightShipPawn.h"
#include "Stellar/Planet.h"

UCargoHandoverMotionComponent::UCargoHandoverMotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UCargoHandoverMotionComponent::Play(const USpinHandoverMotion& Motion, UStaticMeshComponent* CargoMesh, APlanet* Planet,
	FGameplayTag InCargoTypeId)
{
	EndSpin();
	const AFlightShipPawn* Ship = GetShip();
	const USceneComponent* VisualRoot = Ship->GetVisualRoot();
	const FQuat ControlFrame = FlightCoreMath::ControlToWorld(VisualRoot->GetComponentQuat(), Ship->GetBodyParams());
	const FVector PlanetDirection = ControlFrame.UnrotateVector(Planet->GetActorLocation() - VisualRoot->GetComponentLocation());
	// Roll right is negative about the nose.
	SpinPlan = HandoverMotion::PlanSpin(FVector::UpVector, PlanetDirection, -FVector::ForwardVector, Motion);

	CurrentMotion = &Motion;
	Cargo = CargoMesh;
	TargetPlanet = Planet;
	CargoTypeId = InCargoTypeId;
	++PlaySerial;
	ElapsedRealS = 0.f;
	LastSpinAngleDeg = 0.f;
	const float TriggerS = HandoverMotion::SpinTimeAtAngleS(Motion, SpinPlan.TriggerAngleDeg);
	CargoTravelDueS = HandoverMotion::CargoTravelStartS(Motion, SpinPlan);
	CargoTravelStartS.Reset();
	bCargoTravelDone = false;
	CargoAttachTransform = CargoMesh->GetRelativeTransform();
	if (Motion.CargoTravel == ECargoTravel::FromSurface)
	{
		CargoMesh->SetVisibility(false, true);
	}
	SetComponentTickEnabled(true);
	UE_LOG(LogSpecialCargo, Log, TEXT("Handover motion %s started at %s: control axis %s, wind-up %.0f deg, trigger at %.0f deg (%.2f s), cargo travels from %.2f s"),
		*Motion.GetName(), *Planet->GetName(), *SpinPlan.Axis.ToCompactString(), Motion.WindUpDeg, SpinPlan.TriggerAngleDeg, TriggerS, CargoTravelDueS);
	OnSpinStarted.Broadcast(Motion, SpinPlan, Planet);
}

bool UCargoHandoverMotionComponent::IsPickingUp() const
{
	return CurrentMotion && CurrentMotion->CargoTravel == ECargoTravel::FromSurface && !bCargoTravelDone;
}

bool UCargoHandoverMotionComponent::IsCargoRising() const
{
	return IsPickingUp() && CargoTravelStartS.IsSet();
}

int32 UCargoHandoverMotionComponent::PendingSurfaceCount(const FGameplayTag& InCargoTypeId) const
{
	const int32 Flying = Algo::CountIf(FlightsToSurface, [&InCargoTypeId](const FCargoFlightToSurface& Flight) { return Flight.CargoTypeId == InCargoTypeId; });
	const bool bOnSpinningShip = CurrentMotion && CurrentMotion->CargoTravel == ECargoTravel::ToSurface && Cargo && CargoTypeId == InCargoTypeId;
	return Flying + (bOnSpinningShip ? 1 : 0);
}

void UCargoHandoverMotionComponent::EndSpin()
{
	if (CurrentMotion && CurrentMotion->CargoTravel == ECargoTravel::ToSurface && IsValid(Cargo) && TargetPlanet.IsValid())
	{
		LaunchCargoToSurface();
	}
	StopSpin();
}

void UCargoHandoverMotionComponent::Cancel()
{
	StopSpin();
	for (const FCargoFlightToSurface& Flight : FlightsToSurface)
	{
		if (IsValid(Flight.Mesh))
		{
			FCarriedCargoLook::DestroyMeshComponent(Flight.Mesh);
		}
	}
	FlightsToSurface.Reset();
	LastSpinAngleDeg = 0.f;
	SetComponentTickEnabled(false);
	OnCancelled.Broadcast();
}

void UCargoHandoverMotionComponent::StopSpin()
{
	const USpinHandoverMotion* Motion = CurrentMotion.Get();
	if (!Motion)
	{
		return;
	}
	if (IsValid(Cargo))
	{
		if (Motion->CargoTravel == ECargoTravel::ToSurface)
		{
			FCarriedCargoLook::DestroyMeshComponent(Cargo);
		}
		else
		{
			Cargo->SetRelativeTransform(CargoAttachTransform);
			Cargo->SetVisibility(true, true);
		}
	}
	if (AFlightShipPawn* Ship = GetShip())
	{
		Ship->SetVisualRotationOffset(FQuat::Identity);
	}
	UE_LOG(LogSpecialCargo, Log, TEXT("Handover motion %s ended after %.2f s"), *Motion->GetName(), ElapsedRealS);
	CurrentMotion = nullptr;
	Cargo = nullptr;
	TargetPlanet.Reset();
}

void UCargoHandoverMotionComponent::Advance(float RealDeltaS)
{
	// Flights first: a cargo launched by this step's spin starts its travel at alpha 0.
	AdvanceFlightsToSurface(RealDeltaS);
	AdvanceSpin(RealDeltaS);
	if (!IsPlaying())
	{
		SetComponentTickEnabled(false);
	}
}

void UCargoHandoverMotionComponent::AdvanceSpin(float RealDeltaS)
{
	const USpinHandoverMotion* Motion = CurrentMotion.Get();
	if (!Motion)
	{
		return;
	}
	const APlanet* Planet = TargetPlanet.Get();
	if (!Planet)
	{
		Cancel();
		return;
	}
	ElapsedRealS += RealDeltaS;
	const float SpinAngleDeg = HandoverMotion::SpinAngleDeg(*Motion, ElapsedRealS);
	LastSpinAngleDeg = SpinAngleDeg;
	GetShip()->SetVisualRotationOffset(FQuat(SpinPlan.Axis, FMath::DegreesToRadians(SpinAngleDeg)));
	if (!CargoTravelStartS.IsSet() && ElapsedRealS >= CargoTravelDueS)
	{
		CargoTravelStartS = ElapsedRealS;
		if (Motion->CargoTravel == ECargoTravel::ToSurface)
		{
			LaunchCargoToSurface();
			bCargoTravelDone = true;
		}
		else
		{
			Cargo->SetVisibility(true, true);
			OnCargoLeft.Broadcast(*Motion, SurfacePointUnderShip(*Planet), TargetPlanet.Get());
		}
	}
	if (CargoTravelStartS.IsSet() && !bCargoTravelDone)
	{
		RaiseCargoFromSurface(*Planet, HandoverMotion::CargoTravelAlpha(*Motion, ElapsedRealS - CargoTravelStartS.GetValue()));
	}
	if (bCargoTravelDone && SpinAngleDeg >= 360.f)
	{
		StopSpin();
	}
}

void UCargoHandoverMotionComponent::AdvanceFlightsToSurface(float RealDeltaS)
{
	for (int32 Index = FlightsToSurface.Num() - 1; Index >= 0; --Index)
	{
		FCargoFlightToSurface& Flight = FlightsToSurface[Index];
		APlanet* Planet = Flight.Planet.Get();
		if (Planet && IsValid(Flight.Mesh))
		{
			Flight.ElapsedRealS += RealDeltaS;
			const float TravelAlpha = HandoverMotion::CargoTravelAlpha(*Flight.Motion, Flight.ElapsedRealS);
			// Measured from where the planet is now, so an orbiting planet carries the surface point with it.
			const FVector Centre = Planet->GetActorLocation();
			const FVector HitDirection = (Flight.StartLocation - Centre).GetSafeNormal();
			Flight.Mesh->SetWorldLocation(FMath::Lerp(Flight.StartLocation, Centre + HitDirection * Planet->GetBodyRadiusCm(), double(TravelAlpha)));
			if (TravelAlpha < 1.f)
			{
				continue;
			}
			Planet->PlayImpulse(HitDirection);
			const TOptional<float> SinceSpinStartS = Flight.PlaySerial == PlaySerial ? Flight.LaunchedAtSpinS + Flight.ElapsedRealS : TOptional<float>();
			OnCargoArrived.Broadcast(*Flight.Motion, Centre + HitDirection * Planet->GetBodyRadiusCm(), Planet, HitDirection, SinceSpinStartS, Flight.CargoTypeId);
		}
		if (IsValid(Flight.Mesh))
		{
			FCarriedCargoLook::DestroyMeshComponent(Flight.Mesh);
		}
		FlightsToSurface.RemoveAt(Index);
	}
}

void UCargoHandoverMotionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AFlightShipPawn* Ship = GetShip())
	{
		Ship->OnReset.AddDynamic(this, &UCargoHandoverMotionComponent::HandleShipReset);
	}
}

void UCargoHandoverMotionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AFlightShipPawn* Ship = GetShip())
	{
		Ship->OnReset.RemoveDynamic(this, &UCargoHandoverMotionComponent::HandleShipReset);
	}
	Cancel();
	Super::EndPlay(EndPlayReason);
}

void UCargoHandoverMotionComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Advance(GetWorld()->DeltaRealTimeSeconds);
}

void UCargoHandoverMotionComponent::HandleShipReset()
{
	Cancel();
}

AFlightShipPawn* UCargoHandoverMotionComponent::GetShip() const
{
	return Cast<AFlightShipPawn>(GetOwner());
}

void UCargoHandoverMotionComponent::LaunchCargoToSurface()
{
	FCargoFlightToSurface& Flight = FlightsToSurface.AddDefaulted_GetRef();
	Flight.Mesh = Cargo;
	Flight.Motion = CurrentMotion;
	Flight.Planet = TargetPlanet;
	Flight.StartLocation = Cargo->GetComponentLocation();
	Flight.PlaySerial = PlaySerial;
	Flight.LaunchedAtSpinS = ElapsedRealS;
	Flight.CargoTypeId = CargoTypeId;
	Cargo->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Cargo = nullptr;
	OnCargoLeft.Broadcast(*Flight.Motion, Flight.StartLocation, TargetPlanet.Get());
}

void UCargoHandoverMotionComponent::RaiseCargoFromSurface(const APlanet& Planet, float TravelAlpha)
{
	const FVector SurfacePoint = SurfacePointUnderShip(Planet);
	const FVector AttachLocation = Cargo->GetAttachParent()->GetComponentTransform().TransformPosition(CargoAttachTransform.GetLocation());
	Cargo->SetWorldLocation(FMath::Lerp(SurfacePoint, AttachLocation, double(TravelAlpha)));
	if (TravelAlpha >= 1.f)
	{
		Cargo->SetRelativeTransform(CargoAttachTransform);
		bCargoTravelDone = true;
		const FVector ShipLocation = GetShip()->GetVisualRoot()->GetComponentLocation();
		OnCargoArrived.Broadcast(*CurrentMotion, AttachLocation, TargetPlanet.Get(), (ShipLocation - Planet.GetActorLocation()).GetSafeNormal(), ElapsedRealS, CargoTypeId);
	}
}

FVector UCargoHandoverMotionComponent::SurfacePointUnderShip(const APlanet& Planet) const
{
	const FVector Centre = Planet.GetActorLocation();
	return Centre + (GetShip()->GetVisualRoot()->GetComponentLocation() - Centre).GetSafeNormal() * Planet.GetBodyRadiusCm();
}
