#include "Misc/AutomationTest.h"
#include "FlightChaseCamera.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "FlightDriftMode.h"
#include "FlightDriftState.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The chase camera's drift slide (CameraDriftSlideLagSec), flown by the real drift law: each flight carries the camera
 * under test and the same camera with the slide off side by side, so every difference between the two is the slide's.
 */
BEGIN_DEFINE_SPEC(FFlightChaseCameraDriftSlideSpec, "FlightControl.Core.FlightChaseCamera.DriftSlide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FFlightControlParams C;
	FQuat Q = FQuat::Identity;
	FVector W = FVector::ZeroVector;
	FVector V = FVector::ZeroVector;
	FVector P = FVector::ZeroVector;
	FFlightDriftState Drift;
	/** The camera with C's slide, and the one with the slide off. */
	FFlightChaseCamera SlideChase;
	FFlightChaseCamera PlainChase;

	/** The rebound the release may show, deg: none beyond rounding. */
	static constexpr double SlideReboundTol = 0.05;

	/** One step of both cameras. */
	struct FSlideSample
	{
		/** The ship's horizontal angle from the view's centre, deg (+ = right of centre), with and without the slide. */
		double Offset = 0.0;
		double PlainOffset = 0.0;
		/** The slide and where it eases toward this step, cm along the nose's level right. */
		double SlideCm = 0.0;
		double SlideTargetCm = 0.0;
		/** The ship's speed, m/s, and the horizontal slip from the path to the nose, deg (+ = nose right of the path). */
		double SpeedMs = 0.0;
		double SlipDeg = 0.0;
		/** Both cameras return the same view and keep the same lagged location. */
		bool bSameView = true;
		bool bSameLocation = true;
		/** The slide camera's location is the plain one moved by the slide along the nose's level right. */
		bool bMovedBySlide = true;
	};

	/** One leg of a flight: the stick and the drift button held for Seconds, at full thrust. */
	struct FSlideLeg
	{
		float Turn = 0.f;
		bool bHandbrake = false;
		double Seconds = 0.0;
	};

	/** The game's drift speeds and chase camera (SKKBShipTuning.cpp), with its slide. */
	static FFlightControlParams SlideGameParams()
	{
		FFlightControlParams Out;
		Out.TopSpeed = 60.f; Out.AfterburnerMultiplier = 100.f / 60.f;
		Out.DriftMinSpeed = 8.f; Out.DriftHoldSpeed = 30.f; Out.DriftMaxSpeed = 40.f;
		Out.DriftBoostAccel = 180.f; Out.DriftBoostSpeed = 120.f;
		Out.bChaseCamera = true; Out.ArmLength = 11.f; Out.CameraHeight = 2.75f; Out.bCameraFollowInShipFrame = true;
		Out.CameraLagSpeed = 10.f; Out.CameraPositionDamping = 1.f;
		Out.CameraLookLagSpeed = 10.f; Out.CameraLookDamping = 1.f; Out.CameraLookMaxOffsetDeg = 12.f; Out.bCameraLookLeads = true;
		Out.CameraLookAheadSec = 0.10f; Out.CameraLookAheadBuildRate = 6.f; Out.CameraLookAheadReleaseRate = 12.f;
		Out.bCameraLookAheadFromVelocity = false; Out.bCameraLookAheadSlowerHeading = true;
		Out.CameraDriftSlideLagSec = 0.03f;
		return Out;
	}

	static double SlideScreenDeg(const FVector& ShipCm, const FFlightChaseCamera& Camera, const FQuat& View)
	{
		const FVector ToShip = (ShipCm - Camera.CameraLocationCm).GetSafeNormal();
		return FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToShip | View.GetRightVector(), -1.0, 1.0)));
	}

	/** The slide's speed cap, cm/s: the drift's top speed, the larger of DriftHoldSpeed and DriftMaxSpeed. */
	static double DriftSlideCapCmS(const FFlightControlParams& C)
	{
		return FMath::Max<double>(FMath::Max(C.DriftHoldSpeed, C.DriftMaxSpeed), 0.0) * FlightCoreMath::CmPerMeter;
	}

	/** One step: the drift law, then both cameras with the stepped drift's arc as the ship's arm sets it. */
	FSlideSample SlideStep(bool bHandbrake, float Turn, float Dt, bool bSnap)
	{
		FFlightCommand Command;
		Command.bAutoLevel = true;
		Command.bHandbrake = bHandbrake;
		Command.Turn = Turn;
		Command.Thrust = 1.f;
		const FVector Accel = FlightControlMath::LinearAccelWorld(Drift, Q, V * FlightCoreMath::CmPerMeter, Command, false, C, Dt);
		const FVector Alpha = FlightControlMath::AngularAccelWorld(Q, W, Command, C, Drift, V);
		W += Alpha * Dt;
		Q = FlightCoreMath::IntegrateRotation(Q, W, Dt);
		V += Accel / FlightCoreMath::CmPerMeter * Dt;
		P += V * FlightCoreMath::CmPerMeter * Dt;
		const double SlideArc = FlightDriftMode::TargetArcRateDeg(Drift, Turn, C);
		const int32 SlideSide = FlightDriftMode::HealthyDriftSide(Drift);
		FFlightControlParams Plain = C;
		Plain.CameraDriftSlideLagSec = 0.f;
		const FVector SlideNose = Q.GetForwardVector();
		const FVector SlideVelocityCmS = V * FlightCoreMath::CmPerMeter;
		SlideChase.ShipVelocityCmS = SlideVelocityCmS;
		PlainChase.ShipVelocityCmS = SlideVelocityCmS;
		SlideChase.DriftArcRateDegS = SlideArc;
		PlainChase.DriftArcRateDegS = SlideArc;
		SlideChase.DriftSide = SlideSide;
		PlainChase.DriftSide = SlideSide;
		const FQuat SlideView = SlideChase.Update(P, SlideNose, FQuat::Identity, V.Size(), Dt, bSnap, C);
		const FQuat PlainView = PlainChase.Update(P, SlideNose, FQuat::Identity, V.Size(), Dt, bSnap, Plain);
		const FVector SlideAxis = (FVector::UpVector ^ SlideNose).GetSafeNormal();
		const double SlideCapCmS = DriftSlideCapCmS(C);
		FSlideSample Out;
		Out.Offset = SlideScreenDeg(P, SlideChase, SlideView);
		Out.PlainOffset = SlideScreenDeg(P, PlainChase, PlainView);
		Out.SlideCm = SlideChase.DriftSlideOffsetCm;
		Out.SlideTargetCm = SlideSide != 0 && !SlideAxis.IsZero()
			? -(SlideVelocityCmS.GetSafeNormal() | SlideAxis) * FMath::Min(SlideVelocityCmS.Size(), SlideCapCmS)
				* FMath::Max<double>(C.CameraDriftSlideLagSec, 0.0) : 0.0;
		Out.bSameView = SlideView.Equals(PlainView, 1e-9);
		Out.bSameLocation = SlideChase.LocationCm.Equals(PlainChase.LocationCm, 1e-6);
		Out.bMovedBySlide = SlideChase.CameraLocationCm.Equals(PlainChase.CameraLocationCm + SlideAxis * SlideChase.DriftSlideOffsetCm, 1e-3);
		Out.SpeedMs = V.Size();
		Out.SlipDeg = FlightDriftMode::SignedSlipDeg(SlideVelocityCmS, SlideNose);
		return Out;
	}

	/** Flies the legs in order from straight flight at StartSpeedMs (the top speed at or under 0), snapped first; the samples of each leg. */
	TArray<TArray<FSlideSample>> FlySlideLegs(const TArray<FSlideLeg>& SlideLegs, float Dt, double StartSpeedMs = -1.0)
	{
		Q = FQuat::Identity; W = FVector::ZeroVector;
		V = FVector(StartSpeedMs > 0.0 ? StartSpeedMs : static_cast<double>(C.TopSpeed), 0.0, 0.0);
		P = FVector::ZeroVector;
		Drift = FFlightDriftState(); SlideChase = FFlightChaseCamera(); PlainChase = FFlightChaseCamera();
		SlideStep(false, 0.f, Dt, true);
		TArray<TArray<FSlideSample>> SlideTraces;
		SlideTraces.SetNum(SlideLegs.Num());
		for (int32 SlideLegIndex = 0; SlideLegIndex < SlideLegs.Num(); ++SlideLegIndex)
		{
			const FSlideLeg& SlideLeg = SlideLegs[SlideLegIndex];
			const int32 SlideSteps = FMath::RoundToInt(SlideLeg.Seconds / Dt);
			for (int32 SlideStepIndex = 0; SlideStepIndex < SlideSteps; ++SlideStepIndex)
			{
				SlideTraces[SlideLegIndex].Add(SlideStep(SlideLeg.bHandbrake, SlideLeg.Turn, Dt, false));
			}
		}
		return SlideTraces;
	}

	/** Straight, a full-stick turn, a drift held with the stick still over, then released with the stick at ReleaseTurn. */
	static TArray<FSlideLeg> MidTurnDriftLegs(float Mirror, float ReleaseTurn)
	{
		return {
			FSlideLeg{ 0.f, false, 0.5 },
			FSlideLeg{ Mirror, false, 1.0 },
			FSlideLeg{ Mirror, true, 2.0 },
			FSlideLeg{ ReleaseTurn, false, 1.5 },
		};
	}

	/** The largest move back against Sign (+1: the offset should rise; -1: fall) from the running extremum, from Before. */
	static double SlideReversal(const TArray<FSlideSample>& SlideSamples, double Before, double Sign)
	{
		double Furthest = Before;
		double Reversal = 0.0;
		for (const FSlideSample& Sample : SlideSamples)
		{
			Furthest = Sign > 0.0 ? FMath::Max(Furthest, Sample.Offset) : FMath::Min(Furthest, Sample.Offset);
			Reversal = FMath::Max(Reversal, (Furthest - Sample.Offset) * Sign);
		}
		return Reversal;
	}

	static FString SlideLabel(float Mirror, float Dt)
	{
		return FString::Printf(TEXT("%s, %.0f Hz: "), Mirror > 0.f ? TEXT("right") : TEXT("left"), 1.f / Dt);
	}
END_DEFINE_SPEC(FFlightChaseCameraDriftSlideSpec)

void FFlightChaseCameraDriftSlideSpec::Define()
{
	BeforeEach([this]() { C = SlideGameParams(); });

	It("moves only the camera: the view, the lag and a turn stay as they are without the slide", [this]()
	{
		for (const float Mirror : { 1.f, -1.f })
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				const FString Label = SlideLabel(Mirror, Dt);
				const TArray<TArray<FSlideSample>> Traces = FlySlideLegs(MidTurnDriftLegs(Mirror, 0.f), Dt);
				bool bSameView = true, bSameLocation = true, bMovedBySlide = true, bTurnUntouched = true;
				for (int32 LegIndex = 0; LegIndex < Traces.Num(); ++LegIndex)
				{
					for (const FSlideSample& Sample : Traces[LegIndex])
					{
						bSameView &= Sample.bSameView;
						bSameLocation &= Sample.bSameLocation;
						bMovedBySlide &= Sample.bMovedBySlide;
						// Before the drift: straight flight and the turn.
						if (LegIndex < 2) bTurnUntouched &= Sample.SlideCm == 0.0 && Sample.Offset == Sample.PlainOffset;
					}
				}
				TestTrue(Label + TEXT("the view is the same as without the slide at every step"), bSameView);
				TestTrue(Label + TEXT("the lagged location is the same as without the slide at every step"), bSameLocation);
				TestTrue(Label + TEXT("the camera is the plain one moved by the slide along the nose's level right"), bMovedBySlide);
				TestTrue(Label + TEXT("straight flight and a full-stick turn show no slide"), bTurnUntouched);
			}
		}
	});

	It("slides the camera into the drift's turn by the sideways speed times CameraDriftSlideLagSec, the ship further out", [this]()
	{
		for (const float Mirror : { 1.f, -1.f })
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				const FString Label = SlideLabel(Mirror, Dt);
				const TArray<TArray<FSlideSample>> Traces = FlySlideLegs(MidTurnDriftLegs(Mirror, 0.f), Dt);
				const FSlideSample& Held = Traces[2].Last();
				const double Gain = (Held.PlainOffset - Held.Offset) * Mirror;
				AddInfo(Label + FString::Printf(TEXT("held drift: slide %.2f cm toward %.2f cm, offset %.3f deg against %.3f deg without it"),
					Held.SlideCm, Held.SlideTargetCm, Held.Offset, Held.PlainOffset));
				// The ship slides out of the turn, so the camera moves toward its inside: right in a right drift.
				TestTrue(Label + FString::Printf(TEXT("the camera moves toward the turn's inside (%.2f cm)"), Held.SlideCm), Held.SlideCm * Mirror > 0.0);
				TestTrue(Label + FString::Printf(TEXT("the slide %.2f cm holds within 2%% of the sideways speed x 0.03 s (%.2f cm)"), Held.SlideCm, Held.SlideTargetCm),
					FMath::Abs(Held.SlideCm - Held.SlideTargetCm) <= 0.02 * FMath::Abs(Held.SlideTargetCm));
				TestTrue(Label + FString::Printf(TEXT("the ship sits %.3f deg further out than without the slide (at least 2.5)"), Gain), Gain >= 2.5);
			}
		}
	});

	It("grows outward from the preceding turn on a drift's entry without moving back", [this]()
	{
		for (const float Mirror : { 1.f, -1.f })
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				const FString Label = SlideLabel(Mirror, Dt);
				const TArray<TArray<FSlideSample>> Traces = FlySlideLegs(MidTurnDriftLegs(Mirror, 0.f), Dt);
				const double Sign = -static_cast<double>(Mirror);
				const double Growth = (Traces[2].Last().Offset - Traces[1].Last().Offset) * Sign;
				const double Reversal = SlideReversal(Traces[2], Traces[1].Last().Offset, Sign);
				AddInfo(Label + FString::Printf(TEXT("entry %.3f -> %.3f deg (grows %.4f outward), moves back %.4f deg"),
					Traces[1].Last().Offset, Traces[2].Last().Offset, Growth, Reversal));
				TestTrue(Label + FString::Printf(TEXT("entry grows %.4f deg outward from the turn's offset"), Growth), Growth > 0.05);
				TestTrue(Label + FString::Printf(TEXT("entry moves back %.4f deg, within 0.05"), Reversal), Reversal <= 0.05);
			}
		}
	});

	It("caps an over-cap drift's slide at the drift's top speed without moving back on entry", [this]()
	{
		for (const float Mirror : { 1.f, -1.f })
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const double StartSpeedMs : { static_cast<double>(C.DriftBoostSpeed), 250.0 })
				{
					const FString Label = SlideLabel(Mirror, Dt) + FString::Printf(TEXT("%.0f m/s: "), StartSpeedMs);
					const TArray<TArray<FSlideSample>> Traces = FlySlideLegs({ FSlideLeg{ Mirror, true, 2.0 } }, Dt, StartSpeedMs);
					const double Sign = -static_cast<double>(Mirror);
					const double DriftAngleDeg = FMath::Clamp(C.DriftAngleDeg, 5.f, 60.f);
					// The slide eases at CameraLagSpeed from the snap's zero toward each step's capped target.
					const double SlideKeep = 1.0 - FMath::Exp(-FMath::Max<double>(C.CameraLagSpeed, 0.0) * static_cast<double>(Dt));
					double PeakSlideCm = 0.0;
					double DriftExpectedSlideCm = 0.0;
					double DriftWorstErrorCm = 0.0;
					bool DriftSlideSign = true;
					int32 DriftWindowSteps = 0;
					double DriftWindowMinSpeedMs = 0.0;
					double DriftWindowMinSlipDeg = 0.0;
					double DriftWindowMinShare = 1.0;
					for (const FSlideSample& Sample : Traces[0])
					{
						PeakSlideCm = FMath::Max(PeakSlideCm, FMath::Abs(Sample.SlideCm));
						DriftExpectedSlideCm += (Sample.SlideTargetCm - DriftExpectedSlideCm) * SlideKeep;
						DriftWorstErrorCm = FMath::Max(DriftWorstErrorCm, FMath::Abs(Sample.SlideCm - DriftExpectedSlideCm));
						if (Sample.SlideTargetCm != 0.0 && Sample.SlideCm * Sample.SlideTargetCm <= 0.0)
						{
							DriftSlideSign = false;
						}
						// The over-cap window: the speed is still above DriftMaxSpeed and the slip has formed (within
						// 0.5 deg of DriftAngleDeg). The slide finishes forming in DriftSwitchSeconds (0.7 s), long before the
						// speed falls to the cap (measured: 80 m/s at 120 m/s entry and 210 m/s at 250 m/s after 2 s).
						if (Sample.SpeedMs > C.DriftMaxSpeed && FMath::Abs(Sample.SlipDeg) >= DriftAngleDeg - 0.5)
						{
							++DriftWindowSteps;
							DriftWindowMinSpeedMs = DriftWindowSteps == 1 ? Sample.SpeedMs : FMath::Min(DriftWindowMinSpeedMs, Sample.SpeedMs);
							DriftWindowMinSlipDeg = DriftWindowSteps == 1 ? FMath::Abs(Sample.SlipDeg) : FMath::Min(DriftWindowMinSlipDeg, FMath::Abs(Sample.SlipDeg));
							DriftWindowMinShare = FMath::Min(DriftWindowMinShare, FMath::Abs(Sample.SlideCm) / FMath::Abs(Sample.SlideTargetCm));
						}
					}
					const double CapCm = static_cast<double>(C.CameraDriftSlideLagSec) * DriftSlideCapCmS(C)
						* FMath::Sin(FMath::DegreesToRadians(DriftAngleDeg));
					const double Reversal = SlideReversal(Traces[0], 0.0, Sign);
					AddInfo(Label + FString::Printf(TEXT("peak slide %.2f cm (cap %.2f cm), entry %.3f -> %.3f deg, moves back %.4f deg; eased target worst error %.6f cm; over-cap window %d steps (min speed %.1f m/s, min slip %.2f deg, slide/target >= %.3f)"),
						PeakSlideCm, CapCm, 0.0, Traces[0].Last().Offset, Reversal, DriftWorstErrorCm, DriftWindowSteps, DriftWindowMinSpeedMs, DriftWindowMinSlipDeg, DriftWindowMinShare));
					// The entry's slip overshoots DriftAngleDeg by about 0.07 deg (0.2% of the sideways share), hence the
					// 1% allowance on the cap.
					TestTrue(Label + FString::Printf(TEXT("peak slide %.2f cm stays within the cap %.2f cm (+1%%)"), PeakSlideCm, CapCm), PeakSlideCm <= CapCm * 1.01);
					TestTrue(Label + FString::Printf(TEXT("entry moves back %.4f deg, within 0.05"), Reversal), Reversal <= 0.05);
					TestTrue(Label + FString::Printf(TEXT("every step follows the eased capped target (worst error %.6f cm)"), DriftWorstErrorCm),
						DriftWorstErrorCm <= 1e-4);
					TestTrue(Label + TEXT("the slide has the drift's sign at every step"), DriftSlideSign);
					TestTrue(Label + FString::Printf(TEXT("the over-cap window is not empty (%d steps)"), DriftWindowSteps), DriftWindowSteps > 0);
					TestTrue(Label + FString::Printf(TEXT("over the window (speed >= %.1f m/s, slip >= %.2f deg) the slide stays within 5%% of the capped target (min share %.3f)"),
						DriftWindowMinSpeedMs, DriftWindowMinSlipDeg, DriftWindowMinShare), DriftWindowMinShare >= 0.95);
				}
			}
		}
	});

	It("eases the slide out on release at CameraLagSpeed, centred or still turning, without a rebound", [this]()
	{
		for (const float Mirror : { 1.f, -1.f })
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				for (const float ReleaseShare : { 0.f, 1.f })
				{
					const FString Label = SlideLabel(Mirror, Dt) + FString::Printf(TEXT("release stick %.0f: "), ReleaseShare);
					const TArray<TArray<FSlideSample>> Traces = FlySlideLegs(MidTurnDriftLegs(Mirror, Mirror * ReleaseShare), Dt);
					const FSlideSample& Held = Traces[2].Last();
					const FSlideSample& FirstRelease = Traces[3][0];
					const FSlideSample& End = Traces[3].Last();
					const double Rebound = SlideReversal(Traces[3], Held.Offset, static_cast<double>(Mirror));
					const double ReleaseKeep = FMath::Exp(-C.CameraLagSpeed * static_cast<double>(Dt));
					AddInfo(Label + FString::Printf(TEXT("release %.3f -> %.3f deg, rebound %.4f deg; slide %.2f -> %.2f cm (eases by %.6f, expected %.6f), left %.4f cm, ends %.3f deg (plain %.3f)"),
						Held.Offset, End.Offset, Rebound, Held.SlideCm, FirstRelease.SlideCm,
						FirstRelease.SlideCm / Held.SlideCm, ReleaseKeep, End.SlideCm, End.Offset, End.PlainOffset));
					TestTrue(Label + FString::Printf(TEXT("the slide is held non-zero at the release (%.2f cm)"), Held.SlideCm), Held.SlideCm * Mirror > 0.0);
					TestEqual(Label + FString::Printf(TEXT("the first release step eases by exp(-CameraLagSpeed x Dt) (%.4f cm)"), FirstRelease.SlideCm),
						FirstRelease.SlideCm, Held.SlideCm * ReleaseKeep, 1e-4);
					TestTrue(Label + FString::Printf(TEXT("release rebounds %.4f deg within %.2f"), Rebound, SlideReboundTol), Rebound <= SlideReboundTol);
					TestTrue(Label + FString::Printf(TEXT("the slide is gone 1.5 s after the release (%.4f cm)"), End.SlideCm), FMath::Abs(End.SlideCm) < 0.01);
					if (ReleaseShare == 0.f)
					{
						TestTrue(Label + FString::Printf(TEXT("a centred release ends centred at %.4f deg"), End.Offset), FMath::Abs(End.Offset) < 0.05);
					}
					else
					{
						const double PlainLastStep = End.PlainOffset - Traces[3][Traces[3].Num() - 2].PlainOffset;
						TestTrue(Label + FString::Printf(TEXT("the plain camera settles into a turn (%.3f deg)"), End.PlainOffset), FMath::Abs(End.PlainOffset) > 3.0);
						TestEqual(Label + FString::Printf(TEXT("a held-stick release ends at the plain camera's settled offset (%.3f deg)"), End.Offset),
							End.Offset, End.PlainOffset, 0.01);
						TestTrue(Label + FString::Printf(TEXT("the plain camera's turn offset has settled (%.4f deg over the last step)"), PlainLastStep),
							FMath::Abs(PlainLastStep) < 0.001);
					}
				}
			}
		}
	});

	It("keeps the slide while the drift is healthy and its arc rate is 0", [this]()
	{
		C.DriftArcRateNeutral = 0.f;
		for (const float Mirror : { 1.f, -1.f })
		{
			for (const float Dt : { 1.f / 30.f, 1.f / 60.f, 1.f / 144.f })
			{
				const FString Label = SlideLabel(Mirror, Dt);
				// Straight, a turn, a full-stick drift entry, then the drift held with the stick centred: the neutral arc
				// rate is 0, so the step's arc is 0 while the ship still drifts and slides.
				const TArray<FSlideLeg> Legs = {
					FSlideLeg{ 0.f, false, 0.5 },
					FSlideLeg{ Mirror, false, 1.0 },
					FSlideLeg{ Mirror, true, 0.6 },
					FSlideLeg{ 0.f, true, 1.0 },
				};
				const TArray<TArray<FSlideSample>> Traces = FlySlideLegs(Legs, Dt);
				const FSlideSample& End = Traces[3].Last();
				const double ArcAtEnd = FlightDriftMode::TargetArcRateDeg(Drift, 0.f, C);
				const FVector SlideAxis = (FVector::UpVector ^ Q.GetForwardVector()).GetSafeNormal();
				const double SlideCapCmS = DriftSlideCapCmS(C);
				const double SlideTargetCm = -(V.GetSafeNormal() | SlideAxis)
					* FMath::Min(V.Size() * FlightCoreMath::CmPerMeter, SlideCapCmS)
					* FMath::Max<double>(C.CameraDriftSlideLagSec, 0.0);
				AddInfo(Label + FString::Printf(TEXT("centred drift: direction %d, arc %.1f deg/s, slide %.2f cm toward %.2f cm"),
					Drift.Direction, ArcAtEnd, End.SlideCm, SlideTargetCm));
				TestEqual(Label + TEXT("still in the drift"), Drift.Direction, static_cast<int32>(Mirror));
				TestEqual(Label + TEXT("the drift is healthy"), FlightDriftMode::HealthyDriftSide(Drift), static_cast<int32>(Mirror));
				TestEqual(Label + TEXT("the centred drift's arc rate is 0"), ArcAtEnd, 0.0, 1e-9);
				TestTrue(Label + FString::Printf(TEXT("the slide stays at the sideways speed x lag: %.2f cm toward %.2f cm"), End.SlideCm, SlideTargetCm),
					End.SlideCm * Mirror > 0.0 && FMath::Abs(End.SlideCm) >= 0.9 * FMath::Abs(SlideTargetCm));
			}
		}
	});

	It("shows no slide at CameraDriftSlideLagSec 0", [this]()
	{
		C.CameraDriftSlideLagSec = 0.f;
		const TArray<TArray<FSlideSample>> Traces = FlySlideLegs(MidTurnDriftLegs(1.f, 0.f), 1.f / 60.f);
		bool bNone = true;
		for (const TArray<FSlideSample>& Leg : Traces)
		{
			for (const FSlideSample& Sample : Leg) bNone &= Sample.SlideCm == 0.0 && Sample.Offset == Sample.PlainOffset;
		}
		TestTrue(TEXT("no slide and the same offset at every step"), bNone);
	});

	It("snaps onto the slide, eases at CameraLagSpeed and eases out outside a drift or with the inertia blocked", [this]()
	{
		// The ship at rest at the origin, nose +X, reported moving 30 m/s forward and 20 m/s to its left: 36 m/s, under
		// DriftMaxSpeed 40, so the slide's target is -(-2000 cm/s) x 0.03 s, about +60 cm, to the right (the float 0.03
		// is a hair under).
		const double SlideUnitTarget = 2000.0 * static_cast<double>(C.CameraDriftSlideLagSec);
		FFlightChaseCamera SlideCamera;
		SlideCamera.ShipVelocityCmS = FVector(3000.0, -2000.0, 0.0);
		SlideCamera.DriftSide = 1;
		SlideCamera.DriftArcRateDegS = 35.0;
		const float Dt = 1.f / 60.f;
		const double SlideKeep = FMath::Exp(-10.0 * Dt);
		// The ease's exponential rounds a little differently here than in the camera's own unit, about 1e-8 a step.
		const double SlideTol = 1e-5;
		SlideCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 40.0, Dt, true, C);
		TestEqual(TEXT("a snap sets the slide at once"), SlideCamera.DriftSlideOffsetCm, SlideUnitTarget, 1e-9);
		TestTrue(TEXT("the camera is moved the slide right of its lagged location"),
			(SlideCamera.CameraLocationCm - SlideCamera.LocationCm).Equals(FVector(0.0, SlideUnitTarget, 0.0), 1e-6));

		SlideCamera.bInertiaBlocked = true;
		SlideCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 40.0, Dt, false, C);
		TestEqual(TEXT("blocked inertia eases it toward 0 at CameraLagSpeed"), SlideCamera.DriftSlideOffsetCm, SlideUnitTarget * SlideKeep, SlideTol);

		SlideCamera.bInertiaBlocked = false;
		SlideCamera.DriftSide = 0;
		SlideCamera.DriftArcRateDegS = 0.0;
		SlideCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 40.0, Dt, false, C);
		TestEqual(TEXT("outside a drift it eases toward 0 at CameraLagSpeed"), SlideCamera.DriftSlideOffsetCm, SlideUnitTarget * SlideKeep * SlideKeep, SlideTol);

		// Back in a drift on the other side, with the arc rate 0: the side opens the gate, not the arc.
		SlideCamera.DriftSide = -1;
		const double SlideBefore = SlideCamera.DriftSlideOffsetCm;
		SlideCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 40.0, Dt, false, C);
		TestEqual(TEXT("back in a drift (either side) it eases toward the target again"), SlideCamera.DriftSlideOffsetCm, SlideUnitTarget + (SlideBefore - SlideUnitTarget) * SlideKeep, SlideTol);

		const double SlideHeld = SlideCamera.DriftSlideOffsetCm;
		SlideCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 40.0, 0.f, false, C);
		TestEqual(TEXT("a zero step moves nothing"), SlideCamera.DriftSlideOffsetCm, SlideHeld, 1e-9);

		// Over the cap the velocity's unit sideways share is scaled by DriftMaxSpeed: at 30 m/s forward and 60 m/s
		// to the left (67 m/s), the target is -(-6000 / |V|) x 4000 cm/s x 0.03 s, not -(-6000) x 0.03 s.
		FFlightChaseCamera FastCamera;
		const FVector FastVelocity(3000.0, -6000.0, 0.0);
		FastCamera.ShipVelocityCmS = FastVelocity;
		FastCamera.DriftSide = 1;
		FastCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 67.1, Dt, true, C);
		const double FastTargetCm = (6000.0 / FastVelocity.Size()) * DriftSlideCapCmS(C)
			* static_cast<double>(C.CameraDriftSlideLagSec);
		TestEqual(TEXT("an over-cap velocity is capped at the drift's top speed"), FastCamera.DriftSlideOffsetCm, FastTargetCm, 1e-6);
		TestTrue(TEXT("the cap makes the slide smaller than the uncapped sideways speed"), FastTargetCm < 6000.0 * static_cast<double>(C.CameraDriftSlideLagSec));

		// The drift's own speed is Lerp(DriftHoldSpeed, DriftMaxSpeed, thrust), so the cap is the larger of the two: with
		// Hold 50 and Max 40 a 45 m/s velocity is under the cap and slides by its full 45 m/s, not the 40 m/s DriftMaxSpeed
		// alone would allow.
		FFlightControlParams DriftHoldAboveMax = C;
		DriftHoldAboveMax.DriftHoldSpeed = 50.f;
		DriftHoldAboveMax.DriftMaxSpeed = 40.f;
		const FVector DriftHoldVelocity(2700.0, -3600.0, 0.0);
		const double DriftHoldSideways = 3600.0 / DriftHoldVelocity.Size();
		FFlightChaseCamera DriftHoldCamera;
		DriftHoldCamera.ShipVelocityCmS = DriftHoldVelocity;
		DriftHoldCamera.DriftSide = 1;
		DriftHoldCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 45.0, Dt, true, DriftHoldAboveMax);
		const double DriftHoldTargetCm = DriftHoldSideways * FMath::Min(DriftHoldVelocity.Size(), DriftSlideCapCmS(DriftHoldAboveMax))
			* static_cast<double>(DriftHoldAboveMax.CameraDriftSlideLagSec);
		const double DriftMaxOnlyTargetCm = DriftHoldSideways * FMath::Max<double>(C.DriftMaxSpeed, 0.0)
			* FlightCoreMath::CmPerMeter * static_cast<double>(DriftHoldAboveMax.CameraDriftSlideLagSec);
		TestEqual(TEXT("with DriftHoldSpeed above DriftMaxSpeed the slide cap is DriftHoldSpeed"), DriftHoldCamera.DriftSlideOffsetCm, DriftHoldTargetCm, 1e-6);
		TestTrue(TEXT("the 45 m/s slide is not cut to the 40 m/s DriftMaxSpeed alone would cap it at"),
			DriftHoldCamera.DriftSlideOffsetCm > DriftMaxOnlyTargetCm + 1.0);

		// Above both speeds the cap is still the larger, 50 m/s, not 40.
		FFlightChaseCamera DriftHoldOverCamera;
		DriftHoldOverCamera.ShipVelocityCmS = FVector(0.0, -6000.0, 0.0);
		DriftHoldOverCamera.DriftSide = 1;
		DriftHoldOverCamera.Update(FVector::ZeroVector, FVector::ForwardVector, FQuat::Identity, 60.0, Dt, true, DriftHoldAboveMax);
		const double DriftHoldOverTargetCm = DriftSlideCapCmS(DriftHoldAboveMax) * static_cast<double>(DriftHoldAboveMax.CameraDriftSlideLagSec);
		TestEqual(TEXT("above both speeds the slide is capped at the larger, DriftHoldSpeed"), DriftHoldOverCamera.DriftSlideOffsetCm, DriftHoldOverTargetCm, 1e-6);
	});
}

#endif
