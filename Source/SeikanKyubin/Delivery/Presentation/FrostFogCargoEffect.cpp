#include "Delivery/Presentation/FrostFogCargoEffect.h"

#include "Materials/MaterialInstanceDynamic.h"

float FrostFog::FreezeTarget(const MinSpeedRule::FState& State, const MinSpeedRule::FParams& Params)
{
	if (State.Phase == MinSpeedRule::EPhase::Failed)
	{
		return 1.f;
	}
	if (Params.GraceS <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(1.f - MinSpeedRule::GraceLeftS(State, Params) / Params.GraceS, 0.f, 1.f);
}

float FrostFog::StepFreeze(float Current, float Target, float DeltaS, float ThawSeconds)
{
	if (Target >= Current || ThawSeconds <= 0.f)
	{
		return Target;
	}
	return FMath::Max(Current - DeltaS / ThawSeconds, Target);
}

void UFrostFogCargoEffect::Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule)
{
	Super::Begin(InBody, InRule);
	Freeze01 = 0.f;
	SurfaceMaterial = MakeSlotMaterial(SurfaceSlot);
	if (SurfaceMaterial)
	{
		SurfaceMaterial->SetScalarParameterValue(FrostFogFxParams::Freeze01, Freeze01);
	}
	AddNiagara(Fog);
}

void UFrostFogCargoEffect::Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame)
{
	Super::Advance(DeltaS, Frame);
	const UMinSpeedRule* SpeedRule = Cast<UMinSpeedRule>(Rule);
	if (!SpeedRule)
	{
		return;
	}
	Freeze01 = FrostFog::StepFreeze(Freeze01, FrostFog::FreezeTarget(SpeedRule->GetState(), SpeedRule->GetParams()), DeltaS, ThawSeconds);
	if (IsValid(SurfaceMaterial))
	{
		SurfaceMaterial->SetScalarParameterValue(FrostFogFxParams::Freeze01, Freeze01);
	}
}
