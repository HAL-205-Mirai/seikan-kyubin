#include "Delivery/Orders/MinSpeedRule.h"

float MinSpeedRule::GraceLeftS(const FState& State, const FParams& Params)
{
	switch (State.Phase)
	{
	case EPhase::Below:
		return FMath::Max(Params.GraceS - State.BelowS, 0.f);
	case EPhase::Failed:
		return 0.f;
	default:
		return Params.GraceS;
	}
}

bool MinSpeedRule::Step(FState& State, float SpeedMs, float DeltaS, const FParams& Params)
{
	if (State.Phase == EPhase::Failed)
	{
		return false;
	}
	const bool bAbove = SpeedMs >= Params.MinSpeedMs;
	if (State.Phase == EPhase::Arming)
	{
		State.SinceBeginS += DeltaS;
		if (bAbove)
		{
			State.Phase = EPhase::Above;
		}
		else if (State.SinceBeginS >= Params.ArmDelayS)
		{
			State.Phase = EPhase::Below;
			State.BelowS = 0.f;
		}
		return false;
	}
	if (bAbove)
	{
		State.Phase = EPhase::Above;
		State.BelowS = 0.f;
		return false;
	}
	State.Phase = EPhase::Below;
	State.BelowS += DeltaS;
	if (State.BelowS >= Params.GraceS)
	{
		State.Phase = EPhase::Failed;
		return true;
	}
	return false;
}

void UMinSpeedRule::Begin()
{
	State = {};
}

bool UMinSpeedRule::Sample(float SpeedMs, float DeltaS)
{
	return MinSpeedRule::Step(State, SpeedMs, DeltaS, GetParams());
}

bool UMinSpeedRule::HasFailed() const
{
	return State.Phase == MinSpeedRule::EPhase::Failed;
}

MinSpeedRule::FParams UMinSpeedRule::GetParams() const
{
	return { MinSpeedMs, ArmDelaySeconds, GraceSeconds };
}
