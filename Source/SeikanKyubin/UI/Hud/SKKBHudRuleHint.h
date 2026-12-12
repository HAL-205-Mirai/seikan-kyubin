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

class UDeliveryOrder;

/** What the HUD shows this frame for the carried order's rule. */
struct FSKKBHudRuleToastFrame
{
	/** Push it and report the result with NoteStartToastPushed. */
	TOptional<FText> StartToast;
	TOptional<FText> HintToast;
	/** Push it to show at once. */
	TOptional<FText> ReadyToast;
	bool bFlashHints = false;
};

/** The start, hint and ready toasts of the carried special order. Starts over for every pickup. */
struct SEIKANKYUBIN_API FSKKBHudRuleToasts
{
	FSKKBHudRuleToastFrame Advance(const UDeliveryOrder* Carried, const FText& SharedStartText, float DeltaS);

	/** False: the start toast was ignored, so the hint runs without waiting for its dismissal. */
	void NoteStartToastPushed(bool bQueued);

	/** True when Message is the carried order's start toast: the hint runs from now. */
	bool NoteToastDismissed(const FText& Message);

private:
	void Reset();

	TWeakObjectPtr<const UDeliveryOrder> StartedOrder;
	FSKKBHudRuleHintTimer HintTimer;
	FText StartText;
	bool bArmed = false;
	bool bCouldDeliver = true;
};
