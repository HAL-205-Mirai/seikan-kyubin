#include "UI/Hud/SKKBHudRuleHint.h"

ESKKBHudRuleHintAction FSKKBHudRuleHintTimer::Advance(float DeltaS, bool bArmed, float HintRepeatSeconds, bool bCanDeliver, int32 DeliveredCount)
{
	if (LastDeliveredCount != DeliveredCount)
	{
		LastDeliveredCount = DeliveredCount;
		IdleS = 0.f;
	}
	if (!bArmed || HintRepeatSeconds <= 0.f || bCanDeliver)
	{
		return ESKKBHudRuleHintAction::None;
	}
	IdleS += DeltaS;
	if (IdleS < HintRepeatSeconds)
	{
		return ESKKBHudRuleHintAction::None;
	}
	IdleS = 0.f;
	if (bToastAsked)
	{
		return ESKKBHudRuleHintAction::Flash;
	}
	bToastAsked = true;
	return ESKKBHudRuleHintAction::FlashAndToast;
}

void FSKKBHudRuleHintTimer::Reset()
{
	*this = FSKKBHudRuleHintTimer();
}
