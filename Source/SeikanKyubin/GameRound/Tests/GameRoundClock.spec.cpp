#include "CoreMinimal.h"

#include "Misc/AutomationTest.h"

#include "GameRound/GameRoundClock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FGameRoundClockSpec, "SKKB.GameRound.Clock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FGameRoundClockState State;
END_DEFINE_SPEC(FGameRoundClockSpec)

void FGameRoundClockSpec::Define()
{
	BeforeEach([this]()
	{
		State = FGameRoundClockState();
	});

	Describe("ResolveEnabled", [this]()
	{
		It("follows the project setting while the console override is -1", [this]()
		{
			TestTrue(TEXT("setting on"), GameRoundClock::ResolveEnabled(-1, true));
			TestFalse(TEXT("setting off"), GameRoundClock::ResolveEnabled(-1, false));
		});

		It("lets 0 and 1 override the project setting", [this]()
		{
			TestFalse(TEXT("0 over setting on"), GameRoundClock::ResolveEnabled(0, true));
			TestTrue(TEXT("1 over setting off"), GameRoundClock::ResolveEnabled(1, false));
		});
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

	It("starts again from the full time", [this]()
	{
		GameRoundClock::Start(State, 1.f, true);
		GameRoundClock::Step(State, 2.f);
		GameRoundClock::Start(State, 60.f, true);
		TestEqual(TEXT("time left"), State.TimeLeftS, 60.f);
		TestFalse(TEXT("ended"), State.bEnded);
	});
}

#endif
