#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "UI/Hud/SKKBHudRuleHint.h"
#include "UI/Hud/SKKBHudToastQueue.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudRuleToastsSpec, "SKKB.Hud.RuleToasts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FText SharedStartText = FText::FromString(TEXT("Shared"));
	const FText SeedStartText = FText::FromString(TEXT("Deliver 2"));

	FSKKBHudRuleToasts Toasts;
	UCargoTypeDefinition* SeedCargo = nullptr;
	int32 NextOrderId = 1;

	UDeliveryOrder* MakeOrder(const UCargoTypeDefinition* CargoType, EOrderObjective Objective = EOrderObjective::None)
	{
		FDeliveryDestination Destination;
		Destination.Kind = EDestinationKind::ShipArrival;
		Destination.Place = { TEXT("DA_StellarSystem_Test"), TEXT("PlanetB") };
		UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
		Order->Initialize(FOrderId{ NextOrderId++ }, CargoType, { TEXT("DA_StellarSystem_Test"), TEXT("PlanetA") }, Destination,
			Objective, Objective == EOrderObjective::None ? 0.f : 100.f);
		return Order;
	}

	FSKKBHudRuleToastFrame Advance(const UDeliveryOrder* Carried, float DeltaS = 0.f)
	{
		return Toasts.Advance(Carried, SharedStartText, DeltaS);
	}

	/** Picks up Order, shows its start toast and lets it be dismissed. */
	void StartAndDismiss(const UDeliveryOrder* Order)
	{
		const FSKKBHudRuleToastFrame Frame = Advance(Order);
		Toasts.NoteStartToastPushed(true);
		if (TestTrue(TEXT("start toast"), Frame.StartToast.IsSet()))
		{
			TestTrue(TEXT("start toast dismissed"), Toasts.NoteToastDismissed(*Frame.StartToast));
		}
	}

	void ReceiveCargo(const UDeliveryOrder* Order, int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Order->GetRule()->NotifyCargoReceived();
		}
	}

	static bool IsQuiet(const FSKKBHudRuleToastFrame& Frame)
	{
		return !Frame.StartToast && !Frame.HintToast && !Frame.ReadyToast && !Frame.bFlashHints;
	}

	static bool IsHintWithToast(const FSKKBHudRuleToastFrame& Frame)
	{
		return Frame.bFlashHints && Frame.HintToast && Frame.HintToast->ToString() == TEXT("Hint");
	}

END_DEFINE_SPEC(FSKKBHudRuleToastsSpec)

void FSKKBHudRuleToastsSpec::Define()
{
	BeforeEach([this]()
	{
		Toasts = FSKKBHudRuleToasts();
		SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		USeedRule* Template = NewObject<USeedRule>(SeedCargo);
		Template->RequiredCargoCount = 2;
		Template->Hud.StartToastText = FText::FromString(TEXT("Deliver {0}"));
		Template->Hud.HintToastText = FText::FromString(TEXT("Hint"));
		Template->Hud.ReadyToastText = FText::FromString(TEXT("Ready"));
		Template->Hud.HintRepeatSeconds = 15.f;
		SeedCargo->RuleTemplate = Template;
	});

	AfterEach([this]()
	{
		SeedCargo = nullptr;
	});

	It("cancels stale cards without dismissing them or losing the reward or a new identical order", [this]()
	{
		UDeliveryOrder* First = MakeOrder(SeedCargo);
		UDeliveryOrder* Second = MakeOrder(SeedCargo);
		FSKKBHudToastQueue Queue;
		FSKKBHudToastMessage Start;
		Start.Message = SeedStartText;
		Start.SourceOrder = First;
		Start.OrderKind = ESKKBOrderToastKind::Start;
		Queue.Push(Start);
		Queue.Advance(0.f);
		Queue.SetBoundaryWarningActive(true);
		Queue.Push(FSKKBHudToastMessage());
		Start.SourceOrder = Second;
		Queue.Push(Start);
		Queue.DiscardInvalidOrderToasts(Second);
		TestFalse(TEXT("old card gone"), Queue.GetCurrent().IsSet());
		TestEqual(TEXT("reward and new order remain"), Queue.NumWaiting(), 2);
		Queue.SetBoundaryWarningActive(false);
		const FSKKBHudToastEvents Events = Queue.Advance(0.f);
		TestTrue(TEXT("no false dismissal"), Events.Dismissed.IsEmpty());
		TestTrue(TEXT("reward starts"), Queue.GetCurrent() && Queue.GetCurrent()->Message.OrderKind == ESKKBOrderToastKind::None);
		Queue.DiscardInvalidOrderToasts(nullptr);
		TestEqual(TEXT("cancelled order removed"), Queue.NumWaiting(), 0);
	});

	It("drops obsolete hints and clears the cut from a cancelled ready toast", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(SeedCargo);
		FSKKBHudToastQueue Queue;
		Queue.Push(FSKKBHudToastMessage());
		Queue.Advance(0.f);
		Queue.SetBoundaryWarningActive(true);
		FSKKBHudToastMessage Message;
		Message.SourceOrder = Order;
		Message.OrderKind = ESKKBOrderToastKind::Hint;
		Queue.Push(Message);
		ReceiveCargo(Order, 2);
		Message.OrderKind = ESKKBOrderToastKind::Ready;
		Message.bShowNow = true;
		Queue.Push(Message);
		Queue.DiscardInvalidOrderToasts(Order);
		TestEqual(TEXT("only ready remains"), Queue.NumWaiting(), 1);
		Queue.DiscardInvalidOrderToasts(nullptr);
		Queue.SetBoundaryWarningActive(false);
		Queue.Advance(0.1f);
		TestTrue(TEXT("reward continues"), Queue.GetCurrent().IsSet() && !Queue.GetLeaving());
		TestEqual(TEXT("nothing waiting"), Queue.NumWaiting(), 0);
	});

	It("arms the mission hint once after an interrupted start actually finishes", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(SeedCargo);
		FSKKBHudToastQueue Queue;
		FSKKBHudToastMessage Start;
		Start.Message = Advance(Order).StartToast.GetValue();
		Start.SourceOrder = Order;
		Start.OrderKind = ESKKBOrderToastKind::Start;
		Toasts.NoteStartToastPushed(Queue.Push(Start));
		Queue.Advance(0.f);
		Queue.SetBoundaryWarningActive(true);
		TestTrue(TEXT("held"), Queue.Advance(30.f).Dismissed.IsEmpty());
		TestTrue(TEXT("not armed"), IsQuiet(Advance(Order, 30.f)));
		Queue.DiscardInvalidOrderToasts(Order);
		Queue.SetBoundaryWarningActive(false);
		Queue.Advance(4.f);
		const FSKKBHudToastEvents Events = Queue.Advance(1.f);
		if (TestEqual(TEXT("one dismissal"), Events.Dismissed.Num(), 1))
		{
			TestTrue(TEXT("flash"), Toasts.NoteToastDismissed(Events.Dismissed[0].Message));
		}
		TestTrue(TEXT("no second dismissal"), Queue.Advance(1.f).Dismissed.IsEmpty());
	});

	It("shows the rule's start toast with the required count once per carried order", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		const FSKKBHudRuleToastFrame First = Advance(Order);
		if (TestTrue(TEXT("start toast"), First.StartToast.IsSet()))
		{
			TestEqual(TEXT("text"), First.StartToast->ToString(), SeedStartText.ToString());
		}
		TestFalse(TEXT("not again"), Advance(Order, 1.f).StartToast.IsSet());
	});

	It("shows the shared start toast for a special order without a rule", [this]()
	{
		const FSKKBHudRuleToastFrame Frame = Advance(MakeOrder(nullptr, EOrderObjective::MaxSpeed));
		if (TestTrue(TEXT("start toast"), Frame.StartToast.IsSet()))
		{
			TestEqual(TEXT("text"), Frame.StartToast->ToString(), SharedStartText.ToString());
		}
	});

	It("shows nothing for normal cargo", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(NewObject<UCargoTypeDefinition>(GetTransientPackage()));
		TestTrue(TEXT("pickup"), IsQuiet(Advance(Order)));
		TestTrue(TEXT("later"), IsQuiet(Advance(Order, 100.f)));
	});

	It("waits for the start toast's dismissal before the hint", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		Advance(Order);
		Toasts.NoteStartToastPushed(true);
		TestTrue(TEXT("no hint while the start toast shows"), IsQuiet(Advance(Order, 100.f)));
		TestFalse(TEXT("another toast does not arm"), Toasts.NoteToastDismissed(FText::FromString(TEXT("Other"))));
		TestTrue(TEXT("still no hint"), IsQuiet(Advance(Order, 100.f)));

		TestTrue(TEXT("start toast arms"), Toasts.NoteToastDismissed(SeedStartText));
		TestTrue(TEXT("nothing before 15 s"), IsQuiet(Advance(Order, 14.9f)));
		TestTrue(TEXT("hint at 15 s"), IsHintWithToast(Advance(Order, 0.1f)));
	});

	It("runs the hint without a dismissal when the start toast was ignored", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		Advance(Order);
		Toasts.NoteStartToastPushed(false);
		TestTrue(TEXT("nothing before 15 s"), IsQuiet(Advance(Order, 14.9f)));
		TestTrue(TEXT("hint at 15 s"), IsHintWithToast(Advance(Order, 0.1f)));
	});

	It("flashes alone after the first hint and restarts the wait on a delivered cargo", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		StartAndDismiss(Order);
		TestTrue(TEXT("first hint"), IsHintWithToast(Advance(Order, 15.f)));
		const FSKKBHudRuleToastFrame Second = Advance(Order, 15.f);
		TestTrue(TEXT("second flash without a toast"), Second.bFlashHints && !Second.HintToast);

		TestTrue(TEXT("10 s idle"), IsQuiet(Advance(Order, 10.f)));
		ReceiveCargo(Order, 1);
		TestTrue(TEXT("cargo delivered"), IsQuiet(Advance(Order, 10.f)));
		TestTrue(TEXT("10 s after the cargo"), IsQuiet(Advance(Order, 0.f)));
		TestTrue(TEXT("15 s after the cargo"), Advance(Order, 5.f).bFlashHints);
	});

	It("shows one ready toast when the rule is met and stops the hint", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		StartAndDismiss(Order);
		ReceiveCargo(Order, 2);
		const FSKKBHudRuleToastFrame Met = Advance(Order, 15.f);
		if (TestTrue(TEXT("ready toast"), Met.ReadyToast.IsSet()))
		{
			TestEqual(TEXT("text"), Met.ReadyToast->ToString(), FString(TEXT("Ready")));
		}
		TestFalse(TEXT("no flash once met"), Met.bFlashHints);
		TestTrue(TEXT("nothing after"), IsQuiet(Advance(Order, 100.f)));
	});

	It("shows no ready toast when the rule is met at the pickup", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		ReceiveCargo(Order, 2);
		const FSKKBHudRuleToastFrame Pickup = Advance(Order);
		TestTrue(TEXT("start toast"), Pickup.StartToast.IsSet());
		TestFalse(TEXT("no ready toast"), Pickup.ReadyToast.IsSet());
		TestFalse(TEXT("no ready toast later"), Advance(Order, 1.f).ReadyToast.IsSet());
	});

	It("starts over when the same order is dropped and picked up again", [this]()
	{
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		StartAndDismiss(Order);
		TestTrue(TEXT("first hint"), IsHintWithToast(Advance(Order, 15.f)));

		TestTrue(TEXT("dropped"), IsQuiet(Advance(nullptr, 1.f)));
		TestFalse(TEXT("its start toast no longer arms"), Toasts.NoteToastDismissed(SeedStartText));
		StartAndDismiss(Order);
		TestTrue(TEXT("hint toast again"), IsHintWithToast(Advance(Order, 15.f)));
	});

	It("starts over for another order", [this]()
	{
		const UDeliveryOrder* First = MakeOrder(SeedCargo);
		StartAndDismiss(First);
		TestTrue(TEXT("first order's hint"), IsHintWithToast(Advance(First, 15.f)));

		const UDeliveryOrder* Second = MakeOrder(SeedCargo);
		StartAndDismiss(Second);
		TestTrue(TEXT("second order's own hint toast"), IsHintWithToast(Advance(Second, 15.f)));
	});

	It("does not flash without a repeat time", [this]()
	{
		Cast<USeedRule>(SeedCargo->RuleTemplate)->Hud.HintRepeatSeconds = 0.f;
		const UDeliveryOrder* Order = MakeOrder(SeedCargo);
		StartAndDismiss(Order);
		TestTrue(TEXT("no flash"), IsQuiet(Advance(Order, 100.f)));
	});
}

#endif
