#include "Delivery/Orders/SeedRule.h"

USeedRule::USeedRule()
{
	Hud.PickupBannerText = NSLOCTEXT("SeikanKyubin", "SeedPickupBanner", "種子便開始");
	Hud.IntroFormat = NSLOCTEXT("SeikanKyubin", "SeedIntro", "カーゴを{0}個届けて種を育てよう");
	Hud.TitleFormat = NSLOCTEXT("SeikanKyubin", "SeedTitle", "種子便：育成中 {0}/{1}");
	Hud.StartToastText = NSLOCTEXT("SeikanKyubin", "SeedStartToast", "カーゴを{0}個届けて、種を育てよう！");
	Hud.HintToastText = NSLOCTEXT("SeikanKyubin", "SeedHintToast", "カーゴを惑星に届けると、種が育つよ");
	Hud.ReadyToastText = NSLOCTEXT("SeikanKyubin", "SeedReadyToast", "種が育った！目的地へ届けよう！");
	Hud.HintRepeatSeconds = 15.f;
	ReadyText = NSLOCTEXT("SeikanKyubin", "SeedReady", "種子便：育った！届けよう");
}

void USeedRule::Begin()
{
	DeliveredCount = 0;
	ElapsedS = 0.f;
}

bool USeedRule::Sample(float SpeedMs, float DeltaS)
{
	ElapsedS += DeltaS;
	return false;
}

void USeedRule::NotifyCargoReceived()
{
	DeliveredCount = FMath::Min(DeliveredCount + 1, RequiredCargoCount);
}

bool USeedRule::CanDeliver() const
{
	return DeliveredCount >= RequiredCargoCount;
}

bool USeedRule::HasFailed() const
{
	return false;
}

float USeedRule::Progress01() const
{
	return static_cast<float>(DeliveredCount) / FMath::Max(RequiredCargoCount, 1);
}

FHudSpeedRequirement USeedRule::HudRequirement() const
{
	FHudSpeedRequirement Requirement;
	Requirement.bActive = true;
	Requirement.bTextOnly = true;
	Requirement.bArming = ElapsedS < IntroSeconds;
	Requirement.IntroText = FText::Format(Hud.IntroFormat, FText::AsNumber(RequiredCargoCount));
	Requirement.TitleText = CanDeliver()
		? ReadyText
		: FText::Format(Hud.TitleFormat, FText::AsNumber(DeliveredCount), FText::AsNumber(RequiredCargoCount));
	return Requirement;
}
