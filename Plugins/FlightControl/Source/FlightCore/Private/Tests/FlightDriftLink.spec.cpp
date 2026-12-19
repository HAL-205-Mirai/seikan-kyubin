#include "Misc/AutomationTest.h"
#include "FlightDriftLink.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightDriftLinkSpec, "FlightControl.Core.FlightDriftLink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FFlightDriftLinkSpec)

void FFlightDriftLinkSpec::Define()
{
	// Each test drives both sides by hand, in the order a real run would interleave them: the physics side's state
	// fields are set directly (no law yet), EndStep publishes a snapshot, and the game thread's reporter collects.
	It("plays two drift edges between collects as ordered start and end events", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		// The first frame looks at a quiet state: nothing to report yet.
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("quiet collect"), Events.Num(), 0);

		// Physics saw a drift start and, before the game's next look, the drift end.
		S.bDrifting = true;
		S.DriftTransitions = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		S.bDrifting = false;
		S.DriftTransitions = 2;
		FlightDriftLink::EndStep(S, StateGen, Snap);

		Rep.Collect(Snap, Events);
		TestEqual(TEXT("two events"), Events.Num(), 2);
		// The count guards keep a miscount from indexing an empty array, which would crash the runner instead of
		// failing the test.
		if (Events.Num() == 2)
		{
			TestFalse(TEXT("start is not a boost"), Events[0].bIsBoost);
			TestTrue(TEXT("start reports on"), Events[0].bDrifting);
			TestFalse(TEXT("end is not a boost"), Events[1].bIsBoost);
			TestFalse(TEXT("end reports off"), Events[1].bDrifting);
			TestEqual(TEXT("drift events carry no level"), Events[0].Level, 0);
		}
		TestFalse(TEXT("reported off at the end"), Rep.bDrifting);
		TestEqual(TEXT("transitions played"), Rep.SeenTransitions, 2);
	});

	It("plays an on, off, on run across collects in order", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("quiet collect"), Events.Num(), 0);

		// The drift starts and the game sees it.
		S.bDrifting = true;
		S.DriftTransitions = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("start event"), Events.Num(), 1);
		if (Events.Num() == 1)
		{
			TestTrue(TEXT("drift on"), Events[0].bDrifting);
		}

		// Then it ends and starts again before the game's next look.
		S.bDrifting = false;
		S.DriftTransitions = 2;
		S.bDrifting = true;
		S.DriftTransitions = 3;
		FlightDriftLink::EndStep(S, StateGen, Snap);

		Rep.Collect(Snap, Events);
		TestEqual(TEXT("two more events"), Events.Num(), 3);
		if (Events.Num() == 3)
		{
			TestFalse(TEXT("off again"), Events[1].bDrifting);
			TestTrue(TEXT("on again"), Events[2].bDrifting);
		}
		TestTrue(TEXT("reported on"), Rep.bDrifting);
		TestEqual(TEXT("transitions played"), Rep.SeenTransitions, 3);
	});

	It("plays a boost that started and ended between collects once, with its level", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("quiet collect"), Events.Num(), 0);

		// The whole boost, start and end, happened in physics before the game looked.
		S.ChargeSeconds = 0.25f;
		S.BoostRemaining = 0.f;
		S.BoostPower = 2.f / 3.f;
		S.BoostCount = 1;
		S.LastBoostLevel = 2;
		FlightDriftLink::EndStep(S, StateGen, Snap);

		Rep.Collect(Snap, Events);
		TestEqual(TEXT("one boost event"), Events.Num(), 1);
		if (Events.Num() == 1)
		{
			TestTrue(TEXT("is a boost"), Events[0].bIsBoost);
			TestEqual(TEXT("carries the boost's level"), Events[0].Level, 2);
			TestFalse(TEXT("boost's drift flag unused"), Events[0].bDrifting);
		}

		// The same snapshot again: boosts are counted, not queued, so no duplicate.
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("no duplicate"), Events.Num(), 1);
		TestEqual(TEXT("boosts played"), Rep.SeenBoosts, 1);

		// Telemetry follows this generation's latest state.
		TestEqual(TEXT("telemetry charge seconds"), Rep.ChargeSeconds, 0.25f);
		TestEqual(TEXT("telemetry boost remaining"), Rep.BoostRemaining, 0.f);
		TestEqual(TEXT("telemetry boost power"), Rep.BoostPower, 2.f / 3.f);
	});

	It("a reset discards an uncollected drift edge and boost", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("quiet collect"), Events.Num(), 0);

		// Two drift edges and a boost happened in physics; the game has not looked yet.
		S.bDrifting = true;
		S.DriftTransitions = 1;
		S.bDrifting = false;
		S.DriftTransitions = 2;
		S.ChargeSeconds = 0.4f;
		S.BoostRemaining = 0.3f;
		S.BoostPower = 1.f / 3.f;
		S.BoostCount = 1;
		S.LastBoostLevel = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);

		// The game respawns first: a new generation, and the reporter is pointed at it.
		const uint32 NewGen = FlightDriftLink::RequestReset(R);
		TestEqual(TEXT("generation bumped"), NewGen, 1u);
		Rep.Reset(NewGen);
		TestFalse(TEXT("reported drift cleared"), Rep.bDrifting);
		TestEqual(TEXT("seen transitions cleared"), Rep.SeenTransitions, 0);
		TestEqual(TEXT("seen boosts cleared"), Rep.SeenBoosts, 0);
		TestEqual(TEXT("telemetry cleared"), Rep.ChargeSeconds, 0.f);

		// The old-generation snapshot yields nothing, not even its telemetry.
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("stale snapshot"), Events.Num(), 0);
		TestEqual(TEXT("stale telemetry ignored"), Rep.ChargeSeconds, 0.f);

		// Physics steps under the new generation: the state is zero and its counters restart.
		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("state generation adopted"), StateGen, 1u);
		TestFalse(TEXT("state drift cleared"), S.bDrifting);
		TestEqual(TEXT("transitions restart"), S.DriftTransitions, 0);
		TestEqual(TEXT("boosts restart"), S.BoostCount, 0);
		TestEqual(TEXT("grip loss cleared"), S.GripLossRemaining, 0.f);
		TestEqual(TEXT("charge cleared"), S.ChargeSeconds, 0.f);
		TestEqual(TEXT("boost remaining cleared"), S.BoostRemaining, 0.f);
		TestEqual(TEXT("boost power cleared"), S.BoostPower, 0.f);
		TestEqual(TEXT("last boost level cleared"), S.LastBoostLevel, 0);

		// The first snapshot of the new generation: the fresh counters equal the seen ones, nothing plays.
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("fresh generation is empty"), Events.Num(), 0);

		// A later boost reports exactly once.
		S.BoostPower = 1.f;
		S.BoostCount = 1;
		S.LastBoostLevel = 3;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("one boost after the reset"), Events.Num(), 1);
		if (Events.Num() == 1)
		{
			TestTrue(TEXT("is the later boost"), Events[0].bIsBoost);
			TestEqual(TEXT("later boost level"), Events[0].Level, 3);
		}
	});

	It("a reset after a collected boost starts the boost and drift counters fresh", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("quiet collect"), Events.Num(), 0);

		// A boost the game saw.
		S.BoostPower = 1.f / 3.f;
		S.BoostCount = 1;
		S.LastBoostLevel = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("collected boost"), Events.Num(), 1);

		// Then the ship started drifting, uncollected when the reset lands.
		S.bDrifting = true;
		S.DriftTransitions = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);

		const uint32 NewGen = FlightDriftLink::RequestReset(R);
		Rep.Reset(NewGen);
		Events.Reset();
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("stale drift edge yields nothing"), Events.Num(), 0);

		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("state generation adopted"), StateGen, 1u);
		TestFalse(TEXT("drift cleared mid-air"), S.bDrifting);
		TestEqual(TEXT("transitions restart"), S.DriftTransitions, 0);
		TestEqual(TEXT("boosts restart"), S.BoostCount, 0);

		FlightDriftLink::EndStep(S, StateGen, Snap);
		Events.Reset();
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("fresh generation yields nothing"), Events.Num(), 0);

		// A later boost reports exactly once, even though the last generation already had one.
		S.BoostCount = 1;
		S.LastBoostLevel = 2;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Events.Reset();
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("one later boost"), Events.Num(), 1);
		if (Events.Num() == 1)
		{
			TestTrue(TEXT("is the later boost"), Events[0].bIsBoost);
			TestEqual(TEXT("later boost level"), Events[0].Level, 2);
		}
	});

	It("a reset mid-drift clears the reported drift and the telemetry", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		// The ship is drifting when the game last looked: the reporter is on, has seen the transition, and the
		// telemetry is up.
		S.bDrifting = true;
		S.DriftTransitions = 1;
		S.ChargeSeconds = 2.1f;
		S.BoostRemaining = 0.2f;
		S.BoostPower = 0.6f;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("drift start collected"), Events.Num(), 1);
		TestTrue(TEXT("reporter on"), Rep.bDrifting);
		TestEqual(TEXT("reporter saw the transition"), Rep.SeenTransitions, 1);
		TestEqual(TEXT("telemetry charge in"), Rep.ChargeSeconds, 2.1f);

		// A respawn mid-drift points the reporter at the new generation.
		const uint32 NewGen = FlightDriftLink::RequestReset(R);
		Rep.Reset(NewGen);
		TestFalse(TEXT("reported drift cleared"), Rep.bDrifting);
		TestEqual(TEXT("seen transitions cleared"), Rep.SeenTransitions, 0);
		TestEqual(TEXT("telemetry charge cleared"), Rep.ChargeSeconds, 0.f);
		TestEqual(TEXT("telemetry boost remaining cleared"), Rep.BoostRemaining, 0.f);
		TestEqual(TEXT("telemetry boost power cleared"), Rep.BoostPower, 0.f);

		// Physics adopts the generation, and the next life starts drifting again.
		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("state generation adopted"), StateGen, NewGen);
		S.bDrifting = true;
		S.DriftTransitions = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("new life's first edge plays"), Events.Num(), 2);
		if (Events.Num() == 2)
		{
			TestFalse(TEXT("new life's edge is not a boost"), Events[1].bIsBoost);
			TestTrue(TEXT("reports on again"), Events[1].bDrifting);
		}
	});

	It("grip loss requested after a reset survives it", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;

		FlightDriftLink::RequestReset(R);
		FlightDriftLink::RequestGripLoss(R, 1.f);
		TestEqual(TEXT("pending"), R.PendingGripLossSeconds, 1.f);

		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("grip loss adopted"), S.GripLossRemaining, 1.f);
		TestEqual(TEXT("state generation adopted"), StateGen, 1u);
		TestEqual(TEXT("pending consumed"), R.PendingGripLossSeconds, 0.f);
	});

	It("grip loss requested before a reset does not survive it", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;

		// A hull contact left its loss on the state, and a fresh request is pending, both before the reset.
		S.GripLossRemaining = 0.2f;
		FlightDriftLink::RequestGripLoss(R, 0.35f);
		FlightDriftLink::RequestReset(R);

		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("neither survives"), S.GripLossRemaining, 0.f);
		TestEqual(TEXT("state generation adopted"), StateGen, 1u);
		TestEqual(TEXT("pending consumed"), R.PendingGripLossSeconds, 0.f);
	});

	It("grip loss requests merge by max, ignoring non-finite and non-positive values", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		const float QNaN = std::numeric_limits<float>::quiet_NaN();
		const float QInf = std::numeric_limits<float>::infinity();

		FlightDriftLink::RequestGripLoss(R, 0.5f);
		FlightDriftLink::RequestGripLoss(R, 0.2f);
		// Non-finite and non-positive values requested last, after a valid one, must not poison the pending value:
		// max-merging with them is exactly the NaN case.
		FlightDriftLink::RequestGripLoss(R, QNaN);
		FlightDriftLink::RequestGripLoss(R, QInf);
		FlightDriftLink::RequestGripLoss(R, -1.f);
		TestEqual(TEXT("pending is still the max"), R.PendingGripLossSeconds, 0.5f);

		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("merged into the state"), S.GripLossRemaining, 0.5f);

		// Non-finite values alone on a fresh request leave nothing pending, and the state stays zero and finite.
		FFlightDriftState S2;
		uint32 StateGen2 = 0;
		FFlightDriftRequests R2;
		FlightDriftLink::RequestGripLoss(R2, QNaN);
		FlightDriftLink::RequestGripLoss(R2, QInf);
		FlightDriftLink::RequestGripLoss(R2, -1.f);
		TestEqual(TEXT("nothing pending"), R2.PendingGripLossSeconds, 0.f);
		FlightDriftLink::BeginStep(S2, StateGen2, R2);
		TestEqual(TEXT("state stays zero"), S2.GripLossRemaining, 0.f);
		TestTrue(TEXT("state stays finite"), FMath::IsFinite(S2.GripLossRemaining));

		// A smaller request never lowers the state's own value.
		FlightDriftLink::RequestGripLoss(R, 0.2f);
		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("smaller request keeps the state's value"), S.GripLossRemaining, 0.5f);
	});

	It("a begin step with nothing new applies nothing", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;

		FlightDriftLink::RequestGripLoss(R, 0.3f);
		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("first applies"), S.GripLossRemaining, 0.3f);

		// No new request: the law only decayed the state, and the second step must not re-apply or reset.
		S.GripLossRemaining = 0.15f;
		S.DriftTransitions = 3;
		FlightDriftLink::BeginStep(S, StateGen, R);
		TestEqual(TEXT("second step leaves the state"), S.GripLossRemaining, 0.15f);
		TestEqual(TEXT("no reset of the counters"), S.DriftTransitions, 3);
		TestEqual(TEXT("generation unchanged"), StateGen, 0u);
	});

	It("a collect with both a drift end and a boost orders the drift first", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftRequests R;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("quiet collect"), Events.Num(), 0);

		// The handbrake pull starts the drift, and the game sees it.
		S.bDrifting = true;
		S.DriftTransitions = 1;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("drift start collected"), Events.Num(), 1);

		// The release then ends the drift and grants the boost in the same physics step, so the game sees both
		// together.
		S.bDrifting = false;
		S.DriftTransitions = 2;
		S.BoostPower = 1.f;
		S.BoostCount = 1;
		S.LastBoostLevel = 3;
		FlightDriftLink::EndStep(S, StateGen, Snap);

		Rep.Collect(Snap, Events);
		TestEqual(TEXT("drift end and boost this collect"), Events.Num(), 3);
		if (Events.Num() == 3)
		{
			TestFalse(TEXT("drift end first"), Events[1].bIsBoost);
			TestFalse(TEXT("drift end state"), Events[1].bDrifting);
			TestTrue(TEXT("boost second"), Events[2].bIsBoost);
			TestEqual(TEXT("boost level"), Events[2].Level, 3);
		}
		TestFalse(TEXT("reported off"), Rep.bDrifting);
		TestEqual(TEXT("transitions played"), Rep.SeenTransitions, 2);
		TestEqual(TEXT("boosts played"), Rep.SeenBoosts, 1);
	});

	It("keeps the latest slide of its generation, plays no event for a switch of sides and clears it with a reset", [this]()
	{
		FFlightDriftState S;
		uint32 StateGen = 0;
		FFlightDriftSnapshot Snap;
		FFlightDriftReporter Rep;
		TArray<FFlightDriftEvent> Events;

		S.bDrifting = true;
		S.Direction = 1;
		S.DriftTransitions = 1;
		S.Slide = 0.5f;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("drift start"), Events.Num(), 1);
		TestEqual(TEXT("slide to the right"), Rep.Slide, 0.5f);

		// The sides switch: the slide passes 0 and goes negative, and the transition count stays.
		S.Direction = -1;
		S.Slide = -0.25f;
		FlightDriftLink::EndStep(S, StateGen, Snap);
		Rep.Collect(Snap, Events);
		TestEqual(TEXT("no event for the switch"), Events.Num(), 1);
		TestEqual(TEXT("slide to the left"), Rep.Slide, -0.25f);

		// A snapshot of another generation changes nothing.
		FFlightDriftSnapshot Stale = Snap;
		Stale.Generation = 7;
		Stale.State.Slide = 0.9f;
		Rep.Collect(Stale, Events);
		TestEqual(TEXT("the other generation's slide is ignored"), Rep.Slide, -0.25f);

		Rep.Reset(1);
		TestEqual(TEXT("the reset clears the slide"), Rep.Slide, 0.f);
	});

	It("publishes the step's full-slide arc rate with the state and generation", [this]()
	{
		FFlightDriftState S;
		FFlightDriftSnapshot DriftArcSnap;
		DriftArcSnap.TargetArcRateDegS = 99.f;

		S.Direction = 1;
		S.Slide = 0.25f;
		FlightDriftLink::EndStep(S, 3u, DriftArcSnap, 47.5f);

		TestEqual(TEXT("arc rate"), DriftArcSnap.TargetArcRateDegS, 47.5f);
		TestEqual(TEXT("state copied"), DriftArcSnap.State.Slide, 0.25f);
		TestEqual(TEXT("generation copied"), DriftArcSnap.Generation, 3u);
	});

	It("writes 0 over a previous arc rate from the 3-argument form", [this]()
	{
		FFlightDriftState S;
		FFlightDriftSnapshot DriftArcSnap;
		FlightDriftLink::EndStep(S, 0u, DriftArcSnap, 35.f);
		TestEqual(TEXT("the arc is published"), DriftArcSnap.TargetArcRateDegS, 35.f);

		FlightDriftLink::EndStep(S, 0u, DriftArcSnap);
		TestEqual(TEXT("the 3-argument form clears it"), DriftArcSnap.TargetArcRateDegS, 0.f);
	});
}

#endif
