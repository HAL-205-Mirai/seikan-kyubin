#include "Score/ScoreComboRules.h"

namespace
{
	/** Pays one near miss at the burn state it was earned in. */
	void PayNearMiss(FScoreComboState& State, FScoreFrame& Frame, bool bBurning, const FSKKBScoreParams& Params)
	{
		ScoreCombo::ApplyEvent(State, Frame, ESKKBScoreEventKind::NearMiss,
			ScoreCombo::LabelFor(ESKKBScoreEventKind::NearMiss, bBurning),
			bBurning ? Params.NearMissBurnBase : Params.NearMiss.BasePoints, Params.NearMiss, 0, Params);
	}

	/** Metres from the surface of the ship's swept sphere to the surface of Body, along this step's path. */
	double PathClearanceM(const FScoreBody& Body, const FScoreStepInput& Input)
	{
		// Distance from this step's path to the body's centre, then to its surface.
		const FVector ClosestM = FMath::ClosestPointOnSegment(Body.PositionM, Input.FromM, Input.ToM);
		return FVector::Dist(ClosestM, Body.PositionM) - Input.ShipRadiusM - Body.RadiusM;
	}

	/**
	 * Settles the near misses held from earlier steps. A body that broke was a hit, not a miss: dropped. A body gone from
	 * the step's bodies (destroyed, untagged) without a recorded break pays. Otherwise it pays once this step's path is out of
	 * the band, and is held while the path is inside it. A step that skips the sweep has no clearance, so those wait.
	 */
	void SettleHeldNearMisses(FScoreComboState& State, const FScoreStepInput& Input, const FSKKBScoreParams& Params,
		FScoreFrame& Frame)
	{
		TArray<FScoreHeldNearMiss> StillHeld;
		for (const FScoreHeldNearMiss& Held : State.HeldNearMisses)
		{
			if (Input.BrokenBodyIds.Contains(Held.BodyId))
			{
				continue;
			}
			const FScoreBody* Body = Input.Bodies.FindByPredicate([&Held](const FScoreBody& Candidate)
			{
				return Candidate.Id == Held.BodyId;
			});
			if (!Body)
			{
				PayNearMiss(State, Frame, Held.bBurning, Params);
			}
			else if (Input.bSweepValid && PathClearanceM(*Body, Input) > Params.NearMissClearanceM)
			{
				PayNearMiss(State, Frame, Held.bBurning, Params);
			}
			else
			{
				StillHeld.Add(Held);
			}
		}
		State.HeldNearMisses = MoveTemp(StillHeld);
	}
}

void ScoreCombo::DetectNearMiss(FScoreComboState& State, const FScoreStepInput& Input,
	const FSKKBScoreParams& Params, FScoreFrame& Frame)
{
	// Held near misses first, on every step, so a body that broke is dropped even across a jump.
	SettleHeldNearMisses(State, Input, Params, Frame);

	// A contact this step latches its body even when the sweep itself is skipped as a jump.
	for (const int32 BodyId : Input.LatchBodyIds)
	{
		State.LatchedBodyIds.Add(BodyId);
	}
	if (!Input.bSweepValid)
	{
		return;
	}

	const double RearmClearanceM = static_cast<double>(Params.NearMissClearanceM) * Params.NearMissRearmScale;
	for (const FScoreBody& Body : Input.Bodies)
	{
		const double ClearanceM = PathClearanceM(Body, Input);

		if (ClearanceM > RearmClearanceM)
		{
			State.LatchedBodyIds.Remove(Body.Id);
			continue;
		}
		if (ClearanceM > Params.NearMissClearanceM)
		{
			continue;
		}
		if (State.LatchedBodyIds.Contains(Body.Id))
		{
			continue;
		}
		// A contact, or a body already inside the ship, is not a miss, but it must latch so the
		// pass that follows cannot score.
		if (ClearanceM <= 0.0)
		{
			State.LatchedBodyIds.Add(Body.Id);
			continue;
		}
		// Too slow to score, and staying unlatched so the same body can score later at speed.
		if (Input.SpeedMs < Params.NearMissMinSpeed)
		{
			continue;
		}

		State.LatchedBodyIds.Add(Body.Id);
		if (Body.bDeferNearMiss)
		{
			// A body the ship can break stays held until the ship leaves the band: breaking it takes the ship through
			// the whole band first, and then there was no miss to pay.
			State.HeldNearMisses.Add(FScoreHeldNearMiss{ Body.Id, Input.bBurning });
			continue;
		}
		PayNearMiss(State, Frame, Input.bBurning, Params);
	}
}
