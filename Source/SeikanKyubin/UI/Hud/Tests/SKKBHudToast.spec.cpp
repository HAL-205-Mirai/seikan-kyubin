#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudToastQueue.h"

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
