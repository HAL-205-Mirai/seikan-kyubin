#include "Score/ScoreComboRules.h"

namespace
{
	/** Runs the sharp-turn cooldown down and adds this step's turn to the accumulator, or clears it. */
	void AccumulateSharpTurn(FScoreComboState& State, const FScoreStepInput& Input, float Dt,
		const FSKKBScoreParams& Params)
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
	bool DetectSharpTurn(FScoreComboState& State, const FSKKBScoreParams& Params)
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
		const FSKKBScoreParams& Params)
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
	FScoreEvent ApplyDelivery(FScoreComboState& State, FScoreFrame& Frame, const FSKKBScoreParams& Params,
		const FScoreDelivery& Delivery)
	{
		State.ChainCount += 1;
		const float Scale = State.ChainCount * Delivery.CargoScale * Delivery.PenaltyScale * Delivery.MethodScale;
		const float Base = Params.Delivery.BasePoints * Scale;
		const FString KindLabel = Delivery.KindLabel.IsEmpty()
			? ScoreCombo::LabelFor(ESKKBScoreEventKind::Delivery, false) : Delivery.KindLabel;
		const FString Label = Delivery.CargoName.IsEmpty() ? KindLabel : KindLabel + TEXT("：") + Delivery.CargoName;
		ScoreCombo::ApplyEvent(State, Frame, ESKKBScoreEventKind::Delivery, Label, Base, Params.Delivery,
			State.ChainCount, Params);
		Frame.Events.Last().PenaltyScale = Delivery.PenaltyScale;
		Frame.Events.Last().Scale = Scale;
		Frame.Events.Last().Outcome = Delivery.Outcome;
		return Frame.Events.Last();
	}
}

FScoreFrame ScoreCombo::Step(FScoreComboState& State, const FScoreStepInput& Input, float Dt,
	const FSKKBScoreParams& Params)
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
		ApplyEvent(State, Frame, ESKKBScoreEventKind::Drift, LabelFor(ESKKBScoreEventKind::Drift, false),
			*DriftBase, Params.Drift, 0, Params);
	}

	// 4. Near miss.
	DetectNearMiss(State, Input, Params, Frame);

	// 5. Sharp turn: at most one per step.
	if (DetectSharpTurn(State, Params))
	{
		ApplyEvent(State, Frame, ESKKBScoreEventKind::SharpTurn,
			LabelFor(ESKKBScoreEventKind::SharpTurn, false), Params.SharpTurn.BasePoints, Params.SharpTurn, 0,
			Params);
	}

	// 6. Deliveries.
	ApplyDeliveries(State, Frame, Input.Deliveries, Params);

	// 7. A planet hit settles the combo immediately and ends the step.
	if (Input.bPlanetHit)
	{
		if (const TOptional<FScoreSettle> Settled = Settle(State, ESKKBSettleKind::Interrupt, Params))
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
			if (const TOptional<FScoreSettle> Settled = Settle(State, ESKKBSettleKind::Auto, Params))
			{
				Frame.Settles.Add(*Settled);
			}
		}
	}

	return Frame;
}

void ScoreCombo::ApplyDeliveries(FScoreComboState& State, FScoreFrame& Frame,
	TArrayView<const FScoreDelivery> Deliveries, const FSKKBScoreParams& Params)
{
	for (const FScoreDelivery& Delivery : Deliveries)
	{
		ApplyDelivery(State, Frame, Params, Delivery);
	}
}

TOptional<FScoreSettle> ScoreCombo::Settle(FScoreComboState& State, ESKKBSettleKind Kind,
	const FSKKBScoreParams& Params)
{
	if (!State.bComboActive)
	{
		return TOptional<FScoreSettle>();
	}

	const double PayoutRatio = Kind == ESKKBSettleKind::Interrupt ? Params.InterruptPayoutRatio : 1.0;
	const double Score = FMath::RoundToDouble(State.Pool * State.Mult * PayoutRatio);
	// The settle carries the numbers its payout used, so take them before the state is cleared.
	const FScoreSettle Settled{ Kind, Score, State.Pool, State.Mult };
	State.TotalScore += Score;
	State.BestSettleScore = FMath::Max(State.BestSettleScore, Score);
	State.Pool = 0.0;
	State.Mult = 1.f;
	State.ChainCount = 0;
	State.bComboActive = false;
	State.ComboTimer = 0.f;
	return TOptional<FScoreSettle>(Settled);
}

FScoreEvent ScoreCombo::EmitForDebug(FScoreComboState& State, ESKKBScoreEventKind Kind, bool bBurning,
	const FSKKBScoreParams& Params)
{
	FScoreFrame Frame;
	switch (Kind)
	{
	case ESKKBScoreEventKind::NearMiss:
		ApplyEvent(State, Frame, Kind, LabelFor(Kind, bBurning),
			bBurning ? Params.NearMissBurnBase : Params.NearMiss.BasePoints, Params.NearMiss, 0, Params);
		break;
	case ESKKBScoreEventKind::SharpTurn:
		ApplyEvent(State, Frame, Kind, LabelFor(Kind, bBurning), Params.SharpTurn.BasePoints, Params.SharpTurn,
			0, Params);
		break;
	case ESKKBScoreEventKind::Drift:
		ApplyEvent(State, Frame, Kind, LabelFor(Kind, bBurning), Params.Drift.BasePoints, Params.Drift, 0,
			Params);
		break;
	case ESKKBScoreEventKind::Delivery:
		return ApplyDelivery(State, Frame, Params, FScoreDelivery());
	}
	return Frame.Events.Last();
}

void ScoreCombo::Reset(FScoreComboState& State)
{
	State = FScoreComboState();
}

float ScoreCombo::FlightRate(float SpeedMs, const FSKKBScoreParams& Params)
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

FString ScoreCombo::LabelFor(ESKKBScoreEventKind Kind, bool bBurning)
{
	switch (Kind)
	{
	case ESKKBScoreEventKind::NearMiss:
		return bBurning ? TEXT("ブーストニアミス") : TEXT("ニアミス");
	case ESKKBScoreEventKind::SharpTurn:
		return TEXT("急旋回");
	case ESKKBScoreEventKind::Drift:
		return TEXT("ドリフト");
	case ESKKBScoreEventKind::Delivery:
		return NSLOCTEXT("SeikanKyubin", "ScoreDeliveryLabel", "納品").ToString();
	}
	return FString();
}

void ScoreCombo::ApplyEvent(FScoreComboState& State, FScoreFrame& Frame, ESKKBScoreEventKind Kind,
	const FString& Label, float Base, const FSKKBScoreEventParams& EventParams, int32 Chain,
	const FSKKBScoreParams& Params)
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
