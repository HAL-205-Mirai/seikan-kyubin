#include "Ship/SKKBShipModelMotionComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"

namespace
{
	/** The dish's yoke: above this pitch it hits the yoke, so the tuning's limits are clamped here. */
	constexpr float SKKBMotionDishPitchLimitDeg = 68.f;

	/** The details panel's range for the spring's two fields; a hand-edited asset is clamped to the same range. */
	constexpr float SKKBMotionWingFrequencyMinHz = 0.1f;
	constexpr float SKKBMotionWingFrequencyMaxHz = 10.f;
	constexpr float SKKBMotionWingDampingMin = 0.05f;
	constexpr float SKKBMotionWingDampingMax = 3.f;

	/** A hand edit can bypass the details panel's limits; a negative or non-finite value must not invert or blow up a spring. */
	float SKKBMotionNonNegative(const float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Max(0.f, Value) : 0.f;
	}

	/** A finite value clamped into the panel's range; a non-finite hand edit takes the range's safe (lower) end. */
	float SKKBMotionClamp(const float Value, const float Min, const float Max)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Min;
	}

	/** The pitch limits stay inside the yoke's range; the details panel clamps, but a hand-edited asset may not. */
	float SKKBMotionDishPitchDeg(const float Value)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, SKKBMotionDishPitchLimitDeg) : 0.f;
	}
}

FSKKBWingSwingParams SKKBMakeWingSwingParams(const USKKBShipTuning& Numbers)
{
	FSKKBWingSwingParams Params;
	Params.MaxDeg = SKKBMotionNonNegative(Numbers.WingSwingMaxDeg);
	Params.GainDegPerMs2 = SKKBMotionNonNegative(Numbers.WingSwingGainDegPerMs2);
	Params.FrequencyHz = SKKBMotionClamp(Numbers.WingSwingFrequencyHz, SKKBMotionWingFrequencyMinHz, SKKBMotionWingFrequencyMaxHz);
	Params.DampingRatio = SKKBMotionClamp(Numbers.WingSwingDampingRatio, SKKBMotionWingDampingMin, SKKBMotionWingDampingMax);
	return Params;
}

USKKBShipModelMotionComponent::USKKBShipModelMotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the flight's own tick, which moves the body and the visual root the wings read.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void USKKBShipModelMotionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		AddTickPrerequisiteActor(Owner);
	}
	RadarTimeS = 0.0;
	ResetMotion();
}

void USKKBShipModelMotionComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	StepMotion(DeltaTime);
}

void USKKBShipModelMotionComponent::StepMotion(const float Dt)
{
	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	// !(Dt > 0) rejects a NaN frame time too, and an infinite one passes it; either must not reach the radar's time
	// (which would stay infinite) or the wings' history.
	if (!Ship || !(Dt > 0.f) || !FMath::IsFinite(Dt))
	{
		return;
	}
	const USKKBShipTuning* Numbers = Ship->GetShipNumbers();
	if (!Numbers)
	{
		return;
	}

	// The model's frame this step: the visual root's world transform carries the ship's motion and bank. A wing's
	// reference point comes from its rest transform, so the swing written to one wing cannot feed either measurement.
	const USceneComponent* VisualRoot = Ship->GetVisualRoot();
	const FTransform RootWorld = VisualRoot ? VisualRoot->GetComponentTransform() : FTransform::Identity;
	const FVector Up = RootWorld.GetUnitAxis(EAxis::Z);
	const FSKKBWingSwingParams Params = SKKBMakeWingSwingParams(*Numbers);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		StepWing(Side, RootWorld, Up, Dt, Params);
	}

	// The radar's phase advances with the game even while both its parts are empty; only its parts' rotations skip.
	RadarTimeS += static_cast<double>(Dt);
	const float YawSpeedDegS = FMath::IsFinite(Numbers->DishYawSpeedDegS) ? Numbers->DishYawSpeedDegS : 0.f;
	const float PitchPeriodS = FMath::IsFinite(Numbers->DishPitchPeriodS) ? Numbers->DishPitchPeriodS : 0.f;
	DishYawDeg = SKKBDishMotion::YawDeg(RadarTimeS, YawSpeedDegS);
	DishPitchDeg = SKKBDishMotion::PitchDeg(RadarTimeS, SKKBMotionDishPitchDeg(Numbers->DishPitchMinDeg),
		SKKBMotionDishPitchDeg(Numbers->DishPitchMaxDeg), PitchPeriodS);
	if (UStaticMeshComponent* DishBaseComponent = Ship->GetPartComponent(ESKKBShipPart::DishBase))
	{
		if (Ship->GetPartMesh(ESKKBShipPart::DishBase))
		{
			DishBaseComponent->SetRelativeRotation(FRotator(0.f, DishYawDeg, 0.f));
		}
	}
	if (UStaticMeshComponent* DishComponent = Ship->GetPartComponent(ESKKBShipPart::Dish))
	{
		if (Ship->GetPartMesh(ESKKBShipPart::Dish))
		{
			// UE positive roll sends +Y toward -Z, and the dish faces +Y: raising the dish is a negative roll.
			DishComponent->SetRelativeRotation(FRotator(0.f, 0.f, -DishPitchDeg));
		}
	}

	LastStepDt = Dt;
	++StepCount;
}

void USKKBShipModelMotionComponent::ResetMotion()
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		WingSwings[Side].Reset();
	}
	ResetMeasurement();
	WriteWingRotations();
}

void USKKBShipModelMotionComponent::ResetMeasurement()
{
	// The history only: the angles, the radar's time and the last step's telemetry stay, so a model edit leaves the
	// wing where it is and the next two steps just measure nothing.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		WingPointAccels[Side].Reset();
		WingAccelUpMs2[Side] = 0.f;
	}
}

void USKKBShipModelMotionComponent::StepWing(const int32 Side, const FTransform& RootWorld, const FVector& Up,
	const float Dt, const FSKKBWingSwingParams& Params)
{
	const ESKKBShipPart Part = Side == 0 ? ESKKBShipPart::WingLeft : ESKKBShipPart::WingRight;
	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	UStaticMeshComponent* Component = Ship ? Ship->GetPartComponent(Part) : nullptr;
	const UStaticMesh* Mesh = Ship ? Ship->GetPartMesh(Part) : nullptr;
	if (!Component || !Mesh)
	{
		// An empty part is hidden and still; dropping its history means a mesh that comes back measures from rest.
		WingSwings[Side].Reset();
		WingPointAccels[Side].Reset();
		WingAccelUpMs2[Side] = 0.f;
		return;
	}

	// The wing's reference point: where the part hangs at rest, carried by the model's current world transform. The
	// rest transform keeps the wing's own swing out of the measurement.
	const FVector ReferencePointCm = RootWorld.TransformPosition(
		Ship->ComputePartRestTransform(Part).TransformPosition(Mesh->GetBounds().Origin));
	const FVector AccelMs2 = WingPointAccels[Side].Step(ReferencePointCm, Dt);
	WingAccelUpMs2[Side] = static_cast<float>(FVector::DotProduct(AccelMs2, Up));
	WingSwings[Side].Step(WingAccelUpMs2[Side], Dt, Params);

	// UE pitch lifts +X: the left wing's outward tip is +X and takes +Angle, the right wing's is -X and takes -Angle.
	Component->SetRelativeRotation(
		FRotator(Side == 0 ? WingSwings[Side].AngleDeg : -WingSwings[Side].AngleDeg, 0.f, 0.f));
}

void USKKBShipModelMotionComponent::WriteWingRotations()
{
	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const ESKKBShipPart Part = Side == 0 ? ESKKBShipPart::WingLeft : ESKKBShipPart::WingRight;
		UStaticMeshComponent* Component = Ship->GetPartComponent(Part);
		if (Component && Ship->GetPartMesh(Part))
		{
			Component->SetRelativeRotation(
				FRotator(Side == 0 ? WingSwings[Side].AngleDeg : -WingSwings[Side].AngleDeg, 0.f, 0.f));
		}
	}
}

float USKKBShipModelMotionComponent::GetWingAngleDeg(const bool bLeft) const
{
	return WingSwings[bLeft ? 0 : 1].AngleDeg;
}

float USKKBShipModelMotionComponent::GetWingAccelUpMs2(const bool bLeft) const
{
	return WingAccelUpMs2[bLeft ? 0 : 1];
}

float USKKBShipModelMotionComponent::GetLastStepDt() const
{
	return LastStepDt;
}

int64 USKKBShipModelMotionComponent::GetStepCount() const
{
	return StepCount;
}

float USKKBShipModelMotionComponent::GetDishYawDeg() const
{
	return DishYawDeg;
}

float USKKBShipModelMotionComponent::GetDishPitchDeg() const
{
	return DishPitchDeg;
}
