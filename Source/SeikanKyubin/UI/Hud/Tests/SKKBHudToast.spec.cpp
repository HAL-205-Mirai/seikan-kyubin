#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudToastQueue.h"
#include "UI/Hud/SKKBHudWidget.h"
#include "UI/Style/SKKBRichText.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudToastSpec, "SKKB.Hud.Toast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float Tolerance = 1e-3f;
	static constexpr float Step = 0.01f;
	static constexpr float SlideY = 40.f;

	FSKKBHudToastQueue Queue;
	TArray<FString> Started;
	TArray<FString> Dismissed;

	static FSKKBHudToastMessage Make(const TCHAR* Text, float ShowS = 3.f)
	{
		FSKKBHudToastMessage Message;
		Message.Message = FText::FromString(Text);
		Message.ShowS = ShowS;
		return Message;
	}

	void Run(float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds - KINDA_SMALL_NUMBER; Elapsed += Step)
		{
			const FSKKBHudToastEvents Events = Queue.Advance(Step);
			for (const FSKKBHudToastCard& Card : Events.Started)
			{
				Started.Add(Card.Message.Message.ToString());
			}
			for (const FSKKBHudToastMessage& Message : Events.Dismissed)
			{
				Dismissed.Add(Message.Message.ToString());
			}
		}
	}

	FString CurrentText() const
	{
		return Queue.GetCurrent() ? Queue.GetCurrent()->Message.Message.ToString() : FString();
	}

END_DEFINE_SPEC(FSKKBHudToastSpec)

void FSKKBHudToastSpec::Define()
{
	BeforeEach([this]()
	{
		Queue = FSKKBHudToastQueue();
		Started.Reset();
		Dismissed.Reset();
	});

	It("freezes both cards across repeated warnings without a second start or early dismissal", [this]()
	{
		Queue.Push(Make(TEXT("First")));
		Queue.Push(Make(TEXT("Second")));
		Run(2.7f);
		if (!TestTrue(TEXT("crossfade"), Queue.GetCurrent().IsSet() && Queue.GetLeaving().IsSet())) return;
		const float CurrentAge = Queue.GetCurrent()->AgeS;
		const float LeavingAge = Queue.GetLeaving()->AgeS;
		Queue.SetBoundaryWarningActive(true);
		Queue.SetBoundaryWarningActive(true);
		Run(30.f);
		if (!TestTrue(TEXT("both cards held"), Queue.GetCurrent().IsSet() && Queue.GetLeaving().IsSet())) return;
		TestEqual(TEXT("current frozen"), Queue.GetCurrent()->AgeS, CurrentAge);
		TestEqual(TEXT("leaving frozen"), Queue.GetLeaving()->AgeS, LeavingAge);
		TestEqual(TEXT("no dismiss"), Dismissed.Num(), 0);
		Queue.SetBoundaryWarningActive(false);
		Run(Step);
		Queue.SetBoundaryWarningActive(true);
		Run(1.f);
		Queue.SetBoundaryWarningActive(false);
		Run(0.6f);
		TestEqual(TEXT("no replay"), Started.Num(), 2);
		TestEqual(TEXT("one dismiss"), Dismissed.Num(), 1);
		TestEqual(TEXT("second continues"), CurrentText(), FString(TEXT("Second")));
	});

	It("defers immediate messages behind a warning even when the waiting queue fills", [this]()
	{
		Queue.SetBoundaryWarningActive(true);
		Run(Step);
		for (int32 Index = 0; Index < FSKKBHudToastQueue::MaxWaiting; ++Index)
		{
			Queue.Push(Make(TEXT("Waiting")));
		}
		TestFalse(TEXT("overflow"), Queue.Push(Make(TEXT("Overflow"))));
		FSKKBHudToastMessage Now = Make(TEXT("Now"));
		Now.bShowNow = true;
		Queue.Push(Now);
		Run(1.f);
		TestEqual(TEXT("silent"), Started.Num(), 0);
		TestEqual(TEXT("capacity"), Queue.NumWaiting(), FSKKBHudToastQueue::MaxWaiting);
		Queue.SetBoundaryWarningActive(false);
		Run(Step);
		TestEqual(TEXT("priority"), CurrentText(), FString(TEXT("Now")));
	});

	It("builds the upgrade toast from the format, the coloured name and the new level", [this]()
	{
		const FText Format = FText::FromString(TEXT("{Name}が強化された！Lv.{Level}になった！"));
		const FText Name = FText::FromString(TEXT("ブースト"));
		const FLinearColor Colour = FLinearColor::FromSRGBColor(FColor(0xFF, 0x5C, 0x8A));
		const FSKKBHudToastMessage Message = SKKBHudRewardToast::ForUpgrade(Format, Name, Colour, nullptr, 2);
		TestEqual(TEXT("text"), Message.Message.ToString(),
			FText::FormatNamed(Format, TEXT("Name"), SKKBRichText::Coloured(Name, Colour), TEXT("Level"), FText::AsNumber(2)).ToString());
		TestFalse(TEXT("no chevrons"), Message.bShowChevrons);
		TestTrue(TEXT("own-colour icon"), Message.bIconOwnColours);
	});

	It("builds the unlock toast from the format and the coloured name", [this]()
	{
		const FText Format = FText::FromString(TEXT("{Name}が解放された！"));
		const FText Name = FText::FromString(TEXT("冷凍便"));
		const FLinearColor Colour = FLinearColor::FromSRGBColor(FColor(0x35, 0xC3, 0xEA));
		const FSKKBHudToastMessage Message = SKKBHudRewardToast::ForUnlock(Format, Name, Colour, nullptr);
		TestEqual(TEXT("text"), Message.Message.ToString(),
			FText::FormatNamed(Format, TEXT("Name"), SKKBRichText::Coloured(Name, Colour)).ToString());
		TestFalse(TEXT("no chevrons"), Message.bShowChevrons);
		TestTrue(TEXT("own-colour icon"), Message.bIconOwnColours);
	});

	It("shows a message for 0.5 s fade in, 3 s by default, 0.5 s fade out, then dismisses it", [this]()
	{
		Queue.Push(Make(TEXT("A")));
		Run(3.45f);
		TestEqual(TEXT("still current before 3.5 s"), CurrentText(), FString(TEXT("A")));
		Run(0.1f);
		TestFalse(TEXT("leaves after 3.5 s"), Queue.GetCurrent().IsSet());
		TestTrue(TEXT("fading out"), Queue.GetLeaving().IsSet());
		TestEqual(TEXT("not dismissed during the fade out"), Dismissed.Num(), 0);
		Run(0.5f);
		TestEqual(TEXT("dismissed after the fade out"), Dismissed, TArray<FString>{TEXT("A")});
		TestFalse(TEXT("nothing left"), Queue.GetLeaving().IsSet());
	});

	It("raises a show time below 2 s to 2 s", [this]()
	{
		Queue.Push(Make(TEXT("A"), 0.5f));
		Run(2.45f);
		TestTrue(TEXT("shown until 2.5 s"), Queue.GetCurrent().IsSet());
		Run(0.1f);
		TestFalse(TEXT("leaves after 2.5 s"), Queue.GetCurrent().IsSet());
	});

	It("keeps the shown message its minimum, then crosses to the next one", [this]()
	{
		Queue.Push(Make(TEXT("A"), 5.f));
		Queue.Push(Make(TEXT("B")));
		Run(2.45f);
		TestEqual(TEXT("A until 2.5 s"), CurrentText(), FString(TEXT("A")));
		TestEqual(TEXT("B waits"), Queue.NumWaiting(), 1);
		Run(0.1f);
		TestEqual(TEXT("B after 2.5 s"), CurrentText(), FString(TEXT("B")));
		if (TestTrue(TEXT("A fades out at the same time"), Queue.GetLeaving().IsSet() && Queue.GetCurrent().IsSet()))
		{
			TestNotEqual(TEXT("on the other card"), Queue.GetLeaving()->Slot, Queue.GetCurrent()->Slot);
		}
		TestEqual(TEXT("started in order"), Started, TArray<FString>{TEXT("A"), TEXT("B")});
	});

	It("switches at once when the shown message is past its minimum", [this]()
	{
		Queue.Push(Make(TEXT("A")));
		Run(3.f);
		Queue.Push(Make(TEXT("B")));
		Run(Step);
		TestEqual(TEXT("B"), CurrentText(), FString(TEXT("B")));
	});

	It("holds 10 waiting messages and ignores more", [this]()
	{
		Queue.Push(Make(TEXT("shown")));
		Run(Step);
		for (int32 Index = 0; Index < 10; ++Index)
		{
			TestTrue(TEXT("accepted"), Queue.Push(Make(TEXT("waiting"))));
		}
		TestFalse(TEXT("11th ignored"), Queue.Push(Make(TEXT("ignored"))));
		TestEqual(TEXT("waiting"), Queue.NumWaiting(), 10);
	});

	It("starts a show now message at once: the shown one fades out and the new one fades in", [this]()
	{
		Queue.Push(Make(TEXT("A"), 10.f));
		Run(0.6f);
		FSKKBHudToastMessage Now = Make(TEXT("N"));
		Now.bShowNow = true;
		Queue.Push(Now);
		Run(Step);
		TestEqual(TEXT("N is current"), CurrentText(), FString(TEXT("N")));
		if (TestTrue(TEXT("A fades out"), Queue.GetLeaving().IsSet()))
		{
			TestEqual(TEXT("A"), Queue.GetLeaving()->Message.Message.ToString(), FString(TEXT("A")));
			TestNotEqual(TEXT("on the other card"), Queue.GetLeaving()->Slot, Queue.GetCurrent()->Slot);
		}
		TestEqual(TEXT("started in order"), Started, TArray<FString>{TEXT("A"), TEXT("N")});
	});

	It("puts a show now message before the waiting ones, which keep their order", [this]()
	{
		Queue.Push(Make(TEXT("A")));
		Run(Step);
		Queue.Push(Make(TEXT("W1")));
		Queue.Push(Make(TEXT("W2")));
		FSKKBHudToastMessage Now = Make(TEXT("N"));
		Now.bShowNow = true;
		Queue.Push(Now);
		Run(20.f);
		TestEqual(TEXT("started in order"), Started, TArray<FString>{TEXT("A"), TEXT("N"), TEXT("W1"), TEXT("W2")});
	});

	It("ends a fading out message at once when a show now message cuts the shown one", [this]()
	{
		Queue.Push(Make(TEXT("A"), 10.f));
		Queue.Push(Make(TEXT("B"), 10.f));
		Run(2.55f);
		TestEqual(TEXT("B is current, A fades out"), CurrentText(), FString(TEXT("B")));
		FSKKBHudToastMessage Now = Make(TEXT("N"));
		Now.bShowNow = true;
		Queue.Push(Now);
		Run(Step);
		TestEqual(TEXT("A dismissed at once"), Dismissed, TArray<FString>{TEXT("A")});
		TestEqual(TEXT("N is current"), CurrentText(), FString(TEXT("N")));
		if (TestTrue(TEXT("B fades out"), Queue.GetLeaving().IsSet()))
		{
			TestEqual(TEXT("B"), Queue.GetLeaving()->Message.Message.ToString(), FString(TEXT("B")));
		}
	});

	It("lets a show now message into a full queue by dropping the newest waiting one", [this]()
	{
		Queue.Push(Make(TEXT("shown")));
		Run(Step);
		for (int32 Index = 0; Index < 10; ++Index)
		{
			Queue.Push(Make(*FString::Printf(TEXT("W%d"), Index)));
		}
		FSKKBHudToastMessage Now = Make(TEXT("N"));
		Now.bShowNow = true;
		TestTrue(TEXT("accepted"), Queue.Push(Now));
		TestEqual(TEXT("still 10 waiting"), Queue.NumWaiting(), 10);
		Run(60.f);
		TestEqual(TEXT("N second"), Started[1], FString(TEXT("N")));
		TestEqual(TEXT("W0 after it"), Started[2], FString(TEXT("W0")));
		TestFalse(TEXT("W9 dropped"), Started.Contains(TEXT("W9")));
		TestEqual(TEXT("all others shown"), Started.Num(), 11);
	});

	It("keeps a message without show now behind the shown one's minimum", [this]()
	{
		Queue.Push(Make(TEXT("A"), 10.f));
		Run(0.6f);
		Queue.Push(Make(TEXT("B")));
		Run(Step);
		TestEqual(TEXT("A stays"), CurrentText(), FString(TEXT("A")));
		TestFalse(TEXT("A does not fade out"), Queue.GetLeaving().IsSet());
	});

	It("fades in with ease out cubic from 40 below and out linearly to 40 below", [this]()
	{
		FSKKBHudToastCard Card;
		Card.AgeS = 0.f;
		TestEqual(TEXT("start opacity"), FSKKBHudToastQueue::Sample(Card, SlideY).Opacity, 0.f, Tolerance);
		TestEqual(TEXT("start offset"), FSKKBHudToastQueue::Sample(Card, SlideY).OffsetY, SlideY, Tolerance);
		Card.AgeS = 0.25f;
		TestEqual(TEXT("half opacity"), FSKKBHudToastQueue::Sample(Card, SlideY).Opacity, 0.875f, Tolerance);
		TestEqual(TEXT("half offset"), FSKKBHudToastQueue::Sample(Card, SlideY).OffsetY, 5.f, Tolerance);
		Card.AgeS = 2.f;
		TestEqual(TEXT("shown opacity"), FSKKBHudToastQueue::Sample(Card, SlideY).Opacity, 1.f, Tolerance);
		TestEqual(TEXT("shown offset"), FSKKBHudToastQueue::Sample(Card, SlideY).OffsetY, 0.f, Tolerance);
		Card.ExitAtS = 2.f;
		Card.AgeS = 2.25f;
		TestEqual(TEXT("out half opacity"), FSKKBHudToastQueue::Sample(Card, SlideY).Opacity, 0.5f, Tolerance);
		TestEqual(TEXT("out half offset"), FSKKBHudToastQueue::Sample(Card, SlideY).OffsetY, 20.f, Tolerance);
		Card.AgeS = 2.5f;
		TestEqual(TEXT("out end opacity"), FSKKBHudToastQueue::Sample(Card, SlideY).Opacity, 0.f, Tolerance);
		TestEqual(TEXT("out end offset"), FSKKBHudToastQueue::Sample(Card, SlideY).OffsetY, SlideY, Tolerance);
	});
}

#endif
