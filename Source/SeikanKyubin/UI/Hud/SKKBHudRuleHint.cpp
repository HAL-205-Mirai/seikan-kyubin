#include "UI/Hud/SKKBHudRuleHint.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"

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

namespace
{
	FText MakeStartText(const UCargoRule* Rule, const FText& SharedStartText)
	{
		if (!Rule || Rule->Hud.StartToastText.IsEmpty())
		{
			return SharedStartText;
		}
		FFormatOrderedArguments Arguments;
		if (const USeedRule* Seed = Cast<USeedRule>(Rule))
		{
			Arguments.Add(FText::AsNumber(Seed->RequiredCargoCount));
		}
		return FText::Format(Rule->Hud.StartToastText, Arguments);
	}
}

FSKKBHudRuleToastFrame FSKKBHudRuleToasts::Advance(const UDeliveryOrder* Carried, const FText& SharedStartText, float DeltaS)
{
	FSKKBHudRuleToastFrame Frame;
	if (!Carried)
	{
		Reset();
		return Frame;
	}
	const UCargoRule* Rule = Carried->GetRule();
	const bool bSpecial = Rule || Carried->GetObjective() != EOrderObjective::None;
	if (bSpecial && Carried != StartedOrder.Get())
	{
		Reset();
		StartedOrder = Carried;
		StartText = MakeStartText(Rule, SharedStartText);
		bCouldDeliver = !Rule || Rule->CanDeliver();
		Frame.StartToast = StartText;
	}
	if (!Rule)
	{
		return Frame;
	}
	const bool bCanDeliver = Rule->CanDeliver();
	if (bCanDeliver && !bCouldDeliver && !Rule->Hud.ReadyToastText.IsEmpty())
	{
		Frame.ReadyToast = Rule->Hud.ReadyToastText;
	}
	bCouldDeliver = bCanDeliver;

	const USeedRule* Seed = Cast<USeedRule>(Rule);
	const ESKKBHudRuleHintAction Action = HintTimer.Advance(DeltaS, bArmed, Rule->Hud.HintRepeatSeconds, bCanDeliver, Seed ? Seed->GetDeliveredCount() : 0);
	if (Action == ESKKBHudRuleHintAction::FlashAndToast && !Rule->Hud.HintToastText.IsEmpty())
	{
		Frame.HintToast = Rule->Hud.HintToastText;
	}
	Frame.bFlashHints = Action != ESKKBHudRuleHintAction::None;
	return Frame;
}

void FSKKBHudRuleToasts::NoteStartToastPushed(bool bQueued)
{
	bArmed = bArmed || !bQueued;
}

bool FSKKBHudRuleToasts::NoteToastDismissed(const FText& Message)
{
	if (StartText.IsEmpty() || !Message.EqualTo(StartText))
	{
		return false;
	}
	bArmed = true;
	return true;
}

void FSKKBHudRuleToasts::Reset()
{
	*this = FSKKBHudRuleToasts();
}
