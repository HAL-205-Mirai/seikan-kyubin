#include "Delivery/Orders/NoContactRule.h"

UNoContactRule::UNoContactRule()
{
	Hud.PickupBannerText = NSLOCTEXT("SeikanKyubin", "NoContactPickupBanner", "グルメ便 配達開始");
	Hud.FailedDeliveryBannerText = NSLOCTEXT("SeikanKyubin", "NoContactFailedDeliveryBanner", "グルメ便：こぼれちゃった！");
	Hud.IntroFormat = NSLOCTEXT("SeikanKyubin", "NoContactIntro", "衝突厳禁");
	Hud.TitleFormat = NSLOCTEXT("SeikanKyubin", "NoContactTitle", "ぶつからずに届けよう！");
	Hud.FailedText = NSLOCTEXT("SeikanKyubin", "NoContactFailed", "グルメ便：こぼれちゃった！");
}

FHudSpeedRequirement UNoContactRule::HudRequirement() const
{
	FHudSpeedRequirement Requirement;
	Requirement.bActive = true;
	Requirement.bArming = IsArming();
	Requirement.bFailed = HasFailed();
	Requirement.bTextOnly = true;
	Requirement.IntroText = Hud.IntroFormat;
	Requirement.TitleText = Hud.TitleFormat;
	Requirement.FailedText = Hud.FailedText;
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
