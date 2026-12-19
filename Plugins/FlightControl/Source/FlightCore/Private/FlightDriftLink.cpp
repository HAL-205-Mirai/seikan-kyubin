#include "FlightDriftLink.h"

namespace FlightDriftLink
{
	void RequestGripLoss(FFlightDriftRequests& R, float Seconds)
	{
		if (!FMath::IsFinite(Seconds) || Seconds <= 0.f)
		{
			return;
		}
		R.PendingGripLossSeconds = FMath::Max(R.PendingGripLossSeconds, Seconds);
	}

	uint32 RequestReset(FFlightDriftRequests& R)
	{
		++R.Generation;
		R.PendingGripLossSeconds = 0.f;
		return R.Generation;
	}

	void BeginStep(FFlightDriftState& S, uint32& StateGeneration, FFlightDriftRequests& R)
	{
		// The order is fixed: the reset first, then the grip loss, so a suspension requested after the reset survives
		// it and a contact or suspension from before it does not.
		if (R.Generation != StateGeneration)
		{
			S.Reset();
			StateGeneration = R.Generation;
		}
		S.GripLossRemaining = FMath::Max(S.GripLossRemaining, R.PendingGripLossSeconds);
		R.PendingGripLossSeconds = 0.f;
	}

	void EndStep(const FFlightDriftState& S, uint32 StateGeneration, FFlightDriftSnapshot& Out, float TargetArcRateDegS)
	{
		Out.State = S;
		Out.Generation = StateGeneration;
		Out.TargetArcRateDegS = TargetArcRateDegS;
	}
}

void FFlightDriftReporter::Reset(uint32 NewGeneration)
{
	Generation = NewGeneration;
	bDrifting = false;
	SeenTransitions = 0;
	SeenBoosts = 0;
	ChargeSeconds = 0.f;
	Slide = 0.f;
	BoostRemaining = 0.f;
	BoostPower = 0.f;
}

void FFlightDriftReporter::Collect(const FFlightDriftSnapshot& Snap, TArray<FFlightDriftEvent>& Out)
{
	if (Snap.Generation != Generation)
	{
		return;
	}

	// One event per unseen edge, alternating from the reported state: this event's bDrifting is the state after that
	// edge.
	const int32 UnseenTransitions = FMath::Max(Snap.State.DriftTransitions - SeenTransitions, 0);
	for (int32 Edge = 0; Edge < UnseenTransitions; ++Edge)
	{
		FFlightDriftEvent Event;
		Event.bDrifting = !bDrifting;
		Out.Add(Event);
		bDrifting = Event.bDrifting;
	}
	SeenTransitions += UnseenTransitions;

	// Boosts are counted, not queued: any number started and ended between two collects reports once.
	if (Snap.State.BoostCount > SeenBoosts)
	{
		FFlightDriftEvent Event;
		Event.bIsBoost = true;
		Event.Level = Snap.State.LastBoostLevel;
		Out.Add(Event);
		SeenBoosts = Snap.State.BoostCount;
	}

	// The latest telemetry of this generation's state.
	ChargeSeconds = Snap.State.ChargeSeconds;
	Slide = Snap.State.Slide;
	BoostRemaining = Snap.State.BoostRemaining;
	BoostPower = Snap.State.BoostPower;
}
