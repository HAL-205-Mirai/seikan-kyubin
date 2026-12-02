#pragma once

#include "Score/ScoreComboParams.h"

/**
 * The rule numbers the score specs run with: the C++ defaults written out field by field, so that only the one
 * spec that pins FSKKBScoreParams{} fails when a default is tuned.
 */
inline FSKKBScoreParams MakeScoreTestParams()
{
	FSKKBScoreParams P;
	P.ComboWindowSeconds = 3.f;
	P.MultMax = 5.f;
	P.EnergyMax = 1000.f;
	P.AfterburnerEnergyCost = 110.f;
	P.RateMove = 5.f;
	P.RateMid = 15.f;
	P.RateHigh = 40.f;
	P.RateBurn = 60.f;
	P.SpeedMoveMin = 5.f;
	P.SpeedMid = 50.f;
	P.SpeedHigh = 80.f;
	P.SpeedBurnTier = 95.f;
	P.NearMiss.BasePoints = 200.f;
	P.NearMiss.MultStep = 0.25f;
	P.NearMiss.bRefreshesWindow = true;
	P.NearMissBurnBase = 300.f;
	P.SharpTurn.BasePoints = 100.f;
	P.SharpTurn.MultStep = 0.25f;
	P.SharpTurn.bRefreshesWindow = true;
	P.Drift.BasePoints = 50.f;
	P.Drift.MultStep = 0.25f;
	P.Drift.bRefreshesWindow = true;
	P.Delivery.BasePoints = 400.f;
	P.Delivery.MultStep = 0.5f;
	P.Delivery.bRefreshesWindow = true;
	P.DeliveryRuleFailedScale = 0.5f;
	P.NearMissClearanceM = 3.f;
	P.NearMissRearmScale = 1.5f;
	P.NearMissMinSpeed = 30.f;
	P.SharpTurnAngleDeg = 30.f;
	P.SharpTurnRateRatio = 0.75f;
	P.SharpTurnMinSpeed = 10.f;
	P.SharpTurnCooldownSeconds = 0.6f;
	P.PlanetContactRearmSeconds = 0.35f;
	P.InterruptPayoutRatio = 1.f;
	return P;
}
