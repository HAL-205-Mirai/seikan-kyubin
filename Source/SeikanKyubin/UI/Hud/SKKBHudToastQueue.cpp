#include "UI/Hud/SKKBHudToastQueue.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "UI/Hud/SKKBHudOrderMotion.h"

bool FSKKBHudToastQueue::Push(const FSKKBHudToastMessage& Message)
{
	if (Message.bShowNow)
	{
		if (Waiting.Num() >= MaxWaiting)
		{
			Waiting.Pop();
		}
		Waiting.Insert(Message, 0);
		bCutShownMessage = true;
		return true;
	}
	if (Waiting.Num() >= MaxWaiting)
	{
		return false;
	}
	Waiting.Add(Message);
	return true;
}

void FSKKBHudToastQueue::DiscardInvalidOrderToasts(const UDeliveryOrder* Carried)
{
	const auto IsInvalid = [Carried](const FSKKBHudToastMessage& Message)
	{
		if (Message.OrderKind == ESKKBOrderToastKind::None) return false;
		if (!Carried || Message.SourceOrder.Get() != Carried) return true;
		if (Message.OrderKind == ESKKBOrderToastKind::Start) return false;

		const UCargoRule* Rule = Carried->GetRule();
		return !Rule || Rule->CanDeliver() != (Message.OrderKind == ESKKBOrderToastKind::Ready);
	};

	if (Current && IsInvalid(Current->Message)) Current.Reset();
	if (Leaving && IsInvalid(Leaving->Message)) Leaving.Reset();
	Waiting.RemoveAll(IsInvalid);
	if (Waiting.IsEmpty() || !Waiting[0].bShowNow) bCutShownMessage = false;
}

FSKKBHudToastEvents FSKKBHudToastQueue::Advance(float DeltaS)
{
	FSKKBHudToastEvents Events;
	if (bBoundaryWarningActive) return Events;

	for (TOptional<FSKKBHudToastCard>* Card : { &Current, &Leaving })
	{
		if (Card->IsSet())
		{
			(*Card)->AgeS += DeltaS;
		}
	}
	if (Leaving && Leaving->AgeS >= *Leaving->ExitAtS + FadeS)
	{
		Events.Dismissed.Add(Leaving->Message);
		Leaving.Reset();
	}
	if (bCutShownMessage && Current)
	{
		// Both cards are busy: the older fade out ends now so the shown one can take its card.
		if (Leaving)
		{
			Events.Dismissed.Add(Leaving->Message);
			Leaving.Reset();
		}
		Current->ExitAtS = Current->AgeS;
		Leaving = MoveTemp(Current);
		Current.Reset();
	}
	bCutShownMessage = false;
	if (Current)
	{
		const float ShownS = Current->AgeS - FadeS;
		const bool bShowEnded = ShownS >= FMath::Max(Current->Message.ShowS, MinShowS);
		const bool bNextMayCut = !Waiting.IsEmpty() && ShownS >= MinShowS;
		if (bShowEnded || bNextMayCut)
		{
			Current->ExitAtS = Current->AgeS;
			Leaving = MoveTemp(Current);
			Current.Reset();
		}
	}
	if (!Current && !Waiting.IsEmpty())
	{
		StartNext();
		Events.Started.Add(*Current);
	}
	return Events;
}

FSKKBHudToastCardFrame FSKKBHudToastQueue::Sample(const FSKKBHudToastCard& Card, float SlideY)
{
	const float FadeIn = SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase::EaseOutCubic, FMath::Clamp(Card.AgeS / FadeS, 0.f, 1.f));
	const float FadeOut = Card.ExitAtS ? FMath::Clamp((Card.AgeS - *Card.ExitAtS) / FadeS, 0.f, 1.f) : 0.f;
	return { FadeIn * (1.f - FadeOut), SlideY * (1.f - FadeIn) + SlideY * FadeOut };
}

void FSKKBHudToastQueue::StartNext()
{
	FSKKBHudToastCard Card;
	Card.Message = Waiting[0];
	Card.Slot = Leaving ? 1 - Leaving->Slot : 0;
	Waiting.RemoveAt(0);
	Current = MoveTemp(Card);
}
