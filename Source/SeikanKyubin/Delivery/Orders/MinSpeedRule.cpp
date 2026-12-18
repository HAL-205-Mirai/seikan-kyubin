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
		if (State.SinceBeginS >= Params.ArmDelayS)
		{
			State.Phase = bAbove ? EPhase::Above : EPhase::Below;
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

UMinSpeedRule::UMinSpeedRule()
{
	Hud.TitleFormat = NSLOCTEXT("SeikanKyubin", "MinSpeedTitle", "冷凍便：{0} km/h以上を維持");
}

FHudSpeedRequirement UMinSpeedRule::HudRequirement() const
{
	FHudSpeedRequirement Requirement;
	Requirement.bFailed = State.Phase == MinSpeedRule::EPhase::Failed;
	if (State.Phase == MinSpeedRule::EPhase::Below)
	{
		Requirement.GraceLeftS = MinSpeedRule::GraceLeftS(State, GetParams());
	}
	Requirement.TitleText = FText::Format(Hud.TitleFormat, FText::AsNumber(FMath::RoundToInt(MinSpeedMs)));
	return Requirement;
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
