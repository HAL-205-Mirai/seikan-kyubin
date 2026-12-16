#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "Score/SKKBScoreComponent.h"
#include "UI/Hud/SKKBHudOrderFrame.h"
#include "UI/Hud/SKKBHudOrderMotion.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudOrderMotionSpec, "SKKB.Hud.Order.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSKKBHudOrderTuning Tuning;
	FSKKBHudOrderEvents Events;
	FSKKBHudOrderSumPath Path;

	FSKKBHudOrderMotionFrame At(double TimeS) const
	{
		return SKKBHudOrderMotion::Evaluate(TimeS, Events, Tuning, Path);
	}

	FSKKBHudOrderTimeline Line() const
	{
		return SKKBHudOrderMotion::Timeline(Events, Tuning);
	}

END_DEFINE_SPEC(FSKKBHudOrderMotionSpec)

void FSKKBHudOrderMotionSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = FSKKBHudOrderTuning();
		Events = FSKKBHudOrderEvents();
		Events.PickupAt = 1.0;
		Events.DeliverAt = 16.0;
		Events.Sum = 1500.f;
		Path = FSKKBHudOrderSumPath();
		Path.Start = FVector2D(10.0, 20.0);
		Path.Target = FVector2D(100.0, -700.0);
		Path.StartRotationDeg = -7.f;
	});

	It("holds the full ticket for 5 s after a pickup by default", [this]()
	{
		TestEqual(TEXT("hold"), Tuning.IssueHoldS, 5.f);
		TestEqual(TEXT("hold end"), Line().HoldEnd - Line().OpenEnd, 5.0, 1e-9);
	});

	It("follows the phase boundaries", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestTrue(TEXT("before pickup"), At(0.5).Phase == ESKKBHudOrderPhase::Empty);
		TestTrue(TEXT("opening"), At(L.Pickup + 0.01).Phase == ESKKBHudOrderPhase::Issuing);
		TestTrue(TEXT("holding"), At(L.HoldEnd).Phase == ESKKBHudOrderPhase::Issuing);
		TestTrue(TEXT("collapsed"), At(L.CollapseEnd).Phase == ESKKBHudOrderPhase::Transporting);
		TestTrue(TEXT("transport"), At(10.0).Phase == ESKKBHudOrderPhase::Transporting);
		TestTrue(TEXT("receiving"), At(16.01).Phase == ESKKBHudOrderPhase::Receiving);
		TestTrue(TEXT("still receiving"), At(L.HoldSettleEnd - 0.001).Phase == ESKKBHudOrderPhase::Receiving);
		TestTrue(TEXT("settling"), At(L.HoldSettleEnd).Phase == ESKKBHudOrderPhase::Settling);
		TestTrue(TEXT("done"), At(L.End).Phase == ESKKBHudOrderPhase::Empty);
	});

	It("takes 3900 ms from the delivery to the empty ticket with a sum", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		const double Deliver = *L.Deliver;
		TestEqual(TEXT("stamp hold ends"), L.HoldSettleEnd - Deliver, 1.55, 1e-4);
		TestEqual(TEXT("calc in"), L.CalcInEnd - Deliver, 1.85, 1e-4);
		TestEqual(TEXT("calc held"), L.CalcHoldEnd - Deliver, 2.55, 1e-4);
		TestEqual(TEXT("counted up"), L.CountEnd - Deliver, 2.95, 1e-4);
		TestEqual(TEXT("transfer starts"), L.TransferStart - Deliver, 3.45, 1e-4);
		TestEqual(TEXT("length"), L.End - Deliver, 3.9, 1e-4);
	});

	It("plays the delivery from the delivery to the end of its sequence", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestFalse(TEXT("carrying"), SKKBHudOrderMotion::IsDeliveryPlaying(12.0, Events, Tuning));
		TestTrue(TEXT("at the delivery"), SKKBHudOrderMotion::IsDeliveryPlaying(*L.Deliver, Events, Tuning));
		TestTrue(TEXT("before the end"), SKKBHudOrderMotion::IsDeliveryPlaying(L.End - 0.01, Events, Tuning));
		TestFalse(TEXT("at the end"), SKKBHudOrderMotion::IsDeliveryPlaying(L.End, Events, Tuning));
		Events.DeliverAt.Reset();
		TestFalse(TEXT("no delivery"), SKKBHudOrderMotion::IsDeliveryPlaying(20.0, Events, Tuning));
	});

	It("gives every step a player must notice 250 ms or more", [this]()
	{
		for (const FSKKBHudOrderStep* Step : { &Tuning.IssueOpen, &Tuning.Collapse, &Tuning.Reopen, &Tuning.Stamp, &Tuning.Swap, &Tuning.CalcHold, &Tuning.CountUp, &Tuning.SumHold, &Tuning.Transfer })
		{
			TestTrue(TEXT("at least 250 ms"), Step->Ms >= 250.f);
		}
	});

	It("moves the openness between compact and full", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestEqual(TEXT("start"), At(0.0).Openness, 0.f);
		TestEqual(TEXT("open"), At(L.OpenEnd).Openness, 1.f);
		TestEqual(TEXT("held"), At(L.HoldEnd - 0.01).Openness, 1.f);
		TestEqual(TEXT("collapsed"), At(L.CollapseEnd).Openness, 0.f);
		TestEqual(TEXT("carried"), At(12.0).Openness, 0.f);
		TestEqual(TEXT("reopened"), At(L.ReopenEnd).Openness, 1.f);
		TestEqual(TEXT("held at settle"), At(L.TransferStart - 0.01).Openness, 1.f);
		TestEqual(TEXT("collapsed after the transfer starts"), At(L.TransferStart + 0.25).Openness, 0.f);
		TestTrue(TEXT("sticker leaves with the card"), At(L.TransferStart + 0.1).StickerOpacity < 1.f);
	});

	It("shows the cargo from the pickup, fading in, and the empty content before and after", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		const FSKKBHudOrderMotionFrame Before = At(0.0);
		TestTrue(TEXT("empty content"), Before.Content == ESKKBHudOrderContent::Empty);
		TestTrue(TEXT("empty plate"), Before.Plate == ESKKBHudOrderPlate::Empty);
		TestEqual(TEXT("opaque"), Before.ContentOpacity, 1.f);
		TestTrue(TEXT("cargo at pickup"), At(L.Pickup).Content == ESKKBHudOrderContent::Cargo);
		TestEqual(TEXT("cargo fades in"), At(L.Pickup).ContentOpacity, 0.f);
		TestEqual(TEXT("cargo shown"), At(12.0).ContentOpacity, 1.f);
		TestTrue(TEXT("transport plate"), At(12.0).Plate == ESKKBHudOrderPlate::Transport);
		const FSKKBHudOrderMotionFrame After = At(L.End + 1.0);
		TestTrue(TEXT("empty again"), After.Content == ESKKBHudOrderContent::Empty && After.Plate == ESKKBHudOrderPlate::Empty);
		TestEqual(TEXT("compact again"), After.Openness, 0.f);
	});

	It("cross-fades the cargo to the empty content while the ticket collapses", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestTrue(TEXT("cargo first half"), At(L.TransferStart + 0.05).Content == ESKKBHudOrderContent::Cargo);
		TestTrue(TEXT("empty second half"), At(L.TransferStart + 0.15).Content == ESKKBHudOrderContent::Empty);
		for (double T = L.TransferStart; T < L.End; T += 0.005)
		{
			const FSKKBHudOrderMotionFrame Frame = At(T);
			if (FMath::IsNearlyEqual(Frame.Openness, 0.f))
			{
				TestTrue(TEXT("compact means empty"), Frame.Content == ESKKBHudOrderContent::Empty && Frame.ContentOpacity > 0.99f);
			}
		}
	});

	It("stamps the sticker from the end of the reopen", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestEqual(TEXT("no sticker before"), At(L.ReopenEnd - 0.01).StickerOpacity, 0.f);
		TestTrue(TEXT("transport plate before"), At(L.ReopenEnd - 0.01).Plate == ESKKBHudOrderPlate::Transport);
		TestTrue(TEXT("delivered plate"), At(L.ReopenEnd + 0.01).Plate == ESKKBHudOrderPlate::Delivered);
		TestEqual(TEXT("start scale"), At(L.ReopenEnd).StickerScale, 1.52f);
		TestEqual(TEXT("end scale"), At(L.StampEnd).StickerScale, 1.f);
		TestEqual(TEXT("opaque"), At(L.StampEnd).StickerOpacity, 1.f);
		TestEqual(TEXT("scale at 65 percent"), At(L.ReopenEnd + 0.3 * 0.65).StickerScale, 0.92f, 1e-3f);
	});

	It("fades the sticker text to the calc line, then replaces the calc line with the sum at once", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestEqual(TEXT("text before swap"), At(L.HoldSettleEnd - 0.001).StickerDoneOpacity, 1.f);
		TestEqual(TEXT("no calc before swap"), At(L.HoldSettleEnd - 0.001).CalcOpacity, 0.f);
		const FSKKBHudOrderMotionFrame Mid = At((L.HoldSettleEnd + L.CalcInEnd) * 0.5);
		TestTrue(TEXT("text gone at the middle"), Mid.StickerDoneOpacity < 1e-4f);
		TestTrue(TEXT("calc not yet in"), Mid.CalcOpacity < 1e-4f);
		TestEqual(TEXT("calc held"), At((L.CalcInEnd + L.CalcHoldEnd) * 0.5).CalcOpacity, 1.f);
		TestFalse(TEXT("no sum while the calc holds"), At(L.CalcHoldEnd - 0.001).bSumVisible);
		const FSKKBHudOrderMotionFrame Counting = At(L.CalcHoldEnd);
		TestTrue(TEXT("sum shown at once"), Counting.bSumVisible);
		TestEqual(TEXT("no calc while the sum counts"), Counting.CalcOpacity, 0.f);
		TestEqual(TEXT("no calc while the sum holds"), At(L.TransferStart - 0.001).CalcOpacity, 0.f);
	});

	It("counts the sum up from 0, eased out, and keeps it full until it lands", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		TestEqual(TEXT("start"), At(L.CalcHoldEnd).SumShare01, 0.f, 1e-3f);
		TestEqual(TEXT("middle of the time"), At(L.CalcHoldEnd + 0.2).SumShare01, 0.875f, 1e-3f);
		float Last = 0.f;
		for (double T = L.CalcHoldEnd; T < L.CountEnd; T += 0.01)
		{
			const float Share = At(T).SumShare01;
			TestTrue(TEXT("never falls"), Share >= Last);
			Last = Share;
		}
		TestEqual(TEXT("full at the end"), At(L.CountEnd).SumShare01, 1.f);
		TestEqual(TEXT("full in flight"), At(L.TransferEnd - 0.01).SumShare01, 1.f);
	});

	It("flies the sum from the sticker to the target upright", [this]()
	{
		const FSKKBHudOrderTimeline L = Line();
		const FSKKBHudOrderMotionFrame End = At(L.TransferStart - 1e-6);
		TestTrue(TEXT("sum shown before the transfer"), End.bSumVisible);
		TestTrue(TEXT("at the start"), End.SumPosition.Equals(Path.Start, 1e-3) && FMath::IsNearlyEqual(End.SumRotationDeg, -7.f, 1e-3f));
		const FSKKBHudOrderMotionFrame Landing = At(L.TransferEnd - 1e-6);
		TestTrue(TEXT("upright at the end"), FMath::Abs(Landing.SumRotationDeg) < 1e-2f);
		TestTrue(TEXT("lands on the target"), Landing.SumPosition.Equals(Path.Target, 0.5));
		TestFalse(TEXT("gone after"), At(L.TransferEnd + 0.01).bSumVisible);
	});

	It("skips swap and transfer without a sum", [this]()
	{
		Events.Sum = 0.f;
		const FSKKBHudOrderTimeline L = Line();
		TestEqual(TEXT("no transfer"), L.TransferEnd, L.HoldSettleEnd);
		TestEqual(TEXT("collapse starts after the hold"), static_cast<float>(L.End - L.HoldSettleEnd), 0.25f, 1e-4f);
		for (double T = 0.0; T < 25.0; T += 0.02)
		{
			TestFalse(TEXT("no sum"), At(T).bSumVisible);
		}
		TestEqual(TEXT("text stays"), At(L.HoldSettleEnd + 0.05).StickerDoneOpacity, 1.f);
	});

	It("goes straight to receiving when the delivery comes during the issue", [this]()
	{
		Events.DeliverAt = 1.1;
		Events.Sum = 0.f;
		TestTrue(TEXT("issuing"), At(1.09).Phase == ESKKBHudOrderPhase::Issuing);
		TestTrue(TEXT("receiving"), At(1.11).Phase == ESKKBHudOrderPhase::Receiving);
		TestTrue(TEXT("between"), At(1.1).Openness > 0.f && At(1.1).Openness < 1.f);
		TestEqual(TEXT("full"), At(1.1 + 0.25).Openness, 1.f);
	});

	It("stays compact while carrying without a delivery", [this]()
	{
		Events.DeliverAt.Reset();
		TestTrue(TEXT("transporting"), At(500.0).Phase == ESKKBHudOrderPhase::Transporting);
		TestEqual(TEXT("compact"), At(500.0).Openness, 0.f);
	});

	It("is the empty compact ticket without a pickup", [this]()
	{
		Events = FSKKBHudOrderEvents();
		const FSKKBHudOrderMotionFrame Frame = At(3.0);
		TestTrue(TEXT("empty"), Frame.Phase == ESKKBHudOrderPhase::Empty && Frame.Content == ESKKBHudOrderContent::Empty);
		TestEqual(TEXT("compact"), Frame.Openness, 0.f);
	});

	It("reads the timings from the tuning", [this]()
	{
		const FSKKBHudOrderTimeline Before = Line();
		Tuning.Stamp.Ms = 600.f;
		TestEqual(TEXT("slower stamp"), static_cast<float>(Line().StampEnd - Before.StampEnd), 0.3f, 1e-4f);
		TestEqual(TEXT("smoothstep"), SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase::Smoothstep, 0.5f), 0.5f);
	});

	It("gives the same frame for the same call", [this]()
	{
		const FSKKBHudOrderMotionFrame A = At(16.7);
		const FSKKBHudOrderMotionFrame B = At(16.7);
		TestTrue(TEXT("same"), A.Openness == B.Openness && A.StickerScale == B.StickerScale && A.SumPosition == B.SumPosition);
	});
}

BEGIN_DEFINE_SPEC(FSKKBHudOrderTrackerSpec, "SKKB.Hud.Order.Tracker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TStrongObjectPtr<UDeliveryOrder> Order;
	TArray<TObjectPtr<UDeliveryOrder>> Board;
	FSKKBHudOrderTracker Tracker;
	FDeliveryPlaceRef Place;

	static FSKKBScoreDrain DrainWith(ESKKBScoreEventKind Kind, float Base)
	{
		FSKKBScoreDrain Drain;
		FSKKBScoreNotice Notice;
		Notice.Type = FSKKBScoreNotice::EType::Event;
		Notice.Event.Kind = Kind;
		Notice.Event.Base = Base;
		Drain.Notices.Add(Notice);
		return Drain;
	}

	void CompleteOrder()
	{
		Order->TryMarkDestinationServed(EDestinationKind::ShipArrival, Place);
		Order->TryComplete();
	}

END_DEFINE_SPEC(FSKKBHudOrderTrackerSpec)

void FSKKBHudOrderTrackerSpec::Define()
{
	BeforeEach([this]()
	{
		Tracker = FSKKBHudOrderTracker();
		Place.SystemId = TEXT("DA_Test");
		Place.PlanetId = TEXT("Planet_A");
		FDeliveryDestination Destination;
		Destination.Place = Place;
		Order.Reset(NewObject<UDeliveryOrder>(GetTransientPackage()));
		Order->Initialize(FOrderId{ 1 }, nullptr, Place, Destination);
		Order->TryPickUp();
		Board = { Order.Get() };
	});

	AfterEach([this]()
	{
		Board.Reset();
		Order.Reset();
	});

	It("sums only the Delivery events of a drain", [this]()
	{
		FSKKBScoreDrain Drain = DrainWith(ESKKBScoreEventKind::Delivery, 400.f);
		Drain.Notices.Append(DrainWith(ESKKBScoreEventKind::NearMiss, 200.f).Notices);
		Drain.Notices.Append(DrainWith(ESKKBScoreEventKind::Delivery, 100.f).Notices);
		TestEqual(TEXT("sum"), SKKBHudOrder::AddDeliveries(Drain).Get({}).Sum, 500.f);
		TestFalse(TEXT("none"), SKKBHudOrder::AddDeliveries(DrainWith(ESKKBScoreEventKind::Drift, 50.f)).IsSet());
	});

	It("takes base points and scale from the last Delivery event", [this]()
	{
		FSKKBScoreDrain Drain = DrainWith(ESKKBScoreEventKind::Delivery, 1200.f);
		Drain.Notices[0].Event.Scale = 3.f;
		const FSKKBHudOrderSettlement Raised = SKKBHudOrder::AddDeliveries(Drain).Get({});
		TestEqual(TEXT("base points"), Raised.BasePoints, 400.f);
		TestEqual(TEXT("scale"), Raised.Scale, 3.f);

		Drain.Notices[0].Event.Base = 200.f;
		Drain.Notices[0].Event.Scale = 0.5f;
		const FSKKBHudOrderSettlement Added = SKKBHudOrder::AddDeliveries(Drain, Raised).Get({});
		TestEqual(TEXT("sum of both"), Added.Sum, 1400.f);
		TestEqual(TEXT("last base points"), Added.BasePoints, 400.f);
		TestEqual(TEXT("last scale"), Added.Scale, 0.5f);
	});

	It("takes the outcome from the last Delivery event", [this]()
	{
		FSKKBScoreDrain Drain = DrainWith(ESKKBScoreEventKind::Delivery, 400.f);
		Drain.Notices.Append(DrainWith(ESKKBScoreEventKind::Delivery, 400.f).Notices);
		Drain.Notices[0].Event.Outcome = EDeliveryOutcome::Failed;
		Drain.Notices[1].Event.Outcome = EDeliveryOutcome::Perfect;
		TestTrue(TEXT("perfect"), SKKBHudOrder::AddDeliveries(Drain).Get({}).Outcome == EDeliveryOutcome::Perfect);
	});

	It("has no order without a carried one", [this]()
	{
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain());
		TestFalse(TEXT("order"), Frame.bHasOrder);
		TestFalse(TEXT("delivered"), Frame.bDelivered);
		TestFalse(TEXT("content"), Frame.Content.IsSet());
	});

	It("reads the carried order, with the planet id as destination without a system", [this]()
	{
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, Order.Get(), Board,FSKKBScoreDrain());
		TestTrue(TEXT("order"), Frame.bHasOrder);
		TestTrue(TEXT("content"), Frame.Content.IsSet());
		TestEqual(TEXT("destination"), Frame.Content->Destination.ToString(), FString(TEXT("Planet_A")));
		TestEqual(TEXT("no rule"), Frame.Content->Condition.ToString(), FString(TEXT("—")));
	});

	It("seals the destination of a carried order whose rule cannot deliver yet", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		USeedRule* Template = NewObject<USeedRule>(SeedCargo);
		Template->RequiredCargoCount = 1;
		SeedCargo->RuleTemplate = Template;
		FDeliveryDestination Destination;
		Destination.Place = Place;
		UDeliveryOrder* SeedOrder = NewObject<UDeliveryOrder>(GetTransientPackage());
		SeedOrder->Initialize(FOrderId{ 2 }, SeedCargo, Place, Destination);
		SeedOrder->TryPickUp();
		Board = { SeedOrder };

		const FSKKBHudOrderFrame Sealed = Tracker.Update(nullptr, SeedOrder, Board, FSKKBScoreDrain());
		TestTrue(TEXT("sealed before met"), Sealed.Content.IsSet() && Sealed.Content->bDestinationSealed);
		SeedOrder->GetRule()->NotifyCargoReceived();
		const FSKKBHudOrderFrame Open = Tracker.Update(nullptr, SeedOrder, Board, FSKKBScoreDrain());
		TestTrue(TEXT("open after met"), Open.Content.IsSet() && !Open.Content->bDestinationSealed);
		Board = { Order.Get() };
		const FSKKBHudOrderFrame Plain = Tracker.Update(nullptr, Order.Get(), Board, FSKKBScoreDrain());
		TestTrue(TEXT("an order without a rule is never sealed"), Plain.Content.IsSet() && !Plain.Content->bDestinationSealed);
	});

	It("treats an order that is no longer carried and not completed as lost", [this]()
	{
		Tracker.Update(nullptr, Order.Get(), Board,FSKKBScoreDrain());
		Order->TryReturnToOffered();
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain());
		TestFalse(TEXT("order"), Frame.bHasOrder);
		TestFalse(TEXT("delivered"), Frame.bDelivered);
	});

	It("treats an order withdrawn from the board while carried as lost", [this]()
	{
		Tracker.Update(nullptr, Order.Get(), Board, FSKKBScoreDrain());
		Board.Reset();
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, nullptr, Board, FSKKBScoreDrain());
		TestFalse(TEXT("order"), Frame.bHasOrder);
		TestFalse(TEXT("delivered"), Frame.bDelivered);
		TestFalse(TEXT("tracking"), Tracker.IsTracking());
	});

	It("keeps a cargo in flight tracked until it lands", [this]()
	{
		Tracker.Update(nullptr, Order.Get(), Board,FSKKBScoreDrain());
		TestTrue(TEXT("in flight"), Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain()).bHasOrder);
	});

	It("reports the delivery with the Delivery event's base", [this]()
	{
		Tracker.Update(nullptr, Order.Get(), Board,FSKKBScoreDrain());
		CompleteOrder();
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, nullptr, Board,DrainWith(ESKKBScoreEventKind::Delivery, 400.f));
		TestTrue(TEXT("delivered"), Frame.bDelivered);
		TestFalse(TEXT("order"), Frame.bHasOrder);
		TestEqual(TEXT("sum"), Frame.Settlement.Get({}).Sum, 400.f);
		TestTrue(TEXT("content"), Frame.Content.IsSet());
		TestFalse(TEXT("one tick only"), Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain()).bDelivered);
	});

	It("remembers a Delivery event that came before the completion", [this]()
	{
		Tracker.Update(nullptr, Order.Get(), Board,FSKKBScoreDrain());
		Tracker.Update(nullptr, Order.Get(), Board,DrainWith(ESKKBScoreEventKind::Delivery, 300.f));
		CompleteOrder();
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain());
		TestTrue(TEXT("delivered"), Frame.bDelivered);
		TestEqual(TEXT("sum"), Frame.Settlement.Get({}).Sum, 300.f);
	});

	It("waits for a late event, then settles without a sum", [this]()
	{
		Tracker.Update(nullptr, Order.Get(), Board,FSKKBScoreDrain());
		CompleteOrder();
		for (int32 Tick = 0; Tick < FSKKBHudOrderTracker::MaxWaitTicks; ++Tick)
		{
			const FSKKBHudOrderFrame Waiting = Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain());
			TestTrue(TEXT("still waiting"), Waiting.bHasOrder && !Waiting.bDelivered);
		}
		const FSKKBHudOrderFrame Frame = Tracker.Update(nullptr, nullptr, Board,FSKKBScoreDrain());
		TestTrue(TEXT("delivered"), Frame.bDelivered);
		TestFalse(TEXT("no sum"), Frame.Settlement.IsSet());
	});
}

#endif
