#include "Score/ScoreComboRules.h"

namespace
{
	/** Runs the sharp-turn cooldown down and adds this step's turn to the accumulator, or clears it. */
	void AccumulateSharpTurn(FScoreComboState& State, const FScoreStepInput& Input, float Dt,
		const FSeikanScoreParams& Params)
	{
		State.SharpTurnCooldown = FMath::Max(0.f, State.SharpTurnCooldown - Dt);
		if (Input.SpeedMs >= Params.SharpTurnMinSpeed && Input.TurnRateRatio >= Params.SharpTurnRateRatio)
		{
			State.SharpTurnAccumDeg = FMath::Min(2.f * Params.SharpTurnAngleDeg,
				State.SharpTurnAccumDeg + Input.TurnAmountDeg);
		}
		else
		{
			State.SharpTurnAccumDeg = 0.f;
		}
	}

	/** Decides whether the accumulator holds a full sharp turn, and spends it when it does. */
	bool DetectSharpTurn(FScoreComboState& State, const FSeikanScoreParams& Params)
	{
		if (State.SharpTurnCooldown > 0.f || State.SharpTurnAccumDeg < Params.SharpTurnAngleDeg)
		{
			return false;
		}
		State.SharpTurnAccumDeg -= Params.SharpTurnAngleDeg;
		State.SharpTurnCooldown = Params.SharpTurnCooldownSeconds;
		return true;
	}

	/** Tracks the drift, and returns its payout when the drift ends this step. */
	TOptional<float> DetectDriftEnd(FScoreComboState& State, const FScoreStepInput& Input, float Dt,
		const FSeikanScoreParams& Params)
	{
		if (Input.bDrifting)
		{
			State.DriftSeconds += Dt;
			State.bDriftActive = true;
			return TOptional<float>();
		}
		if (!State.bDriftActive)
		{
			return TOptional<float>();
		}

		State.bDriftActive = false;
		const float Base = static_cast<float>(FMath::RoundToDouble(Params.Drift.BasePoints * State.DriftSeconds));
		State.DriftSeconds = 0.f;
		return Base > 0.f ? TOptional<float>(Base) : TOptional<float>();
	}

	/** Applies one delivery at the next chain count and returns the event it added. */
	FScoreEvent ApplyDelivery(FScoreComboState& State, FScoreFrame& Frame, const FSeikanScoreParams& Params)
	{
		State.ChainCount += 1;
		ScoreCombo::ApplyEvent(State, Frame, ESeikanScoreEventKind::Delivery,
			ScoreCombo::LabelFor(ESeikanScoreEventKind::Delivery, false),
			Params.Delivery.BasePoints * State.ChainCount, Params.Delivery, State.ChainCount, Params);
		return Frame.Events.Last();
	}
}

FScoreFrame ScoreCombo::Step(FScoreComboState& State, const FScoreStepInput& Input, float Dt,
	const FSeikanScoreParams& Params)
{
	FScoreFrame Frame;
	if (Dt <= 0.f)
	{
		return Frame;
	}

	// 1. Flight reward and energy: the rate follows the speed tier, and burning spends more than it earns.
	const float Rate = FlightRate(Input.SpeedMs, Params);
	State.TotalScore += Rate * Dt;
	if (Input.bBurning)
	{
		State.Energy += (static_cast<double>(Rate) - Params.AfterburnerEnergyCost) * Dt;
	}
	else
	{
		State.Energy += static_cast<double>(Rate) * Dt;
	}
	State.Energy = FMath::Clamp(State.Energy, 0.0, static_cast<double>(Params.EnergyMax));

	// 2. Sharp-turn cooldown and accumulation.
	AccumulateSharpTurn(State, Input, Dt, Params);

	// 3. Drift continues, or ends and pays once.
	if (const TOptional<float> DriftBase = DetectDriftEnd(State, Input, Dt, Params))
	{
		ApplyEvent(State, Frame, ESeikanScoreEventKind::Drift, LabelFor(ESeikanScoreEventKind::Drift, false),
			*DriftBase, Params.Drift, 0, Params);
	}

	// 4. Near miss.
	DetectNearMiss(State, Input, Params, Frame);

	// 5. Sharp turn: at most one per step.
	if (DetectSharpTurn(State, Params))
	{
		ApplyEvent(State, Frame, ESeikanScoreEventKind::SharpTurn,
			LabelFor(ESeikanScoreEventKind::SharpTurn, false), Params.SharpTurn.BasePoints, Params.SharpTurn, 0,
			Params);
	}

	// 6. Deliveries, each one worth more than the last while the chain lasts.
	for (int32 Index = 0; Index < Input.Deliveries; ++Index)
	{
		ApplyDelivery(State, Frame, Params);
	}

	// 7. A planet hit settles the combo immediately and ends the step.
	if (Input.bPlanetHit)
	{
		if (const TOptional<FScoreSettle> Settled = Settle(State, ESeikanSettleKind::Interrupt, Params))
		{
			Frame.Settles.Add(*Settled);
		}
		return Frame;
	}

	// 8. An event this step refreshed the window, so do not also spend this step's Dt.
	if (!Frame.bWindowRefreshed)
	{
		State.ComboTimer = FMath::Max(0.f, State.ComboTimer - Dt);
		if (State.bComboActive && State.ComboTimer <= 0.f)
		{
			if (const TOptional<FScoreSettle> Settled = Settle(State, ESeikanSettleKind::Auto, Params))
			{
				Frame.Settles.Add(*Settled);
			}
		}
	}

	return Frame;
}

TOptional<FScoreSettle> ScoreCombo::Settle(FScoreComboState& State, ESeikanSettleKind Kind,
	const FSeikanScoreParams& Params)
{
	if (!State.bComboActive)
	{
		return TOptional<FScoreSettle>();
	}

	const double PayoutRatio = Kind == ESeikanSettleKind::Interrupt ? Params.InterruptPayoutRatio : 1.0;
	const double Score = FMath::RoundToDouble(State.Pool * State.Mult * PayoutRatio);
	// The settle carries the numbers its payout used, so take them before the state is cleared.
	const FScoreSettle Settled{ Kind, Score, State.Pool, State.Mult };
	State.TotalScore += Score;
	State.Pool = 0.0;
	State.Mult = 1.f;
	State.ChainCount = 0;
	State.bComboActive = false;
	State.ComboTimer = 0.f;
	return TOptional<FScoreSettle>(Settled);
}

FScoreEvent ScoreCombo::EmitForDebug(FScoreComboState& State, ESeikanScoreEventKind Kind, bool bBurning,
	const FSeikanScoreParams& Params)
{
	FScoreFrame Frame;
	switch (Kind)
	{
	case ESeikanScoreEventKind::NearMiss:
		ApplyEvent(State, Frame, Kind, LabelFor(Kind, bBurning),
			bBurning ? Params.NearMissBurnBase : Params.NearMiss.BasePoints, Params.NearMiss, 0, Params);
		break;
	case ESeikanScoreEventKind::SharpTurn:
		ApplyEvent(State, Frame, Kind, LabelFor(Kind, bBurning), Params.SharpTurn.BasePoints, Params.SharpTurn,
			0, Params);
		break;
	case ESeikanScoreEventKind::Drift:
		ApplyEvent(State, Frame, Kind, LabelFor(Kind, bBurning), Params.Drift.BasePoints, Params.Drift, 0,
			Params);
		break;
	case ESeikanScoreEventKind::Delivery:
		return ApplyDelivery(State, Frame, Params);
	}
	return Frame.Events.Last();
}

void ScoreCombo::Reset(FScoreComboState& State)
{
	State = FScoreComboState();
}

float ScoreCombo::FlightRate(float SpeedMs, const FSeikanScoreParams& Params)
{
	if (SpeedMs >= Params.SpeedBurnTier)
	{
		return Params.RateBurn;
	}
	if (SpeedMs >= Params.SpeedHigh)
	{
		return Params.RateHigh;
	}
	if (SpeedMs >= Params.SpeedMid)
	{
		return Params.RateMid;
	}
	if (SpeedMs >= Params.SpeedMoveMin)
	{
		return Params.RateMove;
	}
	return 0.f;
}

FString ScoreCombo::LabelFor(ESeikanScoreEventKind Kind, bool bBurning)
{
	switch (Kind)
	{
	case ESeikanScoreEventKind::NearMiss:
		return bBurning ? TEXT("ブーストニアミス") : TEXT("ニアミス");
	case ESeikanScoreEventKind::SharpTurn:
		return TEXT("急旋回");
	case ESeikanScoreEventKind::Drift:
		return TEXT("ドリフト");
	case ESeikanScoreEventKind::Delivery:
		return TEXT("納品");
	}
	return FString();
}

void ScoreCombo::ApplyEvent(FScoreComboState& State, FScoreFrame& Frame, ESeikanScoreEventKind Kind,
	const FString& Label, float Base, const FSeikanScoreEventParams& EventParams, int32 Chain,
	const FSeikanScoreParams& Params)
{
	const bool bWasClosed = !State.bComboActive;
	State.Energy = FMath::Min(static_cast<double>(Params.EnergyMax), State.Energy + Base);
	State.Pool += Base;
	State.Mult = FMath::Min(Params.MultMax, State.Mult + EventParams.MultStep);
	State.bComboActive = true;
	if (EventParams.bRefreshesWindow || bWasClosed)
	{
		State.ComboTimer = Params.ComboWindowSeconds;
		Frame.bWindowRefreshed = true;
	}

	FScoreEvent& Event = Frame.Events.AddDefaulted_GetRef();
	Event.Kind = Kind;
	Event.Label = Label;
	Event.Base = Base;
	Event.MultStep = EventParams.MultStep;
	Event.Chain = Chain;
	Event.PoolAfter = State.Pool;
	Event.MultAfter = State.Mult;
}
