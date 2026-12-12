#pragma once

#include "CoreMinimal.h"

/** What the HUD does this frame for a rule's hint. */
enum class ESKKBHudRuleHintAction : uint8
{
	None,
	Flash,
	/** The first flash of a carried order: also shows the rule's hint toast. */
	FlashAndToast,
};

/** Times a rule's hint flash: every HintRepeatSeconds without progress, until the rule can deliver. Reset it when the carried order changes or ends. */
struct SEIKANKYUBIN_API FSKKBHudRuleHintTimer
{
	/** Armed: the start toast has been dismissed. A change of the delivered count restarts the wait. */
	ESKKBHudRuleHintAction Advance(float DeltaS, bool bArmed, float HintRepeatSeconds, bool bCanDeliver, int32 DeliveredCount);

	void Reset();

private:
	float IdleS = 0.f;
	TOptional<int32> LastDeliveredCount;
	bool bToastAsked = false;
};
