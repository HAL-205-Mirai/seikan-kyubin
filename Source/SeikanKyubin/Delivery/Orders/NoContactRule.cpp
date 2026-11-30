#include "Delivery/Orders/NoContactRule.h"

UNoContactRule::UNoContactRule()
{
	Hud.PickupBannerText = NSLOCTEXT("SeikanKyubin", "NoContactPickupBanner", "グルメ便開始");
	Hud.FailedDeliveryBannerText = NSLOCTEXT("SeikanKyubin", "NoContactFailedDeliveryBanner", "納品：こぼれちゃった");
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
	bContactPending = false;
	bFailed = false;
}

bool UNoContactRule::Sample(float SpeedMs, float DeltaS)
{
	if (bFailed)
	{
		return false;
	}
	ElapsedS += DeltaS;
	if (!bContactPending)
	{
		return false;
	}
	bContactPending = false;
	bFailed = true;
	return true;
}

void UNoContactRule::NotifyContact()
{
	if (!bFailed && ElapsedS >= ArmDelaySeconds)
	{
		bContactPending = true;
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
