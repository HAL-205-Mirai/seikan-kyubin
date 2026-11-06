#include "Score/ScoreComboRules.h"

void ScoreCombo::DetectNearMiss(FScoreComboState& State, const FScoreStepInput& Input,
	const FSeikanScoreParams& Params, FScoreFrame& Frame)
{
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
		// Distance from this step's path to the body's centre, then to its surface.
		const FVector ClosestM = FMath::ClosestPointOnSegment(Body.PositionM, Input.FromM, Input.ToM);
		const double ClearanceM = FVector::Dist(ClosestM, Body.PositionM)
			- Input.ShipRadiusM - Body.RadiusM;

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
		ApplyEvent(State, Frame, ESeikanScoreEventKind::NearMiss,
			LabelFor(ESeikanScoreEventKind::NearMiss, Input.bBurning),
			Input.bBurning ? Params.NearMissBurnBase : Params.NearMiss.BasePoints, Params.NearMiss, 0, Params);
	}
}
