#include "Delivery/Orders/NoContactRule.h"

UNoContactRule::UNoContactRule()
{
	Hud.TitleFormat = NSLOCTEXT("SeikanKyubin", "NoContactTitle", "ぶつからずに届けよう！");
}

FHudSpeedRequirement UNoContactRule::HudRequirement() const
{
	FHudSpeedRequirement Requirement;
	Requirement.bFailed = HasFailed();
	Requirement.TitleText = Hud.TitleFormat;
	return Requirement;
}

void UNoContactRule::Begin()
{
	ElapsedS = 0.f;
	bFailureUnreported = false;
	bFailed = false;
}

bool UNoContactRule::Sample(float SpeedMs, float DeltaS)
{
	if (!bFailed)
	{
		ElapsedS += DeltaS;
	}
	const bool bJustFailed = bFailureUnreported;
	bFailureUnreported = false;
	return bJustFailed;
}

void UNoContactRule::NotifyContact()
{
	// Fails here, not in Sample: a delivery can read the result before the next Sample.
	if (!bFailed && ElapsedS >= ArmDelaySeconds)
	{
		bFailed = true;
		bFailureUnreported = true;
	}
}

bool UNoContactRule::HasFailed() const
{
	return bFailed;
}

bool UNoContactRule::IsArming() const
{
	return !bFailed && ElapsedS < ArmDelaySeconds;
}
