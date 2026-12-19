#include "Misc/AutomationTest.h"
#include "FlightChaseCamera.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "FlightDriftMode.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The chase camera's look-ahead through whole drifts, entries and switches, flown by the real drift law. */
BEGIN_DEFINE_SPEC(FFlightChaseCameraDriftSpec, "FlightControl.Core.FlightChaseCamera.Drift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FFlightControlParams C;
	FQuat Q = FQuat::Identity;
	FVector W = FVector::ZeroVector;
	FVector V = FVector::ZeroVector;
	FVector P = FVector::ZeroVector;
	FFlightDriftState Drift;
	FFlightChaseCamera Chase;
	/** Feed each step's drift arc into the camera like the ship's arm; false flies a case as the control. */
	bool bChaseDriftArcWired = true;

	/** Tolerances; the new cases take their steady offsets from the flight itself, not from literals. */
	static constexpr double ChaseDriftReversalTol = 0.05;
	static constexpr double ChaseDriftOvershootTol = 0.05;
	static constexpr double ChaseDriftReleaseTol = 0.1;
	static constexpr double ChaseDriftControlReversal = 2.0;
	/** Bound on a full-stick tap's release follow: the nose turns faster than before the tap for ~2 frames. */
	static constexpr double ChaseDriftTapReleaseTol = 0.15;

	/** The ship's horizontal angle from the view's centre over one drift, deg (+ = right of centre). */
	struct FTrace
	{
		TArray<double> Entry;
		TArray<double> Release;
		double Steady() const { return Entry.Last(); }
	};

	/** One leg of a flight: the stick, the thrust and the drift button held for Seconds. */
	struct FDriftLeg
	{
		float Turn = 0.f;
		float Thrust = 0.f;
		bool bHandbrake = false;
		double Seconds = 0.0;
	};

	/** A trace's motion in the expected direction Sign (+1: the offset should rise; -1: it should fall). */
	struct FDriftMove
	{
		/** The furthest the offset reaches in the expected direction, starting from Before. */
		double Furthest = 0.0;
		/** The largest move back from the running extremum against the expected direction. */
		double Reversal = 0.0;
	};

	/** The game's drift speeds and chase camera (SKKBShipTuning.cpp); the look-ahead's heading is the test's. */
	static FFlightControlParams GameParams()
	{
		FFlightControlParams Out;
		Out.TopSpeed = 60.f; Out.AfterburnerMultiplier = 100.f / 60.f;
		Out.DriftMinSpeed = 8.f; Out.DriftHoldSpeed = 30.f; Out.DriftMaxSpeed = 40.f;
		Out.DriftBoostAccel = 180.f; Out.DriftBoostSpeed = 120.f;
		Out.bChaseCamera = true; Out.ArmLength = 11.f; Out.CameraHeight = 2.75f; Out.bCameraFollowInShipFrame = true;
		Out.CameraLagSpeed = 10.f; Out.CameraPositionDamping = 1.f;
		Out.CameraLookLagSpeed = 10.f; Out.CameraLookDamping = 1.f; Out.CameraLookMaxOffsetDeg = 12.f; Out.bCameraLookLeads = true;
		Out.CameraLookAheadSec = 0.10f; Out.CameraLookAheadBuildRate = 6.f; Out.CameraLookAheadReleaseRate = 12.f;
		Out.bCameraLookAheadFromVelocity = false; Out.bCameraLookAheadSlowerHeading = false;
		return Out;
	}

	/** One step with the command: the drift law, then the camera with the stepped drift's arc as the ship sets it. */
	double DriftStep(const FFlightCommand& Command, float Dt, bool bSnap)
	{
		const FVector Accel = FlightControlMath::LinearAccelWorld(Drift, Q, V * FlightCoreMath::CmPerMeter, Command, false, C, Dt);
		const FVector Alpha = FlightControlMath::AngularAccelWorld(Q, W, Command, C, Drift, V);
		W += Alpha * Dt;
		Q = FlightCoreMath::IntegrateRotation(Q, W, Dt);
		V += Accel / FlightCoreMath::CmPerMeter * Dt;
		P += V * FlightCoreMath::CmPerMeter * Dt;
		Chase.ShipVelocityCmS = V * FlightCoreMath::CmPerMeter;
		Chase.DriftArcRateDegS = bChaseDriftArcWired ? FlightDriftMode::TargetArcRateDeg(Drift, Command.Turn, C) : 0.0;
		const FQuat View = Chase.Update(P, Q.GetForwardVector(), FQuat::Identity, V.Size(), Dt, bSnap, C);
		const FVector ToShip = (P - Chase.CameraLocationCm).GetSafeNormal();
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToShip | View.GetRightVector(), -1.0, 1.0)));
	}

	double Step(bool bHandbrake, float Turn, float Dt, bool bSnap = false, float Thrust = 0.f)
	{
		FFlightCommand Command;
		Command.bAutoLevel = true;
		Command.bHandbrake = bHandbrake;
		Command.Turn = Turn;
		Command.Thrust = Thrust;
		return DriftStep(Command, Dt, bSnap);
	}

	/**
	 * Flies the legs in order from the 40 m/s launch, snapped first, and returns the ship's offset after every step of
	 * each leg.
	 */
	TArray<TArray<double>> FlyDriftLegs(const TArray<FDriftLeg>& DriftLegs, float ChaseDt)
	{
		Q = FQuat::Identity; W = FVector::ZeroVector; V = FVector(40.0, 0.0, 0.0); P = FVector::ZeroVector;
		Drift = FFlightDriftState(); Chase = FFlightChaseCamera();
		Step(false, 0.f, ChaseDt, true);
		TArray<TArray<double>> DriftTraces;
		DriftTraces.SetNum(DriftLegs.Num());
		for (int32 DriftLegIndex = 0; DriftLegIndex < DriftLegs.Num(); ++DriftLegIndex)
		{
			const FDriftLeg& DriftLeg = DriftLegs[DriftLegIndex];
			const int32 DriftLegSteps = FMath::RoundToInt(DriftLeg.Seconds / ChaseDt);
			for (int32 DriftStepIndex = 0; DriftStepIndex < DriftLegSteps; ++DriftStepIndex)
			{
				DriftTraces[DriftLegIndex].Add(Step(DriftLeg.bHandbrake, DriftLeg.Turn, ChaseDt, false, DriftLeg.Thrust));
			}
		}
		return DriftTraces;
	}

	/** The largest move back from the running extremum against Sign (+1: rise; -1: fall), starting from Before. */
	static FDriftMove DriftTraceMove(const TArray<double>& ChaseSamples, double ChaseBefore, double ChaseSign)
	{
		FDriftMove ChaseMove;
		ChaseMove.Furthest = ChaseBefore;
		for (const double ChaseValue : ChaseSamples)
		{
			ChaseMove.Furthest = ChaseSign > 0.0 ? FMath::Max(ChaseMove.Furthest, ChaseValue) : FMath::Min(ChaseMove.Furthest, ChaseValue);
			ChaseMove.Reversal = FMath::Max(ChaseMove.Reversal, (ChaseMove.Furthest - ChaseValue) * ChaseSign);
		}
		return ChaseMove;
	}

	/** How far ChaseExtreme went past ChaseReference in the expected direction ChaseSign: positive is beyond it. */
	static double DriftBeyond(double ChaseExtreme, double ChaseReference, double ChaseSign)
	{
		return (ChaseExtreme - ChaseReference) * ChaseSign;
	}

	/** The case's label: mirror side, frame rate and thrust. */
	static FString DriftCaseLabel(float ChaseMirror, float ChaseDt, float ChaseThrust)
	{
		return FString::Printf(TEXT("%s, %.0f Hz, thrust %.0f: "), ChaseMirror > 0.f ? TEXT("right") : TEXT("left"), 1.f / ChaseDt, ChaseThrust);
	}

	/** 1 s straight at 40 m/s, a right drift entered with a 0.3 s full flick then held at Turn for 1.7 s, then 2 s released. */
	FTrace FlyDrift(float Turn, float Dt)
	{
		Q = FQuat::Identity; W = FVector::ZeroVector; V = FVector(40.0, 0.0, 0.0); P = FVector::ZeroVector;
		Drift = FFlightDriftState(); Chase = FFlightChaseCamera();
		Step(false, 0.f, Dt, true);
		for (int32 I = 0; I < FMath::RoundToInt(1.0 / Dt); ++I) Step(false, 0.f, Dt);
		FTrace Out;
		for (int32 I = 1; I <= FMath::RoundToInt(2.0 / Dt); ++I) Out.Entry.Add(Step(true, I * Dt < 0.3 ? 1.f : Turn, Dt));
		for (int32 I = 1; I <= FMath::RoundToInt(2.0 / Dt); ++I) Out.Release.Add(Step(false, 0.f, Dt));
		return Out;
	}

	/** True when every step moves the same way as Sign (or holds), within a hair. */
	static bool IsMonotone(const TArray<double>& Values, double Start, double Sign)
	{
		double Previous = Start;
		for (const double Value : Values)
		{
			if ((Value - Previous) * Sign < -1e-3) return false;
			Previous = Value;
		}
		return true;
	}

	/**
	 * Flies a full-stick pre-turn, a drift held with the stick still toward it and a release still turning; then the
	 * same flight with the arc not wired into the camera, as the control.
	 */
	void CheckMidTurnDrift(float ChasePreTurnSeconds, float ChaseMirror, float ChaseDt, float ChaseThrust)
	{
		const FString ChaseLabel = FString::Printf(TEXT("%.1f s pre-turn, %s"), ChasePreTurnSeconds, *DriftCaseLabel(ChaseMirror, ChaseDt, ChaseThrust));
		const TArray<FDriftLeg> DriftLegs = {
			FDriftLeg{ ChaseMirror, ChaseThrust, false, ChasePreTurnSeconds },
			FDriftLeg{ ChaseMirror, ChaseThrust, true, 2.0 },
			FDriftLeg{ ChaseMirror, ChaseThrust, false, 1.5 },
		};
		const double ChaseSign = -static_cast<double>(ChaseMirror);
		bChaseDriftArcWired = true;
		const TArray<TArray<double>> DriftTraces = FlyDriftLegs(DriftLegs, ChaseDt);
		const double ChasePre = DriftTraces[0].Last();
		const FDriftMove ChaseEntry = DriftTraceMove(DriftTraces[1], ChasePre, ChaseSign);
		const double ChaseSteady = DriftTraces[1].Last();
		double ChaseReleaseWorst = 0.0;
		for (const double ChaseValue : DriftTraces[2]) ChaseReleaseWorst = FMath::Max(ChaseReleaseWorst, FMath::Abs(ChaseValue - ChaseSteady));
		const double ChaseOvershoot = DriftBeyond(ChaseEntry.Furthest, ChaseSteady, ChaseSign);
		AddInfo(ChaseLabel + FString::Printf(TEXT("entry %.3f -> %.3f steady, reversal %.4f deg, overshoot %.4f deg, release worst %.4f deg"),
			ChasePre, ChaseSteady, ChaseEntry.Reversal, ChaseOvershoot, ChaseReleaseWorst));
		TestTrue(ChaseLabel + FString::Printf(TEXT("entry reversal %.4f deg within %.2f"), ChaseEntry.Reversal, ChaseDriftReversalTol), ChaseEntry.Reversal <= ChaseDriftReversalTol);
		TestTrue(ChaseLabel + FString::Printf(TEXT("entry overshoot %.4f deg beyond the steady offset within %.2f"), ChaseOvershoot, ChaseDriftOvershootTol), ChaseOvershoot <= ChaseDriftOvershootTol);
		TestTrue(ChaseLabel + FString::Printf(TEXT("release stays within %.4f deg of the steady offset"), ChaseReleaseWorst), ChaseReleaseWorst <= ChaseDriftReleaseTol);
		bChaseDriftArcWired = false;
		const TArray<TArray<double>> ChaseControlTraces = FlyDriftLegs(DriftLegs, ChaseDt);
		bChaseDriftArcWired = true;
		const FDriftMove ChaseControlEntry = DriftTraceMove(ChaseControlTraces[1], ChaseControlTraces[0].Last(), ChaseSign);
		AddInfo(ChaseLabel + FString::Printf(TEXT("control without the arc wired reverses %.4f deg on entry"), ChaseControlEntry.Reversal));
		TestTrue(ChaseLabel + FString::Printf(TEXT("control without the arc reverses %.4f deg over %.1f"), ChaseControlEntry.Reversal, ChaseDriftControlReversal), ChaseControlEntry.Reversal > ChaseDriftControlReversal);
	}
END_DEFINE_SPEC(FFlightChaseCameraDriftSpec)

void FFlightChaseCameraDriftSpec::Define()
{
	BeforeEach([this]() { C = GameParams(); bChaseDriftArcWired = true; });

	It("keeps a drift's entry and release free of a swing with the slower heading", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
		{
			for (const float Turn : { 1.f, 0.f })
			{
				const FTrace Trace = FlyDrift(Turn, Dt);
				const FString Label = FString::Printf(TEXT("%.0f Hz, stick %.0f: "), 1.f / Dt, Turn);
				const double Steady = Trace.Steady();
				double Outermost = 0.0;
				for (const double Value : Trace.Entry) Outermost = FMath::Min(Outermost, Value);
				TestTrue(Label + TEXT("the ship sits outside the drift's turn"), Steady < -2.0);
				TestTrue(Label + TEXT("entry goes no further out than the steady drift"), Outermost >= Steady - 0.05);
				TestTrue(Label + TEXT("release returns monotonically"), IsMonotone(Trace.Release, Steady, 1.0));
				TestTrue(Label + TEXT("release ends centred"), FMath::Abs(Trace.Release.Last()) < 0.05);
			}
		}
	});

	It("swings out on a drift's entry with the nose, and on its release with the velocity", [this]()
	{
		bChaseDriftArcWired = false;
		for (const float Turn : { 1.f, 0.f })
		{
			C = GameParams();
			const FTrace Nose = FlyDrift(Turn, 1.f / 60.f);
			double NoseOutermost = 0.0;
			for (const double Value : Nose.Entry) NoseOutermost = FMath::Min(NoseOutermost, Value);
			TestTrue(FString::Printf(TEXT("stick %.0f: the nose swings out on entry"), Turn), NoseOutermost < Nose.Steady() - 3.0);

			C.bCameraLookAheadFromVelocity = true;
			const FTrace Velocity = FlyDrift(Turn, 1.f / 60.f);
			double VelocityOutermost = 0.0;
			for (const double Value : Velocity.Release) VelocityOutermost = FMath::Min(VelocityOutermost, Value);
			TestTrue(FString::Printf(TEXT("stick %.0f: the velocity swings out on release"), Turn), VelocityOutermost < Velocity.Steady() - 3.0);
		}
	});

	It("holds a mid-turn drift entry and a release still turning without a swing", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					CheckMidTurnDrift(1.0f, ChaseMirror, ChaseDt, ChaseThrust);
				}
			}
		}
	});

	It("holds a 1.5 s pre-turn drift entry and a release still turning without a swing", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					CheckMidTurnDrift(1.5f, ChaseMirror, ChaseDt, ChaseThrust);
				}
			}
		}
	});

	It("grows from a half turn to the tight-drift offset without a reversal", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					const FString ChaseLabel = DriftCaseLabel(ChaseMirror, ChaseDt, ChaseThrust);
					const TArray<FDriftLeg> DriftLegs = {
						FDriftLeg{ 0.5f * ChaseMirror, ChaseThrust, false, 1.0 },
						FDriftLeg{ ChaseMirror, ChaseThrust, true, 2.0 },
					};
					const TArray<TArray<double>> DriftTraces = FlyDriftLegs(DriftLegs, ChaseDt);
					const double ChaseSign = -static_cast<double>(ChaseMirror);
					const double ChasePre = DriftTraces[0].Last();
					const FDriftMove ChaseEntry = DriftTraceMove(DriftTraces[1], ChasePre, ChaseSign);
					const double ChaseSteady = DriftTraces[1].Last();
					const double ChaseGrowth = DriftBeyond(ChaseSteady, ChasePre, ChaseSign);
					const double ChaseOvershoot = DriftBeyond(ChaseEntry.Furthest, ChaseSteady, ChaseSign);
					AddInfo(ChaseLabel + FString::Printf(TEXT("half turn %.3f -> tight drift %.3f, reversal %.4f deg, growth %.3f deg, overshoot %.4f deg"),
						ChasePre, ChaseSteady, ChaseEntry.Reversal, ChaseGrowth, ChaseOvershoot));
					TestTrue(ChaseLabel + FString::Printf(TEXT("reversal %.4f deg within %.2f"), ChaseEntry.Reversal, ChaseDriftReversalTol), ChaseEntry.Reversal <= ChaseDriftReversalTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("grows %.3f deg to the tight-drift offset"), ChaseGrowth), ChaseGrowth > ChaseDriftReversalTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("overshoot %.4f deg beyond the tight-drift offset within %.2f"), ChaseOvershoot, ChaseDriftOvershootTol), ChaseOvershoot <= ChaseDriftOvershootTol);
				}
			}
		}
	});

	It("eases from a full turn to the neutral-drift offset without stepping past it", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					const FString ChaseLabel = DriftCaseLabel(ChaseMirror, ChaseDt, ChaseThrust);
					const TArray<FDriftLeg> DriftLegs = {
						FDriftLeg{ ChaseMirror, ChaseThrust, false, 1.5 },
						FDriftLeg{ ChaseMirror, ChaseThrust, true, ChaseDt },
						FDriftLeg{ 0.f, ChaseThrust, true, 2.0 },
					};
					const TArray<TArray<double>> DriftTraces = FlyDriftLegs(DriftLegs, ChaseDt);
					const double ChaseSign = static_cast<double>(ChaseMirror);
					const double ChasePre = DriftTraces[0].Last();
					TArray<double> ChaseSamples;
					ChaseSamples.Reserve(DriftTraces[1].Num() + DriftTraces[2].Num());
					ChaseSamples.Append(DriftTraces[1]);
					ChaseSamples.Append(DriftTraces[2]);
					const FDriftMove ChaseMove = DriftTraceMove(ChaseSamples, ChasePre, ChaseSign);
					const double ChaseSteady = DriftTraces[2].Last();
					const double ChaseStepPast = DriftBeyond(ChaseMove.Furthest, ChaseSteady, ChaseSign);
					const double ChaseShift = DriftBeyond(ChaseSteady, ChasePre, ChaseSign);
					AddInfo(ChaseLabel + FString::Printf(TEXT("full turn %.3f -> neutral drift %.3f, reversal %.4f deg, step past %.4f deg"),
						ChasePre, ChaseSteady, ChaseMove.Reversal, ChaseStepPast));
					TestTrue(ChaseLabel + FString::Printf(TEXT("reversal %.4f deg within %.2f"), ChaseMove.Reversal, ChaseDriftReversalTol), ChaseMove.Reversal <= ChaseDriftReversalTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("no step past the neutral-drift offset: %.4f deg within %.2f"), ChaseStepPast, ChaseDriftOvershootTol), ChaseStepPast <= ChaseDriftOvershootTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("moves %.3f deg toward the neutral-drift offset"), ChaseShift), ChaseShift > ChaseDriftReversalTol);
				}
			}
		}
	});

	It("crosses from a settled drift to a full-stick reversal without a reversal", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					const FString ChaseLabel = DriftCaseLabel(ChaseMirror, ChaseDt, ChaseThrust);
					const TArray<FDriftLeg> DriftLegs = {
						FDriftLeg{ ChaseMirror, ChaseThrust, false, 1.0 },
						FDriftLeg{ ChaseMirror, ChaseThrust, true, 2.0 },
						FDriftLeg{ -ChaseMirror, ChaseThrust, true, 2.0 },
					};
					const TArray<TArray<double>> DriftTraces = FlyDriftLegs(DriftLegs, ChaseDt);
					const double ChaseSign = static_cast<double>(ChaseMirror);
					const double ChaseBefore = DriftTraces[1].Last();
					const FDriftMove ChaseSwitch = DriftTraceMove(DriftTraces[2], ChaseBefore, ChaseSign);
					const double ChaseAfter = DriftTraces[2].Last();
					const double ChaseCrossed = ChaseAfter * static_cast<double>(ChaseMirror);
					const double ChaseMirrorError = FMath::Abs(ChaseAfter + ChaseBefore);
					AddInfo(ChaseLabel + FString::Printf(TEXT("switch %.3f -> %.3f, reversal %.4f deg, crossed %.3f deg, mirrored steady off by %.4f deg"),
						ChaseBefore, ChaseAfter, ChaseSwitch.Reversal, ChaseCrossed, ChaseMirrorError));
					TestTrue(ChaseLabel + FString::Printf(TEXT("switch reversal %.4f deg within %.2f"), ChaseSwitch.Reversal, ChaseDriftReversalTol), ChaseSwitch.Reversal <= ChaseDriftReversalTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("crosses to the other side: %.3f deg"), ChaseCrossed), ChaseCrossed > ChaseDriftReversalTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("settles at the mirrored steady offset, off by %.4f deg"), ChaseMirrorError), ChaseMirrorError <= ChaseDriftReversalTol);
				}
			}
		}
	});

	It("holds a 0.15 s drift tap with the stick centred through release without an outward pulse", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					const FString ChaseLabel = DriftCaseLabel(ChaseMirror, ChaseDt, ChaseThrust);
					const double ChaseHoldSeconds = FMath::RoundToInt(0.15 / static_cast<double>(ChaseDt)) * static_cast<double>(ChaseDt);
					const TArray<FDriftLeg> DriftLegs = {
						FDriftLeg{ ChaseMirror, ChaseThrust, false, 1.0 },
						FDriftLeg{ ChaseMirror, ChaseThrust, true, ChaseDt },
						FDriftLeg{ 0.f, ChaseThrust, true, ChaseHoldSeconds - ChaseDt },
						FDriftLeg{ 0.f, ChaseThrust, false, 2.0 },
					};
					const double ChaseSign = -static_cast<double>(ChaseMirror);
					bChaseDriftArcWired = true;
					const TArray<TArray<double>> ChaseWired = FlyDriftLegs(DriftLegs, ChaseDt);
					bChaseDriftArcWired = false;
					const TArray<TArray<double>> ChaseUnwired = FlyDriftLegs(DriftLegs, ChaseDt);
					bChaseDriftArcWired = true;
					const double ChasePreExtremum = DriftTraceMove(ChaseWired[0], 0.0, ChaseSign).Furthest;
					TArray<double> ChaseSamples;
					ChaseSamples.Reserve(ChaseWired[1].Num() + ChaseWired[2].Num() + ChaseWired[3].Num());
					ChaseSamples.Append(ChaseWired[1]);
					ChaseSamples.Append(ChaseWired[2]);
					ChaseSamples.Append(ChaseWired[3]);
					const FDriftMove ChaseTap = DriftTraceMove(ChaseSamples, ChasePreExtremum, ChaseSign);
					const double ChaseOutward = DriftBeyond(ChaseTap.Furthest, ChasePreExtremum, ChaseSign);
					const double ChaseEnd = ChaseWired[3].Last();
					const double ChaseWiredPeak = DriftBeyond(DriftTraceMove(ChaseWired[3], ChasePreExtremum, ChaseSign).Furthest, ChasePreExtremum, ChaseSign);
					const double ChaseUnwiredPeak = DriftBeyond(DriftTraceMove(ChaseUnwired[3], ChasePreExtremum, ChaseSign).Furthest, ChasePreExtremum, ChaseSign);
					AddInfo(ChaseLabel + FString::Printf(TEXT("centred tap: pre-entry extremum %.3f deg, outward %.4f deg over hold and release, ends at %.4f deg; wired held %.3f release peak %.4f; unwired held %.3f release peak %.4f (peaks beyond the pre-entry extremum)"),
						ChasePreExtremum, ChaseOutward, ChaseEnd, ChaseWired[2].Last(), ChaseWiredPeak, ChaseUnwired[2].Last(), ChaseUnwiredPeak));
					TestTrue(ChaseLabel + FString::Printf(TEXT("outward excursion %.4f deg beyond the pre-entry extremum over hold and release within %.2f"), ChaseOutward, ChaseDriftOvershootTol), ChaseOutward <= ChaseDriftOvershootTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("ends centred at %.4f deg within %.2f"), ChaseEnd, ChaseDriftReversalTol), FMath::Abs(ChaseEnd) < ChaseDriftReversalTol);
				}
			}
		}
	});

	It("holds a 0.15 s full-stick drift tap at the pre-entry extremum and ends centred", [this]()
	{
		C.bCameraLookAheadSlowerHeading = true;
		for (const float ChaseMirror : { 1.f, -1.f })
		{
			for (const float ChaseDt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ChaseThrust : { 1.f, 0.f })
				{
					const FString ChaseLabel = DriftCaseLabel(ChaseMirror, ChaseDt, ChaseThrust);
					const double ChaseHoldSeconds = FMath::RoundToInt(0.15 / static_cast<double>(ChaseDt)) * static_cast<double>(ChaseDt);
					const TArray<FDriftLeg> DriftLegs = {
						FDriftLeg{ ChaseMirror, ChaseThrust, false, 1.0 },
						FDriftLeg{ ChaseMirror, ChaseThrust, true, ChaseHoldSeconds },
						FDriftLeg{ 0.f, ChaseThrust, false, 2.0 },
					};
					const double ChaseSign = -static_cast<double>(ChaseMirror);
					bChaseDriftArcWired = true;
					const TArray<TArray<double>> ChaseWired = FlyDriftLegs(DriftLegs, ChaseDt);
					bChaseDriftArcWired = false;
					const TArray<TArray<double>> ChaseUnwired = FlyDriftLegs(DriftLegs, ChaseDt);
					bChaseDriftArcWired = true;
					const double ChasePreExtremum = DriftTraceMove(ChaseWired[0], 0.0, ChaseSign).Furthest;
					const FDriftMove ChaseTapOut = DriftTraceMove(ChaseWired[1], ChasePreExtremum, ChaseSign);
					const FDriftMove ChaseTapIn = DriftTraceMove(ChaseWired[1], ChasePreExtremum, -ChaseSign);
					const double ChaseTapOutward = DriftBeyond(ChaseTapOut.Furthest, ChasePreExtremum, ChaseSign);
					const double ChaseTapInward = DriftBeyond(ChaseTapIn.Furthest, ChasePreExtremum, -ChaseSign);
					const double ChaseReleaseOutward = DriftBeyond(DriftTraceMove(ChaseWired[2], ChasePreExtremum, ChaseSign).Furthest, ChasePreExtremum, ChaseSign);
					const double ChaseUnwiredReleaseOutward = DriftBeyond(DriftTraceMove(ChaseUnwired[2], ChasePreExtremum, ChaseSign).Furthest, ChasePreExtremum, ChaseSign);
					const double ChaseEnd = ChaseWired[2].Last();
					AddInfo(ChaseLabel + FString::Printf(TEXT("full-stick tap: pre-entry extremum %.3f deg, outward pulse %.4f deg, inward move %.4f deg, ends at %.4f deg; wired held %.3f release peak %.4f; unwired held %.3f release peak %.4f (peaks beyond the pre-entry extremum)"),
						ChasePreExtremum, ChaseTapOutward, ChaseTapInward, ChaseEnd, ChaseWired[1].Last(), ChaseReleaseOutward, ChaseUnwired[1].Last(), ChaseUnwiredReleaseOutward));
					TestTrue(ChaseLabel + FString::Printf(TEXT("outward pulse %.4f deg beyond the pre-entry extremum within %.2f"), ChaseTapOutward, ChaseDriftOvershootTol), ChaseTapOutward <= ChaseDriftOvershootTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("holds at the pre-entry extremum, moving %.4f deg inward within %.2f"), ChaseTapInward, ChaseDriftOvershootTol), ChaseTapInward <= ChaseDriftOvershootTol);
					// After a tap the nose genuinely turns faster than before the tap for ~2 frames (the drift's leftover
					// nose rate), so a ~0.1 deg look-ahead follow is correct, not a bounce.
					TestTrue(ChaseLabel + FString::Printf(TEXT("release follows %.4f deg outward beyond the pre-entry extremum within %.2f"), ChaseReleaseOutward, ChaseDriftTapReleaseTol), ChaseReleaseOutward <= ChaseDriftTapReleaseTol);
					TestTrue(ChaseLabel + FString::Printf(TEXT("ends centred at %.4f deg within %.2f"), ChaseEnd, ChaseDriftReversalTol), FMath::Abs(ChaseEnd) < ChaseDriftReversalTol);
				}
			}
		}
	});
}

#endif
