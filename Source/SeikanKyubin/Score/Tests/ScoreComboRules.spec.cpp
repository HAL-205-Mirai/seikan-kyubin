#include "Misc/AutomationTest.h"

#include "Score/ScoreComboRules.h"
#include "Score/Tests/ScoreTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FScoreComboRulesSpec, "SKKB.Score.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSKKBScoreParams P;
	const TArray<FScoreDelivery> OneDelivery = { FScoreDelivery() };

	/** An input with every field at zero: stationary, not burning, not drifting, no bodies. */
	static FScoreStepInput MakeInput()
	{
		return FScoreStepInput();
	}

	void ExpectEventKind(const TCHAR* What, ESKKBScoreEventKind Actual, ESKKBScoreEventKind Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void ExpectSettleKind(const TCHAR* What, ESKKBSettleKind Actual, ESKKBSettleKind Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

END_DEFINE_SPEC(FScoreComboRulesSpec)

void FScoreComboRulesSpec::Define()
{
	BeforeEach([this]()
	{
		P = MakeScoreTestParams();
	});

	It("pins the default numbers", [this]()
	{
		const FSKKBScoreParams D;

		TestEqual(TEXT("ComboWindowSeconds"), D.ComboWindowSeconds, 3.f, 1e-6f);
		TestEqual(TEXT("MultMax"), D.MultMax, 5.f, 1e-6f);
		TestEqual(TEXT("EnergyMax"), D.EnergyMax, 1000.f, 1e-6f);
		TestEqual(TEXT("AfterburnerEnergyCost"), D.AfterburnerEnergyCost, 110.f, 1e-6f);
		TestEqual(TEXT("RateMove"), D.RateMove, 5.f, 1e-6f);
		TestEqual(TEXT("RateMid"), D.RateMid, 15.f, 1e-6f);
		TestEqual(TEXT("RateHigh"), D.RateHigh, 40.f, 1e-6f);
		TestEqual(TEXT("RateBurn"), D.RateBurn, 60.f, 1e-6f);
		TestEqual(TEXT("SpeedMoveMin"), D.SpeedMoveMin, 5.f, 1e-6f);
		TestEqual(TEXT("SpeedMid"), D.SpeedMid, 50.f, 1e-6f);
		TestEqual(TEXT("SpeedHigh"), D.SpeedHigh, 80.f, 1e-6f);
		TestEqual(TEXT("SpeedBurnTier"), D.SpeedBurnTier, 95.f, 1e-6f);
		TestEqual(TEXT("NearMiss.BasePoints"), D.NearMiss.BasePoints, 200.f, 1e-6f);
		TestEqual(TEXT("NearMiss.MultStep"), D.NearMiss.MultStep, 0.25f, 1e-6f);
		TestTrue(TEXT("NearMiss.bRefreshesWindow"), D.NearMiss.bRefreshesWindow);
		TestEqual(TEXT("NearMissBurnBase"), D.NearMissBurnBase, 300.f, 1e-6f);
		TestEqual(TEXT("SharpTurn.BasePoints"), D.SharpTurn.BasePoints, 100.f, 1e-6f);
		TestEqual(TEXT("SharpTurn.MultStep"), D.SharpTurn.MultStep, 0.25f, 1e-6f);
		TestTrue(TEXT("SharpTurn.bRefreshesWindow"), D.SharpTurn.bRefreshesWindow);
		TestEqual(TEXT("Drift.BasePoints"), D.Drift.BasePoints, 50.f, 1e-6f);
		TestEqual(TEXT("Drift.MultStep"), D.Drift.MultStep, 0.25f, 1e-6f);
		TestTrue(TEXT("Drift.bRefreshesWindow"), D.Drift.bRefreshesWindow);
		TestEqual(TEXT("Delivery.BasePoints"), D.Delivery.BasePoints, 400.f, 1e-6f);
		TestEqual(TEXT("Delivery.MultStep"), D.Delivery.MultStep, 0.5f, 1e-6f);
		TestTrue(TEXT("Delivery.bRefreshesWindow"), D.Delivery.bRefreshesWindow);
		TestEqual(TEXT("DeliveryRuleFailedScale"), D.DeliveryRuleFailedScale, 0.5f, 1e-6f);
		TestEqual(TEXT("NearMissClearanceM"), D.NearMissClearanceM, 3.f, 1e-6f);
		TestEqual(TEXT("NearMissRearmScale"), D.NearMissRearmScale, 1.5f, 1e-6f);
		TestEqual(TEXT("NearMissMinSpeed"), D.NearMissMinSpeed, 30.f, 1e-6f);
		TestEqual(TEXT("SharpTurnAngleDeg"), D.SharpTurnAngleDeg, 30.f, 1e-6f);
		TestEqual(TEXT("SharpTurnRateRatio"), D.SharpTurnRateRatio, 0.75f, 1e-6f);
		TestEqual(TEXT("SharpTurnMinSpeed"), D.SharpTurnMinSpeed, 10.f, 1e-6f);
		TestEqual(TEXT("SharpTurnCooldownSeconds"), D.SharpTurnCooldownSeconds, 0.6f, 1e-6f);
		TestEqual(TEXT("PlanetContactRearmSeconds"), D.PlanetContactRearmSeconds, 0.35f, 1e-6f);
		TestEqual(TEXT("InterruptPayoutRatio"), D.InterruptPayoutRatio, 1.f, 1e-6f);

		const FSKKBScoreEventParams E;
		TestEqual(TEXT("BasePoints default"), E.BasePoints, 0.f, 1e-6f);
		TestEqual(TEXT("MultStep default"), E.MultStep, 0.f, 1e-6f);
		TestTrue(TEXT("bRefreshesWindow default"), E.bRefreshesWindow);
	});

	It("pays the flight table, not burning", [this]()
	{
		struct FCase
		{
			float Speed;
			double Expected;
		};
		const FCase Cases[] = {
			{ 4.9f, 0.0 }, { 5.f, 5.0 }, { 50.f, 15.0 }, { 80.f, 40.0 }, { 95.f, 60.0 }
		};
		for (const FCase& Case : Cases)
		{
			FScoreComboState State;
			FScoreStepInput Input = MakeInput();
			Input.SpeedMs = Case.Speed;
			const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f, P);

			TestEqual(*FString::Printf(TEXT("score at %.1f m/s"), Case.Speed), State.TotalScore, Case.Expected, 1e-9);
			TestEqual(*FString::Printf(TEXT("energy at %.1f m/s"), Case.Speed), State.Energy, Case.Expected, 1e-9);
			TestEqual(*FString::Printf(TEXT("pool at %.1f m/s"), Case.Speed), State.Pool, 0.0, 1e-9);
			TestEqual(*FString::Printf(TEXT("mult at %.1f m/s"), Case.Speed), State.Mult, 1.f, 1e-6f);
			TestFalse(*FString::Printf(TEXT("combo closed at %.1f m/s"), Case.Speed), State.bComboActive);
			TestEqual(*FString::Printf(TEXT("no events at %.1f m/s"), Case.Speed), Frame.Events.Num(), 0);
		}
	});

	It("pays the flight table, burning", [this]()
	{
		struct FCase
		{
			float Speed;
			double ExpectedScore;
			double ExpectedEnergy;
		};
		const FCase Cases[] = {
			{ 4.9f, 0.0, 390.0 }, { 5.f, 5.0, 395.0 }, { 50.f, 15.0, 405.0 },
			{ 80.f, 40.0, 430.0 }, { 95.f, 60.0, 450.0 }
		};
		for (const FCase& Case : Cases)
		{
			FScoreComboState State;
			State.Energy = 500.0;
			FScoreStepInput Input = MakeInput();
			Input.SpeedMs = Case.Speed;
			Input.bBurning = true;
			ScoreCombo::Step(State, Input, 1.f, P);

			TestEqual(*FString::Printf(TEXT("score at %.1f m/s"), Case.Speed), State.TotalScore, Case.ExpectedScore, 1e-9);
			TestEqual(*FString::Printf(TEXT("energy at %.1f m/s"), Case.Speed), State.Energy, Case.ExpectedEnergy, 1e-9);
			TestEqual(*FString::Printf(TEXT("pool at %.1f m/s"), Case.Speed), State.Pool, 0.0, 1e-9);
			TestEqual(*FString::Printf(TEXT("mult at %.1f m/s"), Case.Speed), State.Mult, 1.f, 1e-6f);
			TestFalse(*FString::Printf(TEXT("combo closed at %.1f m/s"), Case.Speed), State.bComboActive);
		}
	});

	It("clamps energy", [this]()
	{
		FScoreComboState Empty;
		Empty.Energy = 20.0;
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 95.f;
		Input.bBurning = true;
		ScoreCombo::Step(Empty, Input, 1.f, P);
		TestEqual(TEXT("spending below zero clamps to zero"), Empty.Energy, 0.0, 1e-9);

		FScoreComboState Full;
		Full.Energy = 990.0;
		Input.bBurning = false;
		ScoreCombo::Step(Full, Input, 1.f, P);
		TestEqual(TEXT("earning above the cap clamps to the cap"), Full.Energy, 1000.0, 1e-9);
	});

	It("settles once after the window", [this]()
	{
		FScoreComboState State;
		const FScoreEvent Event = ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::NearMiss, false, P);

		TestEqual(TEXT("pool"), State.Pool, 200.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 1.25f, 1e-6f);
		TestEqual(TEXT("energy"), State.Energy, 200.0, 1e-9);
		TestTrue(TEXT("combo open"), State.bComboActive);
		TestEqual(TEXT("timer"), State.ComboTimer, 3.f, 1e-6f);
		TestEqualSensitive(TEXT("label"), Event.Label, FString(TEXT("ニアミス")));

		const FScoreFrame Frame = ScoreCombo::Step(State, MakeInput(), 3.f, P);
		if (TestEqual(TEXT("one settle"), Frame.Settles.Num(), 1))
		{
			ExpectSettleKind(TEXT("settle kind"), Frame.Settles[0].Kind, ESKKBSettleKind::Auto);
			TestEqual(TEXT("settle score"), Frame.Settles[0].Score, 250.0, 1e-9);
		}
		TestEqual(TEXT("total"), State.TotalScore, 250.0, 1e-9);
		TestEqual(TEXT("pool cleared"), State.Pool, 0.0, 1e-9);
		TestEqual(TEXT("mult reset"), State.Mult, 1.f, 1e-6f);
		TestFalse(TEXT("combo closed"), State.bComboActive);
		TestEqual(TEXT("energy unchanged by the settle"), State.Energy, 200.0, 1e-9);

		const FScoreFrame Again = ScoreCombo::Step(State, MakeInput(), 3.f, P);
		TestEqual(TEXT("no second settle"), Again.Settles.Num(), 0);
		TestEqual(TEXT("total unchanged"), State.TotalScore, 250.0, 1e-9);
	});

	It("caps the multiplier", [this]()
	{
		FScoreComboState State;
		for (int32 Index = 0; Index < 20; ++Index)
		{
			ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::NearMiss, false, P);
		}

		TestEqual(TEXT("mult"), State.Mult, 5.f, 1e-6f);
		TestEqual(TEXT("pool"), State.Pool, 4000.0, 1e-9);
		TestEqual(TEXT("energy capped"), State.Energy, 1000.0, 1e-9);

		const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, ESKKBSettleKind::Auto, P);
		TestTrue(TEXT("settled"), Settled.IsSet());
		if (Settled.IsSet())
		{
			TestEqual(TEXT("score"), Settled->Score, 20000.0, 1e-9);
		}
	});

	It("chains deliveries", [this]()
	{
		FScoreComboState State;
		const FScoreEvent First = ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::Delivery, false, P);
		const FScoreEvent Second = ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::Delivery, false, P);

		TestEqual(TEXT("first base"), First.Base, 400.f, 1e-6f);
		TestEqual(TEXT("first chain"), First.Chain, 1);
		TestEqual(TEXT("second base"), Second.Base, 800.f, 1e-6f);
		TestEqual(TEXT("second chain"), Second.Chain, 2);
		TestEqualSensitive(TEXT("delivery label"), First.Label, FString(TEXT("納品")));
		TestEqual(TEXT("pool"), State.Pool, 1200.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 2.f, 1e-6f);

		const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, ESKKBSettleKind::Auto, P);
		TestTrue(TEXT("settled"), Settled.IsSet());
		if (Settled.IsSet())
		{
			TestEqual(TEXT("score"), Settled->Score, 2400.0, 1e-9);
		}
		TestEqual(TEXT("chain cleared"), State.ChainCount, 0);
	});

	It("emits one drift at its end", [this]()
	{
		FScoreComboState State;
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 20.f;
		Input.bDrifting = true;
		ScoreCombo::Step(State, Input, 0.5f, P);
		ScoreCombo::Step(State, Input, 0.5f, P);
		TestEqual(TEXT("no pool while drifting"), State.Pool, 0.0, 1e-9);
		TestEqual(TEXT("drift time"), State.DriftSeconds, 1.f, 1e-5f);
		TestTrue(TEXT("drift active"), State.bDriftActive);

		Input.bDrifting = false;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		if (TestEqual(TEXT("one drift event"), Frame.Events.Num(), 1))
		{
			ExpectEventKind(TEXT("drift kind"), Frame.Events[0].Kind, ESKKBScoreEventKind::Drift);
			TestEqual(TEXT("drift base"), Frame.Events[0].Base, 50.f, 1e-6f);
			TestEqualSensitive(TEXT("drift label"), Frame.Events[0].Label, FString(TEXT("ドリフト")));
		}
		TestEqual(TEXT("pool"), State.Pool, 50.0, 1e-9);
		TestEqual(TEXT("drift time cleared"), State.DriftSeconds, 0.f, 1e-9f);
		TestEqual(TEXT("mult"), State.Mult, 1.25f, 1e-6f);
		TestFalse(TEXT("drift inactive"), State.bDriftActive);

		FScoreComboState Short;
		FScoreStepInput ShortInput = MakeInput();
		ShortInput.bDrifting = true;
		ScoreCombo::Step(Short, ShortInput, 0.009f, P);
		ShortInput.bDrifting = false;
		const FScoreFrame ShortFrame = ScoreCombo::Step(Short, ShortInput, 1.f / 60.f, P);
		TestEqual(TEXT("a drift under half a point emits nothing"), ShortFrame.Events.Num(), 0);
		TestEqual(TEXT("short drift time cleared"), Short.DriftSeconds, 0.f, 1e-9f);
		TestEqual(TEXT("short drift pool"), Short.Pool, 0.0, 1e-9);
	});

	It("rounds half up", [this]()
	{
		FScoreComboState State;
		FScoreStepInput Input = MakeInput();
		Input.bDrifting = true;
		ScoreCombo::Step(State, Input, 1.f, P);
		Input.bDrifting = false;
		ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		TestEqual(TEXT("pool"), State.Pool, 50.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 1.25f, 1e-6f);

		const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, ESKKBSettleKind::Auto, P);
		TestTrue(TEXT("settled"), Settled.IsSet());
		if (Settled.IsSet())
		{
			TestEqual(TEXT("62.5 rounds to 63"), Settled->Score, 63.0, 1e-9);
		}
	});

	It("carries the pool and mult a settle paid from", [this]()
	{
		FScoreComboState Auto;
		ScoreCombo::EmitForDebug(Auto, ESKKBScoreEventKind::NearMiss, false, P);
		const TOptional<FScoreSettle> AutoSettled = ScoreCombo::Settle(Auto, ESKKBSettleKind::Auto, P);
		if (TestTrue(TEXT("the auto settle is set"), AutoSettled.IsSet()))
		{
			TestEqual(TEXT("the auto settle's pool before"), AutoSettled->PoolBefore, 200.0, 1e-9);
			TestEqual(TEXT("the auto settle's mult before"), AutoSettled->MultBefore, 1.25f, 1e-6f);
			TestEqual(TEXT("the auto settle's score"), AutoSettled->Score, 250.0, 1e-9);
		}
		TestEqual(TEXT("the auto settle clears the pool"), Auto.Pool, 0.0, 1e-9);
		TestEqual(TEXT("the auto settle resets the mult"), Auto.Mult, 1.f, 1e-6f);

		FScoreComboState Interrupt;
		ScoreCombo::EmitForDebug(Interrupt, ESKKBScoreEventKind::NearMiss, false, P);
		const TOptional<FScoreSettle> InterruptSettled =
			ScoreCombo::Settle(Interrupt, ESKKBSettleKind::Interrupt, P);
		if (TestTrue(TEXT("the interrupt settle is set"), InterruptSettled.IsSet()))
		{
			TestEqual(TEXT("the interrupt settle's pool before"), InterruptSettled->PoolBefore, 200.0, 1e-9);
			TestEqual(TEXT("the interrupt settle's mult before"), InterruptSettled->MultBefore, 1.25f, 1e-6f);
			TestEqual(TEXT("the interrupt settle's score"), InterruptSettled->Score, 250.0, 1e-9);
		}

		FSKKBScoreParams HalfPayout = MakeScoreTestParams();
		HalfPayout.InterruptPayoutRatio = 0.5f;
		FScoreComboState Half;
		ScoreCombo::EmitForDebug(Half, ESKKBScoreEventKind::NearMiss, false, HalfPayout);
		const TOptional<FScoreSettle> HalfSettled =
			ScoreCombo::Settle(Half, ESKKBSettleKind::Interrupt, HalfPayout);
		if (TestTrue(TEXT("the half-payout settle is set"), HalfSettled.IsSet()))
		{
			TestEqual(TEXT("the half payout still reports the pool before"), HalfSettled->PoolBefore, 200.0, 1e-9);
			TestEqual(TEXT("the half payout still reports the mult before"), HalfSettled->MultBefore, 1.25f, 1e-6f);
			TestEqual(TEXT("the half payout's score"), HalfSettled->Score, 125.0, 1e-9);
		}
	});

	Describe("BestSettleScore", [this]()
	{
		It("records the score of an auto settle", [this]()
		{
			FScoreComboState RecordAutoState;
			ScoreCombo::EmitForDebug(RecordAutoState, ESKKBScoreEventKind::NearMiss, false, P);
			const TOptional<FScoreSettle> RecordSettled =
				ScoreCombo::Settle(RecordAutoState, ESKKBSettleKind::Auto, P);

			if (TestTrue(TEXT("the settle is set"), RecordSettled.IsSet()))
			{
				TestEqual(TEXT("the best is the settle's score"), RecordAutoState.BestSettleScore, RecordSettled->Score,
					1e-9);
			}
			TestEqual(TEXT("200 x 1.25"), RecordAutoState.BestSettleScore, 250.0, 1e-9);
		});

		It("keeps the best over a smaller settle", [this]()
		{
			FScoreComboState RecordBestState;
			ScoreCombo::EmitForDebug(RecordBestState, ESKKBScoreEventKind::NearMiss, false, P);
			ScoreCombo::Settle(RecordBestState, ESKKBSettleKind::Auto, P);
			TestEqual(TEXT("the first settle"), RecordBestState.BestSettleScore, 250.0, 1e-9);

			ScoreCombo::EmitForDebug(RecordBestState, ESKKBScoreEventKind::SharpTurn, false, P);
			const TOptional<FScoreSettle> RecordSmaller =
				ScoreCombo::Settle(RecordBestState, ESKKBSettleKind::Auto, P);
			if (TestTrue(TEXT("the smaller settle is set"), RecordSmaller.IsSet()))
			{
				TestEqual(TEXT("it pays 125"), RecordSmaller->Score, 125.0, 1e-9);
			}
			TestEqual(TEXT("the best stays the larger"), RecordBestState.BestSettleScore, 250.0, 1e-9);
		});

		It("counts an interrupt at its discounted score", [this]()
		{
			FSKKBScoreParams RecordHalfPayout = MakeScoreTestParams();
			RecordHalfPayout.InterruptPayoutRatio = 0.5f;

			FScoreComboState RecordInterruptState;
			ScoreCombo::EmitForDebug(RecordInterruptState, ESKKBScoreEventKind::NearMiss, false, RecordHalfPayout);
			const TOptional<FScoreSettle> RecordSettled =
				ScoreCombo::Settle(RecordInterruptState, ESKKBSettleKind::Interrupt, RecordHalfPayout);
			if (TestTrue(TEXT("the interrupt settle is set"), RecordSettled.IsSet()))
			{
				TestEqual(TEXT("half of 250"), RecordSettled->Score, 125.0, 1e-9);
				TestEqual(TEXT("the best is the discounted score"), RecordInterruptState.BestSettleScore, 125.0,
					1e-9);
			}
		});

		It("lets a match end raise the best", [this]()
		{
			FScoreComboState RecordMatchState;
			ScoreCombo::EmitForDebug(RecordMatchState, ESKKBScoreEventKind::NearMiss, false, P);
			ScoreCombo::Settle(RecordMatchState, ESKKBSettleKind::Auto, P);

			ScoreCombo::EmitForDebug(RecordMatchState, ESKKBScoreEventKind::Delivery, false, P);
			ScoreCombo::EmitForDebug(RecordMatchState, ESKKBScoreEventKind::Delivery, false, P);
			const TOptional<FScoreSettle> RecordSettled =
				ScoreCombo::Settle(RecordMatchState, ESKKBSettleKind::MatchEnd, P);
			if (TestTrue(TEXT("the match end settle is set"), RecordSettled.IsSet()))
			{
				TestEqual(TEXT("1200 x 2"), RecordSettled->Score, 2400.0, 1e-9);
			}
			TestEqual(TEXT("the match end raises the best"), RecordMatchState.BestSettleScore, 2400.0, 1e-9);
		});

		It("clears on reset", [this]()
		{
			FScoreComboState RecordResetState;
			ScoreCombo::EmitForDebug(RecordResetState, ESKKBScoreEventKind::NearMiss, false, P);
			ScoreCombo::Settle(RecordResetState, ESKKBSettleKind::Auto, P);
			TestEqual(TEXT("a settle recorded a best"), RecordResetState.BestSettleScore, 250.0, 1e-9);

			ScoreCombo::Reset(RecordResetState);
			TestEqual(TEXT("reset clears the best"), RecordResetState.BestSettleScore, 0.0, 1e-9);
		});
	});

	It("fires a sharp turn and cools down", [this]()
	{
		FScoreComboState State;
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 20.f;
		Input.TurnAmountDeg = 10.f;
		Input.TurnRateRatio = 1.f;

		int32 Events = 0;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Events += ScoreCombo::Step(State, Input, 1.f / 60.f, P).Events.Num();
		}
		TestEqual(TEXT("one event after 30 deg"), Events, 1);
		TestEqual(TEXT("pool"), State.Pool, 100.0, 1e-9);
		TestEqual(TEXT("cooldown"), State.SharpTurnCooldown, 0.6f, 1e-5f);

		for (int32 Index = 0; Index < 3; ++Index)
		{
			ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		}
		TestEqual(TEXT("still cooling down"), State.Pool, 100.0, 1e-9);
	});

	It("needs speed and rate for a sharp turn", [this]()
	{
		FScoreComboState Parked;
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 0.f;
		Input.TurnAmountDeg = 10.f;
		Input.TurnRateRatio = 1.f;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			ScoreCombo::Step(Parked, Input, 1.f / 60.f, P);
		}
		TestEqual(TEXT("no event without speed"), Parked.Pool, 0.0, 1e-9);
		TestEqual(TEXT("no accumulation without speed"), Parked.SharpTurnAccumDeg, 0.f, 1e-6f);

		FScoreComboState Slow;
		Input.SpeedMs = 20.f;
		Input.TurnRateRatio = 0.74f;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			ScoreCombo::Step(Slow, Input, 1.f / 60.f, P);
		}
		TestEqual(TEXT("no event at a low turn rate"), Slow.Pool, 0.0, 1e-9);

		FScoreComboState State;
		FScoreStepInput Turn = MakeInput();
		Turn.SpeedMs = 20.f;
		Turn.TurnRateRatio = 1.f;
		Turn.TurnAmountDeg = 20.f;
		TestEqual(TEXT("20 deg is not enough"), ScoreCombo::Step(State, Turn, 1.f / 60.f, P).Events.Num(), 0);
		Turn.TurnAmountDeg = 10.f;
		Turn.TurnRateRatio = 0.74f;
		TestEqual(TEXT("slowing below the ratio resets the accumulation"),
			ScoreCombo::Step(State, Turn, 1.f / 60.f, P).Events.Num(), 0);
		Turn.TurnRateRatio = 1.f;
		TestEqual(TEXT("10 more deg is not enough"), ScoreCombo::Step(State, Turn, 1.f / 60.f, P).Events.Num(), 0);
		TestEqual(TEXT("accumulation"), State.SharpTurnAccumDeg, 10.f, 1e-5f);
		TestEqual(TEXT("pool"), State.Pool, 0.0, 1e-9);
	});

	It("keeps the turn remainder and its cap", [this]()
	{
		FScoreComboState First;
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 20.f;
		Input.TurnRateRatio = 1.f;
		Input.TurnAmountDeg = 40.f;
		const FScoreFrame FirstFrame = ScoreCombo::Step(First, Input, 1.f / 60.f, P);
		TestEqual(TEXT("one event"), FirstFrame.Events.Num(), 1);
		TestEqual(TEXT("remainder"), First.SharpTurnAccumDeg, 10.f, 1e-5f);

		FScoreComboState Second;
		Input.TurnAmountDeg = 100.f;
		const FScoreFrame SecondFrame = ScoreCombo::Step(Second, Input, 1.f / 60.f, P);
		TestEqual(TEXT("one event"), SecondFrame.Events.Num(), 1);
		TestEqual(TEXT("capped accumulation"), Second.SharpTurnAccumDeg, 30.f, 1e-5f);
	});

	It("interrupts on a hit and keeps the score", [this]()
	{
		FScoreComboState State;
		ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::NearMiss, false, P);

		FScoreStepInput Input = MakeInput();
		Input.bPlanetHit = true;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		if (TestEqual(TEXT("one settle"), Frame.Settles.Num(), 1))
		{
			ExpectSettleKind(TEXT("interrupt settle"), Frame.Settles[0].Kind, ESKKBSettleKind::Interrupt);
			TestEqual(TEXT("interrupt score"), Frame.Settles[0].Score, 250.0, 1e-9);
		}
		TestEqual(TEXT("total"), State.TotalScore, 250.0, 1e-9);
		TestFalse(TEXT("combo closed"), State.bComboActive);

		const FScoreFrame Again = ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		TestEqual(TEXT("a closed combo does not settle"), Again.Settles.Num(), 0);
	});

	It("scales a delivery's base by its cargo scale and rule penalty, chain and multiplier as usual", [this]()
	{
		FScoreComboState State;
		FScoreStepInput First = MakeInput();
		First.Deliveries = OneDelivery;
		ScoreCombo::Step(State, First, 1.f / 60.f, P);

		const TArray<FScoreDelivery> FailedFrozen = { FScoreDelivery{ 1.5f, 0.5f, TEXT("冷凍便") } };
		FScoreStepInput Second = MakeInput();
		Second.Deliveries = FailedFrozen;
		const FScoreFrame Frame = ScoreCombo::Step(State, Second, 1.f / 60.f, P);

		if (TestEqual(TEXT("one event"), Frame.Events.Num(), 1))
		{
			TestEqual(TEXT("base 400 x chain 2 x 1.5 x 0.5"), Frame.Events[0].Base, 600.f, 1e-3f);
			TestEqual(TEXT("chain still grows"), Frame.Events[0].Chain, 2);
			TestEqual(TEXT("penalty recorded"), Frame.Events[0].PenaltyScale, 0.5f, 1e-6f);
			TestEqual(TEXT("scale 2 x 1.5 x 0.5"), Frame.Events[0].Scale, 1.5f, 1e-6f);
			TestEqual(TEXT("multiplier steps as usual"), Frame.Events[0].MultAfter, 2.f, 1e-6f);
			TestEqualSensitive(TEXT("label names the cargo"), Frame.Events[0].Label, FString(TEXT("納品：冷凍便")));
		}
	});

	It("records a delivery's combined scale: base points times scale is its base", [this]()
	{
		FScoreComboState State;
		FScoreStepInput First = MakeInput();
		First.Deliveries = OneDelivery;
		ScoreCombo::Step(State, First, 1.f / 60.f, P);
		ScoreCombo::Step(State, First, 1.f / 60.f, P);

		const TArray<FScoreDelivery> FailedGate = { FScoreDelivery{ 1.f, 0.5f, FString(), 2.f } };
		FScoreStepInput Third = MakeInput();
		Third.Deliveries = FailedGate;
		const FScoreFrame Frame = ScoreCombo::Step(State, Third, 1.f / 60.f, P);

		if (TestEqual(TEXT("one event"), Frame.Events.Num(), 1))
		{
			TestEqual(TEXT("scale chain 3 x gate 2 x penalty 0.5"), Frame.Events[0].Scale, 3.f, 1e-6f);
			TestEqual(TEXT("base unchanged: 400 x 3"), Frame.Events[0].Base, 1200.f, 1e-3f);
			TestEqual(TEXT("base points"), Frame.Events[0].Base / Frame.Events[0].Scale, 400.f, 1e-3f);
		}
	});

	It("passes a delivery's outcome on to its event", [this]()
	{
		FScoreComboState State;
		FScoreDelivery Failed;
		Failed.Outcome = EDeliveryOutcome::Failed;
		FScoreDelivery Perfect;
		Perfect.Outcome = EDeliveryOutcome::Perfect;
		const TArray<FScoreDelivery> Deliveries = { Failed, Perfect, FScoreDelivery() };
		FScoreStepInput Input = MakeInput();
		Input.Deliveries = Deliveries;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f / 60.f, P);

		if (TestEqual(TEXT("three events"), Frame.Events.Num(), 3))
		{
			TestTrue(TEXT("failed"), Frame.Events[0].Outcome == EDeliveryOutcome::Failed);
			TestTrue(TEXT("perfect"), Frame.Events[1].Outcome == EDeliveryOutcome::Perfect);
			TestTrue(TEXT("normal"), Frame.Events[2].Outcome == EDeliveryOutcome::Normal);
		}
	});

	It("labels a delivery with its own word in place of the default one", [this]()
	{
		FScoreComboState State;
		FScoreDelivery Rush{ 1.f, 1.f, TEXT("Express") };
		Rush.KindLabel = TEXT("Rushed");
		const TArray<FScoreDelivery> Deliveries = { Rush, FScoreDelivery{ 1.f, 1.f, TEXT("Express") } };
		FScoreStepInput Input = MakeInput();
		Input.Deliveries = Deliveries;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f / 60.f, P);

		if (TestEqual(TEXT("two events"), Frame.Events.Num(), 2))
		{
			TestEqualSensitive(TEXT("its own word"), Frame.Events[0].Label, FString(TEXT("Rushed：Express")));
			TestEqualSensitive(TEXT("the default word without one"), Frame.Events[1].Label,
				ScoreCombo::LabelFor(ESKKBScoreEventKind::Delivery, false) + TEXT("：Express"));
		}
	});

	It("puts a same-step delivery in before the hit", [this]()
	{
		FScoreComboState State;
		FScoreStepInput Input = MakeInput();
		Input.Deliveries = OneDelivery;
		Input.bPlanetHit = true;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 1.f / 60.f, P);

		TestEqual(TEXT("one event"), Frame.Events.Num(), 1);
		if (TestEqual(TEXT("one settle"), Frame.Settles.Num(), 1))
		{
			ExpectSettleKind(TEXT("interrupt settle"), Frame.Settles[0].Kind, ESKKBSettleKind::Interrupt);
			TestEqual(TEXT("delivery then interrupt"), Frame.Settles[0].Score, 600.0, 1e-9);
		}
	});

	It("survives a long frame", [this]()
	{
		FScoreComboState State;
		ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::NearMiss, false, P);

		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 95.f;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 100.f, P);
		if (TestEqual(TEXT("one settle"), Frame.Settles.Num(), 1))
		{
			ExpectSettleKind(TEXT("settle kind"), Frame.Settles[0].Kind, ESKKBSettleKind::Auto);
			TestEqual(TEXT("settle score"), Frame.Settles[0].Score, 250.0, 1e-9);
		}
		TestEqual(TEXT("total"), State.TotalScore, 6250.0, 1e-9);
		TestEqual(TEXT("energy capped"), State.Energy, 1000.0, 1e-9);
		TestFalse(TEXT("combo closed"), State.bComboActive);

		Input.SpeedMs = 0.f;
		const FScoreFrame Again = ScoreCombo::Step(State, Input, 1.f / 60.f, P);
		TestEqual(TEXT("no second settle"), Again.Settles.Num(), 0);
		TestEqual(TEXT("total unchanged"), State.TotalScore, 6250.0, 1e-9);
	});

	It("lets an expiry-step delivery extend the chain", [this]()
	{
		FScoreComboState State;
		ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::Delivery, false, P);

		const FScoreFrame Waiting = ScoreCombo::Step(State, MakeInput(), 2.99f, P);
		TestEqual(TEXT("no settle before the expiry step"), Waiting.Settles.Num(), 0);
		TestTrue(TEXT("still open"), State.bComboActive);

		FScoreStepInput Input = MakeInput();
		Input.Deliveries = OneDelivery;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 0.02f, P);
		TestEqual(TEXT("the delivery keeps the combo open"), Frame.Settles.Num(), 0);
		TestEqual(TEXT("chain"), State.ChainCount, 2);
		TestEqual(TEXT("pool"), State.Pool, 1200.0, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, 2.f, 1e-6f);

		const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, ESKKBSettleKind::Auto, P);
		TestTrue(TEXT("settled"), Settled.IsSet());
		if (Settled.IsSet())
		{
			TestEqual(TEXT("score"), Settled->Score, 2400.0, 1e-9);
		}
	});

	It("does not spend the window on an event step", [this]()
	{
		FScoreComboState State;
		ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::NearMiss, false, P);

		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 20.f;
		Input.TurnAmountDeg = 30.f;
		Input.TurnRateRatio = 1.f;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 0.1f, P);
		TestEqual(TEXT("one sharp turn"), Frame.Events.Num(), 1);
		TestEqual(TEXT("timer untouched"), State.ComboTimer, 3.f, 1e-6f);
	});

	It("ignores Dt <= 0", [this]()
	{
		FScoreComboState State;
		FScoreStepInput Input = MakeInput();
		Input.Deliveries = OneDelivery;
		const FScoreFrame Frame = ScoreCombo::Step(State, Input, 0.f, P);

		TestEqual(TEXT("no events"), Frame.Events.Num(), 0);
		TestEqual(TEXT("no settles"), Frame.Settles.Num(), 0);
		TestEqual(TEXT("pool"), State.Pool, 0.0, 1e-9);
		TestEqual(TEXT("chain"), State.ChainCount, 0);
		TestFalse(TEXT("combo closed"), State.bComboActive);
		TestEqual(TEXT("total"), State.TotalScore, 0.0, 1e-9);
	});

	It("clears everything on reset", [this]()
	{
		FScoreComboState State;
		ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::Delivery, false, P);
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 60.f;
		Input.bDrifting = true;
		ScoreCombo::Step(State, Input, 0.2f, P);
		State.LatchedBodyIds.Add(7);

		ScoreCombo::Reset(State);

		const FScoreComboState FreshState;
		TestEqual(TEXT("total"), State.TotalScore, FreshState.TotalScore, 1e-9);
		TestEqual(TEXT("energy"), State.Energy, FreshState.Energy, 1e-9);
		TestEqual(TEXT("pool"), State.Pool, FreshState.Pool, 1e-9);
		TestEqual(TEXT("mult"), State.Mult, FreshState.Mult, 1e-6f);
		TestEqual(TEXT("timer"), State.ComboTimer, FreshState.ComboTimer, 1e-6f);
		TestEqual(TEXT("combo active"), State.bComboActive, FreshState.bComboActive);
		TestEqual(TEXT("chain"), State.ChainCount, FreshState.ChainCount);
		TestEqual(TEXT("drift seconds"), State.DriftSeconds, FreshState.DriftSeconds, 1e-6f);
		TestEqual(TEXT("drift active"), State.bDriftActive, FreshState.bDriftActive);
		TestEqual(TEXT("turn accumulation"), State.SharpTurnAccumDeg, FreshState.SharpTurnAccumDeg, 1e-6f);
		TestEqual(TEXT("turn cooldown"), State.SharpTurnCooldown, FreshState.SharpTurnCooldown, 1e-6f);
		TestEqual(TEXT("latch set"), State.LatchedBodyIds.Num(), 0);
	});

	It("knob: a sharp turn that does not refresh", [this]()
	{
		FSKKBScoreParams Knob = MakeScoreTestParams();
		Knob.SharpTurn.bRefreshesWindow = false;

		FScoreComboState State;
		ScoreCombo::EmitForDebug(State, ESKKBScoreEventKind::NearMiss, false, Knob);
		FScoreStepInput Input = MakeInput();
		Input.SpeedMs = 20.f;
		Input.TurnAmountDeg = 30.f;
		Input.TurnRateRatio = 1.f;

		const FScoreFrame TurnFrame = ScoreCombo::Step(State, Input, 0.5f, Knob);
		TestEqual(TEXT("one sharp turn"), TurnFrame.Events.Num(), 1);
		TestEqual(TEXT("the window keeps counting"), State.ComboTimer, 2.5f, 1e-5f);

		const FScoreFrame WindowFrame = ScoreCombo::Step(State, MakeInput(), 2.5f, Knob);
		TestEqual(TEXT("the old window expires"), WindowFrame.Settles.Num(), 1);
		if (WindowFrame.Settles.Num() == 1)
		{
			ExpectSettleKind(TEXT("settle kind"), WindowFrame.Settles[0].Kind, ESKKBSettleKind::Auto);
		}

		FScoreComboState Closed;
		const FScoreFrame OpenFrame = ScoreCombo::Step(Closed, Input, 0.5f, Knob);
		TestEqual(TEXT("one sharp turn opens the combo"), OpenFrame.Events.Num(), 1);
		TestEqual(TEXT("a closed combo still gets the full window"), Closed.ComboTimer, 3.f, 1e-5f);
	});

	It("knob: interrupt payout", [this]()
	{
		FSKKBScoreParams Knob = MakeScoreTestParams();
		Knob.InterruptPayoutRatio = 0.5f;

		FScoreComboState Hit;
		ScoreCombo::EmitForDebug(Hit, ESKKBScoreEventKind::NearMiss, false, Knob);
		FScoreStepInput Input = MakeInput();
		Input.bPlanetHit = true;
		const FScoreFrame HitFrame = ScoreCombo::Step(Hit, Input, 1.f / 60.f, Knob);
		if (TestEqual(TEXT("one hit settle"), HitFrame.Settles.Num(), 1))
		{
			TestEqual(TEXT("half the pool"), HitFrame.Settles[0].Score, 125.0, 1e-9);
		}

		FScoreComboState Expired;
		ScoreCombo::EmitForDebug(Expired, ESKKBScoreEventKind::NearMiss, false, Knob);
		const FScoreFrame WindowFrame = ScoreCombo::Step(Expired, MakeInput(), 3.f, Knob);
		if (TestEqual(TEXT("one auto settle"), WindowFrame.Settles.Num(), 1))
		{
			TestEqual(TEXT("the auto settle pays in full"), WindowFrame.Settles[0].Score, 250.0, 1e-9);
		}
	});

	It("keeps each event in rules order before a hit", [this]()
	{
		FScoreComboState State;
		FScoreStepInput Drift = MakeInput();
		Drift.SpeedMs = 20.f;
		Drift.bDrifting = true;
		ScoreCombo::Step(State, Drift, 0.5f, P);
		TestTrue(TEXT("drifting"), State.bDriftActive);

		FScoreStepInput Hit = MakeInput();
		Hit.SpeedMs = 20.f;
		Hit.TurnAmountDeg = 30.f;
		Hit.TurnRateRatio = 1.f;
		Hit.Deliveries = OneDelivery;
		Hit.bPlanetHit = true;
		const FScoreFrame Frame = ScoreCombo::Step(State, Hit, 1.f / 60.f, P);

		if (TestEqual(TEXT("three events"), Frame.Events.Num(), 3))
		{
			ExpectEventKind(TEXT("drift first"), Frame.Events[0].Kind, ESKKBScoreEventKind::Drift);
			ExpectEventKind(TEXT("sharp turn second"), Frame.Events[1].Kind, ESKKBScoreEventKind::SharpTurn);
			ExpectEventKind(TEXT("delivery third"), Frame.Events[2].Kind, ESKKBScoreEventKind::Delivery);
		}
		if (TestEqual(TEXT("one settle"), Frame.Settles.Num(), 1))
		{
			ExpectSettleKind(TEXT("interrupt settle"), Frame.Settles[0].Kind, ESKKBSettleKind::Interrupt);
			TestEqual(TEXT("the settle pays all three events"), Frame.Settles[0].Score, 1050.0, 1e-9);
		}
	});
}

#endif
