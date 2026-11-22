#include "Misc/AutomationTest.h"

#include "Score/ScoreComboRules.h"
#include "Score/Tests/ScoreTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FScoreNearMissSpec, "SKKB.Score.NearMiss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSKKBScoreParams P;

	/** A body at PositionM with a 4 m radius, the radius the table's clearance values assume. */
	static FScoreBody MakeBody(int32 Id, const FVector& PositionM, float RadiusM = 4.f)
	{
		FScoreBody Body;
		Body.Id = Id;
		Body.PositionM = PositionM;
		Body.RadiusM = RadiusM;
		return Body;
	}

	/** A MakeBody whose near miss is held until the ship leaves its band, as a breakable's is. */
	static FScoreBody MakeDeferredBody(int32 Id, const FVector& PositionM, float RadiusM = 4.f)
	{
		FScoreBody Body = MakeBody(Id, PositionM, RadiusM);
		Body.bDeferNearMiss = true;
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

	void ExpectEventKind(const TCHAR* What, ESKKBScoreEventKind Actual, ESKKBScoreEventKind Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void ExpectSettleKind(const TCHAR* What, ESKKBSettleKind Actual, ESKKBSettleKind Expected)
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
			ExpectEventKind(TEXT("event kind"), First.Events[0].Kind, ESKKBScoreEventKind::NearMiss);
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
			ExpectEventKind(TEXT("event kind"), Frame.Events[0].Kind, ESKKBScoreEventKind::NearMiss);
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
			ExpectEventKind(TEXT("first kind"), Frame.Events[0].Kind, ESKKBScoreEventKind::NearMiss);
			ExpectEventKind(TEXT("second kind"), Frame.Events[1].Kind, ESKKBScoreEventKind::NearMiss);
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
						ESKKBSettleKind::Interrupt);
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
			ExpectEventKind(TEXT("near miss first"), Frame.Events[0].Kind, ESKKBScoreEventKind::NearMiss);
			ExpectEventKind(TEXT("sharp turn second"), Frame.Events[1].Kind,
				ESKKBScoreEventKind::SharpTurn);
		}
	});

	It("holds a deferred body's near miss until the ship leaves the band", [this]()
	{
		// A 4 m rock 6.5 m off the path: 6.5 - 1 - 4 = 1.5 m of clearance at the closest approach, flown at 40 m/s.
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(20.0, 6.5, 0.0)));
		const double StepM = 40.0 / 60.0;

		int32 EventCount = 0;
		int32 PaidStep = INDEX_NONE;
		bool bPaidInBand = false;
		bool bHeldEveryStepInBand = true;
		bool bSawBand = false;
		double NearestClearanceM = MAX_dbl;
		for (int32 StepIndex = 1; StepIndex <= 60; ++StepIndex)
		{
			FScoreStepInput Input = MakeStationaryInput();
			Input.FromM = FVector((StepIndex - 1) * StepM, 0.0, 0.0);
			Input.ToM = FVector(StepIndex * StepM, 0.0, 0.0);
			Input.Bodies = Bodies;
			const FVector ClosestM = FMath::ClosestPointOnSegment(Bodies[0].PositionM, Input.FromM, Input.ToM);
			const double ClearanceM = FVector::Dist(ClosestM, Bodies[0].PositionM) - 1.0 - 4.0;
			NearestClearanceM = FMath::Min(NearestClearanceM, ClearanceM);

			FScoreFrame Frame;
			ScoreCombo::DetectNearMiss(State, Input, P, Frame);
			EventCount += Frame.Events.Num();
			if (Frame.Events.Num() > 0 && PaidStep == INDEX_NONE)
			{
				PaidStep = StepIndex;
			}
			if (ClearanceM <= 3.0)
			{
				bSawBand = true;
				bPaidInBand = bPaidInBand || Frame.Events.Num() > 0;
				bHeldEveryStepInBand = bHeldEveryStepInBand && State.HeldNearMisses.Num() == 1;
			}
		}
		TestEqual(TEXT("the path's closest approach is 1.5 m of clearance"), NearestClearanceM, 1.5, 0.1);
		TestTrue(TEXT("the path went through the band"), bSawBand);
		TestFalse(TEXT("nothing was paid while the path was within 3 m"), bPaidInBand);
		TestTrue(TEXT("the near miss stayed held at every step inside the band"), bHeldEveryStepInBand);
		TestEqual(TEXT("the pass paid exactly one near miss"), EventCount, 1);
		TestEqual(TEXT("it pays on the first out-of-band segment"), PaidStep, 38);
		TestEqual(TEXT("pool"), State.Pool, 200.0, 1e-9);
		TestEqual(TEXT("nothing is held any more"), State.HeldNearMisses.Num(), 0);
	});

	It("never pays a held near miss while the ship stays inside the band", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		int32 EventCount = 0;
		for (int32 StepIndex = 0; StepIndex < 120; ++StepIndex)
		{
			FScoreFrame Frame;
			ScoreCombo::DetectNearMiss(State, Input, P, Frame);
			EventCount += Frame.Events.Num();
		}
		TestEqual(TEXT("two seconds inside the band paid nothing"), EventCount, 0);
		TestEqual(TEXT("the near miss is still held"), State.HeldNearMisses.Num(), 1);
	});

	It("drops a held near miss when the body broke", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		TestEqual(TEXT("one near miss is held"), State.HeldNearMisses.Num(), 1);

		// The component leaves a broken body out of Bodies and names it in BrokenBodyIds.
		FScoreStepInput Broken = MakeStationaryInput();
		Broken.BrokenBodyIds.Add(1);
		FScoreFrame Dropped;
		ScoreCombo::DetectNearMiss(State, Broken, P, Dropped);
		TestEqual(TEXT("a body that broke pays nothing"), Dropped.Events.Num(), 0);
		TestEqual(TEXT("pool"), State.Pool, 0.0, 1e-9);
		TestFalse(TEXT("no combo opened"), State.bComboActive);
		TestEqual(TEXT("nothing is held any more"), State.HeldNearMisses.Num(), 0);

		// Whatever the body does afterwards, the dropped near miss does not come back.
		Bodies[0].PositionM = FVector(0.0, 20.0, 0.0);
		FScoreFrame Later;
		ScoreCombo::DetectNearMiss(State, Input, P, Later);
		TestEqual(TEXT("the dropped near miss does not come back"), Later.Events.Num(), 0);
		TestEqual(TEXT("pool unchanged"), State.Pool, 0.0, 1e-9);
	});

	It("pays a held near miss whose body left the targets", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		TestEqual(TEXT("one near miss is held"), State.HeldNearMisses.Num(), 1);

		// Gone from the bodies and not broken: a destroyed or untagged rock did not break, so the pass pays.
		FScoreStepInput Gone = MakeStationaryInput();
		FScoreFrame Paid;
		ScoreCombo::DetectNearMiss(State, Gone, P, Paid);
		TestEqual(TEXT("the pass pays once"), Paid.Events.Num(), 1);
		TestEqual(TEXT("pool"), State.Pool, 200.0, 1e-9);
		TestEqual(TEXT("nothing is held any more"), State.HeldNearMisses.Num(), 0);
	});

	It("pays a held near miss at the burn base it was earned at", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.bBurning = true;
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		if (TestEqual(TEXT("one near miss is held"), State.HeldNearMisses.Num(), 1))
		{
			TestTrue(TEXT("held with the burn"), State.HeldNearMisses[0].bBurning);
		}

		// The ship leaves the band (4 m of clearance) with the afterburner off.
		Bodies[0].PositionM = FVector(0.0, 9.0, 0.0);
		Input.bBurning = false;
		FScoreFrame Paid;
		ScoreCombo::DetectNearMiss(State, Input, P, Paid);
		if (TestEqual(TEXT("leaving the band pays one near miss"), Paid.Events.Num(), 1))
		{
			TestEqual(TEXT("burning base"), Paid.Events[0].Base, 300.f, 1e-6f);
			TestEqualSensitive(TEXT("burning label"), Paid.Events[0].Label, FString(TEXT("ブーストニアミス")));
		}
		TestEqual(TEXT("pool"), State.Pool, 300.0, 1e-9);
	});

	It("keeps holding across a jump step", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		TestEqual(TEXT("one near miss is held"), State.HeldNearMisses.Num(), 1);

		// A jump has no clearance to read, even though the body is now far out of the band.
		Bodies[0].PositionM = FVector(0.0, 20.0, 0.0);
		Input.bSweepValid = false;
		FScoreFrame Jump;
		ScoreCombo::DetectNearMiss(State, Input, P, Jump);
		TestEqual(TEXT("the jump pays nothing"), Jump.Events.Num(), 0);
		TestEqual(TEXT("the near miss is still held"), State.HeldNearMisses.Num(), 1);

		Input.bSweepValid = true;
		FScoreFrame Paid;
		ScoreCombo::DetectNearMiss(State, Input, P, Paid);
		TestEqual(TEXT("the next real step pays it"), Paid.Events.Num(), 1);
		TestEqual(TEXT("nothing is held any more"), State.HeldNearMisses.Num(), 0);
	});

	It("drops a held near miss on a jump step when the body broke", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		TestEqual(TEXT("one near miss is held"), State.HeldNearMisses.Num(), 1);

		FScoreStepInput Jump = MakeStationaryInput();
		Jump.bSweepValid = false;
		Jump.BrokenBodyIds.Add(1);
		FScoreFrame Dropped;
		ScoreCombo::DetectNearMiss(State, Jump, P, Dropped);
		TestEqual(TEXT("the jump pays nothing"), Dropped.Events.Num(), 0);
		TestEqual(TEXT("the broken body's near miss is dropped"), State.HeldNearMisses.Num(), 0);
	});

	It("clears held near misses on Reset", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		TestEqual(TEXT("one near miss is held"), State.HeldNearMisses.Num(), 1);

		ScoreCombo::Reset(State);
		TestEqual(TEXT("the reset forgets it"), State.HeldNearMisses.Num(), 0);

		// Out of the band, so only a surviving held entry could pay now.
		Bodies[0].PositionM = FVector(0.0, 20.0, 0.0);
		FScoreFrame After;
		ScoreCombo::DetectNearMiss(State, Input, P, After);
		TestEqual(TEXT("the step after the reset pays nothing for it"), After.Events.Num(), 0);
	});

	It("drops only the near miss of the body that broke", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeDeferredBody(1, FVector(0.0, 7.0, 0.0)));
		Bodies.Add(MakeDeferredBody(2, FVector(0.0, -7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame Held;
		ScoreCombo::DetectNearMiss(State, Input, P, Held);
		TestEqual(TEXT("both near misses are held"), State.HeldNearMisses.Num(), 2);

		// Body 2 broke: it leaves Bodies and is named in BrokenBodyIds; body 1 is still in the band.
		TArray<FScoreBody> Whole;
		Whole.Add(Bodies[0]);
		FScoreStepInput Broke = MakeStationaryInput();
		Broke.Bodies = Whole;
		Broke.BrokenBodyIds.Add(2);
		FScoreFrame Dropped;
		ScoreCombo::DetectNearMiss(State, Broke, P, Dropped);
		TestEqual(TEXT("nothing is paid while body 1 is in the band"), Dropped.Events.Num(), 0);
		if (TestEqual(TEXT("only body 1 is still held"), State.HeldNearMisses.Num(), 1))
		{
			TestEqual(TEXT("the held body"), State.HeldNearMisses[0].BodyId, 1);
		}

		Whole[0].PositionM = FVector(0.0, 9.0, 0.0);
		FScoreFrame Paid;
		ScoreCombo::DetectNearMiss(State, Broke, P, Paid);
		TestEqual(TEXT("the body that stayed whole pays when the ship leaves its band"), Paid.Events.Num(), 1);
		TestEqual(TEXT("pool"), State.Pool, 200.0, 1e-9);
	});

	It("pays a plain body at once while holding a deferred one", [this]()
	{
		FScoreComboState State;
		TArray<FScoreBody> Bodies;
		Bodies.Add(MakeBody(1, FVector(0.0, 7.0, 0.0)));
		Bodies.Add(MakeDeferredBody(2, FVector(0.0, -7.0, 0.0)));
		FScoreStepInput Input = MakeStationaryInput();
		Input.Bodies = Bodies;

		FScoreFrame First;
		ScoreCombo::DetectNearMiss(State, Input, P, First);
		TestEqual(TEXT("the plain body pays this step"), First.Events.Num(), 1);
		if (TestEqual(TEXT("the deferred body is held"), State.HeldNearMisses.Num(), 1))
		{
			TestEqual(TEXT("the held body"), State.HeldNearMisses[0].BodyId, 2);
		}

		FScoreFrame Second;
		ScoreCombo::DetectNearMiss(State, Input, P, Second);
		TestEqual(TEXT("both stay quiet while the ship is in the bands"), Second.Events.Num(), 0);

		Bodies[1].PositionM = FVector(0.0, -9.0, 0.0);
		FScoreFrame Third;
		ScoreCombo::DetectNearMiss(State, Input, P, Third);
		TestEqual(TEXT("the deferred body pays when the ship leaves its band"), Third.Events.Num(), 1);
		TestEqual(TEXT("pool"), State.Pool, 400.0, 1e-9);
	});
}

#endif
