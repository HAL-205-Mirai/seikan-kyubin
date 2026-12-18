#include "CoreMinimal.h"

#include "Misc/AutomationTest.h"

#include "GameRound/GameRoundClock.h"
#include "GameRound/GameRoundClockComponent.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FGameRoundClockSpec, "SKKB.GameRound.Clock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FGameRoundClockState State;
	IConsoleVariable* Duration = nullptr;
	float DurationBefore = 0.f;
END_DEFINE_SPEC(FGameRoundClockSpec)

void FGameRoundClockSpec::Define()
{
	BeforeEach([this]()
	{
		State = FGameRoundClockState();
	});

	It("does not count before Start", [this]()
	{
		TestFalse(TEXT("ended"), GameRoundClock::Step(State, 1.f));
		TestEqual(TEXT("time left"), State.TimeLeftS, 0.f);
	});

	It("holds the full time when disabled", [this]()
	{
		GameRoundClock::Start(State, 60.f, false);
		TestFalse(TEXT("ended"), GameRoundClock::Step(State, 5.f));
		TestEqual(TEXT("time left"), State.TimeLeftS, 60.f);
		TestFalse(TEXT("running"), State.bRunning);
	});

	It("counts down when enabled", [this]()
	{
		GameRoundClock::Start(State, 60.f, true);
		GameRoundClock::Step(State, 1.5f);
		TestEqual(TEXT("time left"), State.TimeLeftS, 58.5f, 1e-5f);
		TestTrue(TEXT("running"), State.bRunning);
	});

	It("ignores a zero or negative step", [this]()
	{
		GameRoundClock::Start(State, 60.f, true);
		GameRoundClock::Step(State, 0.f);
		GameRoundClock::Step(State, -1.f);
		TestEqual(TEXT("time left"), State.TimeLeftS, 60.f);
	});

	It("stops at zero and reports the end once", [this]()
	{
		GameRoundClock::Start(State, 1.f, true);
		TestFalse(TEXT("before zero"), GameRoundClock::Step(State, 0.5f));
		TestTrue(TEXT("crossing zero"), GameRoundClock::Step(State, 2.f));
		TestFalse(TEXT("after the end"), GameRoundClock::Step(State, 1.f));
		TestEqual(TEXT("time left"), State.TimeLeftS, 0.f);
		TestTrue(TEXT("ended"), State.bEnded);
		TestFalse(TEXT("running"), State.bRunning);
	});

	It("ages the end from the step after it reaches zero", [this]()
	{
		GameRoundClock::Start(State, 1.f, true);
		GameRoundClock::Step(State, 2.f);
		TestEqual(TEXT("end age on the ending step"), State.EndAgeS, 0.f);
		GameRoundClock::Step(State, 0.5f);
		GameRoundClock::Step(State, 0.25f);
		TestEqual(TEXT("end age after it"), State.EndAgeS, 0.75f, 1e-5f);
	});

	It("starts again from the full time", [this]()
	{
		GameRoundClock::Start(State, 1.f, true);
		GameRoundClock::Step(State, 2.f);
		GameRoundClock::Start(State, 60.f, true);
		TestEqual(TEXT("time left"), State.TimeLeftS, 60.f);
		TestFalse(TEXT("ended"), State.bEnded);
	});

	Describe("the opening", [this]()
	{
		It("does not age before BeginIntro", [this]()
		{
			FGameRoundIntroState Intro;
			TestFalse(TEXT("ended"), GameRoundClock::StepIntro(Intro, 1.f));
			TestEqual(TEXT("age"), Intro.AgeS, 0.f);
			TestFalse(TEXT("playing"), Intro.bPlaying);
		});

		It("plays for its length, reports the end once and keeps counting", [this]()
		{
			FGameRoundIntroState Intro;
			GameRoundClock::BeginIntro(Intro, 5.f);
			TestTrue(TEXT("playing at the start"), Intro.bPlaying);
			TestFalse(TEXT("before the end"), GameRoundClock::StepIntro(Intro, 4.9f));
			TestTrue(TEXT("still playing"), Intro.bPlaying);
			TestTrue(TEXT("reaching the end"), GameRoundClock::StepIntro(Intro, 0.2f));
			TestFalse(TEXT("over"), Intro.bPlaying);
			TestFalse(TEXT("after the end"), GameRoundClock::StepIntro(Intro, 1.f));
			TestEqual(TEXT("age keeps counting"), Intro.AgeS, 6.1f, 1e-5f);
		});

		It("ignores a zero or negative step", [this]()
		{
			FGameRoundIntroState Intro;
			GameRoundClock::BeginIntro(Intro, 5.f);
			GameRoundClock::StepIntro(Intro, 0.f);
			GameRoundClock::StepIntro(Intro, -1.f);
			TestEqual(TEXT("age"), Intro.AgeS, 0.f);
		});
	});

	Describe("the component's round length", [this]()
	{
		BeforeEach([this]()
		{
			Duration = IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Round.DurationS"));
			TestNotNull(TEXT("skkb.Round.DurationS"), Duration);
			DurationBefore = Duration ? Duration->GetFloat() : 0.f;
		});

		AfterEach([this]()
		{
			if (Duration)
			{
				Duration->Set(DurationBefore, ECVF_SetByCode);
			}
		});

		It("is skkb.Round.DurationS while that is above 0, else 3 minutes without a player setting", [this]()
		{
			UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			Duration->Set(10.f, ECVF_SetByCode);
			RoundClock->BeginRoundForTest(true, 0.f);
			TestEqual(TEXT("forced"), RoundClock->GetRoundDurationS(), 10.f);
			Duration->Set(0.f, ECVF_SetByCode);
			TestEqual(TEXT("a running round keeps its length"), RoundClock->GetRoundDurationS(), 10.f);
			RoundClock->ResetRound();
			TestEqual(TEXT("the default for the next round"), RoundClock->GetRoundDurationS(), 180.f);
		});
	});

	Describe("the component's BeginRound", [this]()
	{
		It("plays no opening and holds the full time when the round is off", [this]()
		{
			UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			RoundClock->BeginRoundForTest(false, 5.f);
			TestFalse(TEXT("no opening"), RoundClock->IsIntroPlaying());
			TestFalse(TEXT("no opening age"), RoundClock->GetIntroAgeS().IsSet());
			TestFalse(TEXT("no countdown"), RoundClock->IsRunning());
			RoundClock->AdvanceForTest(10.f);
			TestEqual(TEXT("full time held"), RoundClock->GetTimeLeftS(), RoundClock->GetRoundDurationS());
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS() + 1.f);
			TestFalse(TEXT("never ends"), RoundClock->HasEnded());
			TestFalse(TEXT("no end age"), RoundClock->GetEndAgeS().IsSet());
			TestTrue(TEXT("always in play"), RoundClock->IsInPlay());
		});

		It("is in play only between the opening and the end, and times the end", [this]()
		{
			UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			int32 EndedBroadcasts = 0;
			RoundClock->OnRoundEnded.AddLambda([&EndedBroadcasts]() { ++EndedBroadcasts; });
			RoundClock->BeginRoundForTest(true, 5.f);
			TestFalse(TEXT("not in play during the opening"), RoundClock->IsInPlay());
			RoundClock->AdvanceForTest(5.f);
			TestTrue(TEXT("in play after the opening"), RoundClock->IsInPlay());
			TestFalse(TEXT("no end age before the end"), RoundClock->GetEndAgeS().IsSet());
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());
			TestFalse(TEXT("not in play after the end"), RoundClock->IsInPlay());
			TestEqual(TEXT("end age at the end"), RoundClock->GetEndAgeS().Get(-1.f), 0.f);
			RoundClock->AdvanceForTest(1.5f);
			TestEqual(TEXT("end age after the end"), RoundClock->GetEndAgeS().Get(-1.f), 1.5f, 1e-4f);
			TestEqual(TEXT("one end broadcast"), EndedBroadcasts, 1);
		});

		It("counts down at once with a 0 s opening", [this]()
		{
			UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			RoundClock->BeginRoundForTest(true, 0.f);
			TestFalse(TEXT("no opening"), RoundClock->GetIntroAgeS().IsSet());
			TestTrue(TEXT("counting"), RoundClock->IsRunning());
		});

		It("counts down only after the opening when the round is on", [this]()
		{
			UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			RoundClock->BeginRoundForTest(true, 5.f);
			TestTrue(TEXT("opening plays"), RoundClock->IsIntroPlaying());
			RoundClock->AdvanceForTest(4.f);
			TestFalse(TEXT("no countdown during the opening"), RoundClock->IsRunning());
			TestEqual(TEXT("full time during the opening"), RoundClock->GetTimeLeftS(), RoundClock->GetRoundDurationS());
			RoundClock->AdvanceForTest(1.f);
			TestFalse(TEXT("opening over"), RoundClock->IsIntroPlaying());
			TestTrue(TEXT("counting after it"), RoundClock->IsRunning());
			RoundClock->AdvanceForTest(1.f);
			TestEqual(TEXT("one second gone"), RoundClock->GetTimeLeftS(), RoundClock->GetRoundDurationS() - 1.f, 1e-4f);
		});
	});

	Describe("the component's ResetRound", [this]()
	{
		It("is in play and not waiting before any round, as a world without a round plays freely", [this]()
		{
			const UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			TestFalse(TEXT("not waiting"), RoundClock->IsWaitingForRound());
			TestTrue(TEXT("in play"), RoundClock->IsInPlay());
		});

		It("waits with the full time and no opening or end, out of play, until the next BeginRound", [this]()
		{
			UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GetTransientPackage());
			int32 EndedBroadcasts = 0;
			RoundClock->OnRoundEnded.AddLambda([&EndedBroadcasts]() { ++EndedBroadcasts; });
			RoundClock->BeginRoundForTest(true, 0.f);
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS() + 1.f);
			TestTrue(TEXT("ended before the reset"), RoundClock->HasEnded());

			RoundClock->ResetRound();
			TestTrue(TEXT("waiting"), RoundClock->IsWaitingForRound());
			TestFalse(TEXT("not in play"), RoundClock->IsInPlay());
			TestFalse(TEXT("not ended"), RoundClock->HasEnded());
			TestFalse(TEXT("no end age"), RoundClock->GetEndAgeS().IsSet());
			TestFalse(TEXT("no opening age"), RoundClock->GetIntroAgeS().IsSet());
			TestFalse(TEXT("no countdown"), RoundClock->IsRunning());
			RoundClock->AdvanceForTest(10.f);
			TestEqual(TEXT("full time held"), RoundClock->GetTimeLeftS(), RoundClock->GetRoundDurationS());
			TestEqual(TEXT("no second end broadcast"), EndedBroadcasts, 1);

			RoundClock->BeginRoundForTest(true, 5.f);
			TestFalse(TEXT("not waiting after BeginRound"), RoundClock->IsWaitingForRound());
			TestTrue(TEXT("the opening plays again"), RoundClock->IsIntroPlaying());
		});
	});

	Describe("the component's tick", [this]()
	{
		It("runs after the frame's deliveries, so one in the round's last frame is still in play", [this]()
		{
			TestEqual(TEXT("tick group"), GetDefault<UGameRoundClockComponent>()->PrimaryComponentTick.TickGroup.GetValue(), TG_PostUpdateWork);
		});
	});
}

#endif
