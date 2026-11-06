#include "Misc/AutomationTest.h"

#include "Score/ScoreComboRules.h"
#include "Score/Tests/ScoreTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FScoreNearMissSpec, "SeikanKyubin.Score.NearMiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSeikanScoreParams P;

	/** A body at PositionM with a 4 m radius, the radius the table's clearance values assume. */
	static FScoreBody MakeBody(int32 Id, const FVector& PositionM, float RadiusM = 4.f)
	{
		FScoreBody Body;
		Body.Id = Id;
		Body.PositionM = PositionM;
		Body.RadiusM = RadiusM;
		return Body;
	}

	/** A step with a 1 m ship sitting at the origin: a body at (0, y, 0) has clearance y - 5. */
	static FScoreStepInput MakeStationaryInput(float SpeedMs = 40.f)
	{
		FScoreStepInput Input;
		Input.ShipRadiusM = 1.f;
		Input.SpeedMs = SpeedMs;
		return Input;
	}

	void ExpectEventKind(const TCHAR* What, ESeikanScoreEventKind Actual, ESeikanScoreEventKind Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void ExpectSettleKind(const TCHAR* What, ESeikanSettleKind Actual, ESeikanSettleKind Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

END_DEFINE_SPEC(FScoreNearMissSpec)

void FScoreNearMissSpec::Define()
{
	BeforeEach([this]()
	{
		P = MakeScoreTestParams();
	});

	It("scores a pass once", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame First;
		ScoreCombo::DetectNearMiss(State, Input, P, First);
		if (TestEqual(TEXT("one event"), First.Events.Num(), 1))
		{
			ExpectEventKind(TEXT("event kind"), First.Events[0].Kind, ESeikanScoreEventKind::NearMiss);
			TestEqual(TEXT("base"), First.Events[0].Base, 200.f, 1e-6f);
			TestEqual(TEXT("mult step"), First.Events[0].MultStep, 0.25f, 1e-6f);
			TestEqualSensitive(TEXT("label"), First.Events[0].Label, FString(TEXT("ニアミス")));
		}
		TestEqual(TEXT("pool"), State.Pool, 200.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 1.25f, 1e-6f);
		TestTrue(TEXT("latched"), State.LatchedBodyIds.Contains(1));

		FScoreFrame Again;
		ScoreCombo::DetectNearMiss(State, Input, P, Again);
		ScoreCombo::DetectNearMiss(State, Input, P, Again);
		TestEqual(TEXT("no further events while latched"), Again.Events.Num(), 0);
		TestEqual(TEXT("pool unchanged"), State.Pool, 200.0, 1e-9);
	});

	It("pays the burning base", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.bBurning = true;
		Input.Bodies = Bodies;

		FScoreFrame Frame;
		ScoreCombo::DetectNearMiss(State, Input, P, Frame);
		if (TestEqual(TEXT("one event"), Frame.Events.Num(), 1))
		{
			ExpectEventKind(TEXT("event kind"), Frame.Events[0].Kind, ESeikanScoreEventKind::NearMiss);
			TestEqual(TEXT("burning base"), Frame.Events[0].Base, 300.f, 1e-6f);
			TestEqual(TEXT("mult step"), Frame.Events[0].MultStep, 0.25f, 1e-6f);
			TestEqualSensitive(TEXT("burning label"), Frame.Events[0].Label,
				FString(TEXT("ブーストニアミス")));
		}
		TestEqual(TEXT("pool"), State.Pool, 300.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 1.25f, 1e-6f);
	});

	It("keeps the latch until past 4.5 m", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame First;
		ScoreCombo::DetectNearMiss(State, Input, P, First);
		TestEqual(TEXT("first pass"), First.Events.Num(), 1);

		Bodies[0].PositionM = FVector(0.0, 8.6, 0.0);
		FScoreFrame Open;
		ScoreCombo::DetectNearMiss(State, Input, P, Open);
		TestEqual(TEXT("3.6 m is not a rearm"), Open.Events.Num(), 0);
		TestTrue(TEXT("still latched at 3.6 m"), State.LatchedBodyIds.Contains(1));

		Bodies[0].PositionM = FVector(0.0, 7.0, 0.0);
		FScoreFrame Inside;
		ScoreCombo::DetectNearMiss(State, Input, P, Inside);
		TestEqual(TEXT("no second event while latched"), Inside.Events.Num(), 0);

		Bodies[0].PositionM = FVector(0.0, 9.5, 0.0);
		FScoreFrame AtEdge;
		ScoreCombo::DetectNearMiss(State, Input, P, AtEdge);
		TestEqual(TEXT("exactly 4.5 m is not a rearm"), AtEdge.Events.Num(), 0);
		TestTrue(TEXT("still latched at exactly 4.5 m"), State.LatchedBodyIds.Contains(1));

		Bodies[0].PositionM = FVector(0.0, 7.0, 0.0);
		FScoreFrame Latched;
		ScoreCombo::DetectNearMiss(State, Input, P, Latched);
		TestEqual(TEXT("no event after 4.5 m"), Latched.Events.Num(), 0);

		Bodies[0].PositionM = FVector(0.0, 9.51, 0.0);
		FScoreFrame Rearm;
		ScoreCombo::DetectNearMiss(State, Input, P, Rearm);
		TestEqual(TEXT("past 4.5 m scores nothing by itself"), Rearm.Events.Num(), 0);
		TestFalse(TEXT("latch removed"), State.LatchedBodyIds.Contains(1));

		Bodies[0].PositionM = FVector(0.0, 7.0, 0.0);
		FScoreFrame Second;
		ScoreCombo::DetectNearMiss(State, Input, P, Second);
		TestEqual(TEXT("second event"), Second.Events.Num(), 1);
		TestEqual(TEXT("pool"), State.Pool, 400.0, 1e-9);
	});

	It("needs 30 m/s without latching", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput(29.9f);
		Input.Bodies = Bodies;

		FScoreFrame Slow;
		ScoreCombo::DetectNearMiss(State, Input, P, Slow);
		TestEqual(TEXT("below the speed, no event"), Slow.Events.Num(), 0);
		TestFalse(TEXT("a slow pass does not latch"), State.LatchedBodyIds.Contains(1));

		Input.SpeedMs = 30.f;
		FScoreFrame Fast;
		ScoreCombo::DetectNearMiss(State, Input, P, Fast);
		TestEqual(TEXT("at the speed, one event"), Fast.Events.Num(), 1);
	});

	It("honours the band's edge", [this]()
	{
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 8.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreComboState AtEdgeState;
		FScoreFrame AtEdge;
		ScoreCombo::DetectNearMiss(AtEdgeState, Input, P, AtEdge);
		TestEqual(TEXT("3 m scores"), AtEdge.Events.Num(), 1);

		Bodies[0].PositionM = FVector(0.0, 8.01, 0.0);
		FScoreComboState BeyondState;
		FScoreFrame Beyond;
		ScoreCombo::DetectNearMiss(BeyondState, Input, P, Beyond);
		TestEqual(TEXT("beyond 3 m does not score"), Beyond.Events.Num(), 0);
		TestFalse(TEXT("outside the band does not latch"), BeyondState.LatchedBodyIds.Contains(1));
	});

	It("does not score the contact step", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 4.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Contact;
		ScoreCombo::DetectNearMiss(State, Input, P, Contact);
		TestEqual(TEXT("contact scores nothing"), Contact.Events.Num(), 0);
		TestTrue(TEXT("contact latches"), State.LatchedBodyIds.Contains(1));

		Bodies[0].PositionM = FVector(0.0, 7.0, 0.0);
		FScoreFrame After;
		ScoreCombo::DetectNearMiss(State, Input, P, After);
		TestEqual(TEXT("the pass after contact scores nothing"), After.Events.Num(), 0);
	});

	It("catches a pass inside one long step", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.FromM = FVector(0.0, 0.0, -50.0);
		Input.ToM = FVector(0.0, 0.0, 50.0);
		Input.Bodies = Bodies;

		FScoreFrame Frame;
		ScoreCombo::DetectNearMiss(State, Input, P, Frame);
		TestEqual(TEXT("one event"), Frame.Events.Num(), 1);
	});

	It("skips an invalid sweep but keeps its latch", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.bSweepValid = false;
		Input.Bodies = Bodies;

		FScoreFrame Jump;
		ScoreCombo::DetectNearMiss(State, Input, P, Jump);
		TestEqual(TEXT("a jump scores nothing"), Jump.Events.Num(), 0);
		TestEqual(TEXT("the latch set stays empty"), State.LatchedBodyIds.Num(), 0);

		TArray<int32> LatchIds;
		LatchIds.Add(1);
		Input.LatchBodyIds = LatchIds;
		FScoreComboState TouchedState;
		FScoreFrame Touched;
		ScoreCombo::DetectNearMiss(TouchedState, Input, P, Touched);
		TestEqual(TEXT("a jump with a contact scores nothing"), Touched.Events.Num(), 0);
		TestTrue(TEXT("the contact stays latched"), TouchedState.LatchedBodyIds.Contains(1));

		Input.bSweepValid = true;
		FScoreFrame Next;
		ScoreCombo::DetectNearMiss(TouchedState, Input, P, Next);
		TestEqual(TEXT("the latched body does not score next step"), Next.Events.Num(), 0);
		TestTrue(TEXT("the latch still holds"), TouchedState.LatchedBodyIds.Contains(1));
	});

	It("honours a contact latch", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		TArray<int32> LatchIds;
		LatchIds.Add(1);
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;
		Input.LatchBodyIds = LatchIds;

		FScoreFrame Frame;
		ScoreCombo::DetectNearMiss(State, Input, P, Frame);
		TestEqual(TEXT("a latched body scores nothing"), Frame.Events.Num(), 0);
		TestTrue(TEXT("still latched"), State.LatchedBodyIds.Contains(1));
	});

	It("scores two bodies in one step", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		Bodies.Add(MakeBody(2, FVector(0.0, -7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Frame;
		ScoreCombo::DetectNearMiss(State, Input, P, Frame);
		if (TestEqual(TEXT("two events"), Frame.Events.Num(), 2))
		{
			ExpectEventKind(TEXT("first kind"), Frame.Events[0].Kind, ESeikanScoreEventKind::NearMiss);
			ExpectEventKind(TEXT("second kind"), Frame.Events[1].Kind, ESeikanScoreEventKind::NearMiss);
			TestEqual(TEXT("first base"), Frame.Events[0].Base, 200.f, 1e-6f);
			TestEqual(TEXT("second base"), Frame.Events[1].Base, 200.f, 1e-6f);
		}
		TestEqual(TEXT("pool"), State.Pool, 400.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 1.5f, 1e-6f);
	});

	It("pays a near miss before a fast crash", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 0.0, 0.0)));

		const float SpeedMs = 100.f;
		const float Dt = 1.f / 60.f;
		const double StepM = SpeedMs * Dt;

		// 11 m out, straight at the body: the band is crossed twice before the 5 m contact surface.
		FVector From(11.0, 0.0, 0.0);
		int32 EventCount = 0;
		bool bSawSettle = false;
		for (int32 Index = 0; Index < 10; ++Index)
		{
			const FVector To = From - FVector(StepM, 0.0, 0.0);
			FScoreStepInput Input;
			Input.FromM = From;
			Input.ToM = To;
			Input.ShipRadiusM = 1.f;
			Input.SpeedMs = SpeedMs;
			Input.Bodies = Bodies;
			Input.bPlanetHit = FVector::Dist(To, Bodies[0].PositionM)
				<= static_cast<double>(Input.ShipRadiusM + Bodies[0].RadiusM);

			const FScoreFrame Frame = ScoreCombo::Step(State, Input, Dt, P);
			EventCount += Frame.Events.Num();
			if (Frame.Settles.Num() > 0)
			{
				bSawSettle = true;
				if (TestEqual(TEXT("one settle"), Frame.Settles.Num(), 1))
				{
					ExpectSettleKind(TEXT("interrupt settle"), Frame.Settles[0].Kind,
						ESeikanSettleKind::Interrupt);
					TestEqual(TEXT("interrupt pays the pool and mult"), Frame.Settles[0].Score, 250.0, 1e-9);
				}
			}
			From = To;
			if (Input.bPlanetHit)
			{
				break;
			}
		}
		TestTrue(TEXT("the crash settled"), bSawSettle);
		TestEqual(TEXT("exactly one near miss"), EventCount, 1);
	});

	It("keeps the combo open through a long near-miss step", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 5.f, P);
		TestEqual(TEXT("one event"), Frame.Events.Num(), 1);
		TestEqual(TEXT("no settle"), Frame.Settles.Num(), 0);
		TestTrue(TEXT("combo open"), State.bComboActive);
		TestEqual(TEXT("the event refreshed the window"), State.ComboTimer, 3.f, 1e-6f);
	});

	It("keeps the near miss before the sharp turn in one step", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;
		Input.TurnAmountDeg = 30.f;
		Input.TurnRateRatio = 1.f;

		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		if (TestEqual(TEXT("two events"), Frame.Events.Num(), 2))
		{
			ExpectEventKind(TEXT("near miss first"), Frame.Events[0].Kind, ESeikanScoreEventKind::NearMiss);
			ExpectEventKind(TEXT("sharp turn second"), Frame.Events[1].Kind,
				ESeikanScoreEventKind::SharpTurn);
		}
	});
}

#endif
