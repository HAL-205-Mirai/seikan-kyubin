#include "Delivery/Orders/TimeLimitRule.h"

FString TimeLimitRule::CountdownNumber(float Seconds, float DecimalBelowS, int32 DecimalPlaces)
{
	const float Left = FMath::Max(Seconds, 0.f);
	if (DecimalPlaces <= 0 || Left >= DecimalBelowS)
	{
		return FString::FromInt(FMath::CeilToInt(Left));
	}
	// Whole units of the last place: a value already on the grid is not rounded again, so the digits never step back up.
	const float UnitsPerSecond = FMath::Pow(10.f, DecimalPlaces);
	const int32 Units = FMath::Max(0, FMath::CeilToInt(Left * UnitsPerSecond - KINDA_SMALL_NUMBER));
	return FString::Printf(TEXT("%.*f"), DecimalPlaces, Units / UnitsPerSecond);
}

UTimeLimitRule::UTimeLimitRule()
{
	Hud.PickupBannerText = NSLOCTEXT("SeikanKyubin", "TimeLimitPickupBanner", "特急便 配達開始");
	Hud.FailedDeliveryBannerText = NSLOCTEXT("SeikanKyubin", "TimeLimitFailedDeliveryBanner", "特急便：時間切れ！");
	Hud.IntroFormat = NSLOCTEXT("SeikanKyubin", "TimeLimitIntro", "制限時間：{0}秒");
	Hud.TitleFormat = NSLOCTEXT("SeikanKyubin", "TimeLimitTitle", "特急便：残り{0}秒");
	Hud.FailedText = NSLOCTEXT("SeikanKyubin", "TimeLimitFailed", "特急便：時間切れ！");
}

FHudSpeedRequirement UTimeLimitRule::HudRequirement() const
{
	FHudSpeedRequirement Requirement;
	Requirement.bActive = true;
	Requirement.bArming = IsArming();
	Requirement.bFailed = HasFailed();
	Requirement.TimeLimitS = LimitSeconds;
	Requirement.TimeLeftS = GetTimeLeftS();
	Requirement.IntroText = FText::Format(Hud.IntroFormat, FText::AsNumber(FMath::RoundToInt(LimitSeconds)));
	Requirement.TitleText = FText::Format(Hud.TitleFormat,
		FText::FromString(TimeLimitRule::CountdownNumber(GetTimeLeftS(), DecimalBelowS, DecimalPlaces)));
	Requirement.FailedText = Hud.FailedText;
	return Requirement;
}

void UTimeLimitRule::Begin()
{
	ElapsedS = 0.f;
	bFailed = false;
}

bool UTimeLimitRule::Sample(float SpeedMs, float DeltaS)
{
	if (bFailed)
	{
		return false;
	}
	ElapsedS += DeltaS;
	bFailed = ElapsedS >= ArmDelaySeconds + LimitSeconds;
	return bFailed;
}

bool UTimeLimitRule::HasFailed() const
{
	return bFailed;
}

bool UTimeLimitRule::IsArming() const
{
	return !bFailed && ElapsedS < ArmDelaySeconds;
}

float UTimeLimitRule::GetTimeLeftS() const
{
	if (bFailed)
	{
		return 0.f;
	}
	return FMath::Clamp(ArmDelaySeconds + LimitSeconds - FMath::Max(ElapsedS, ArmDelaySeconds), 0.f, LimitSeconds);
}
