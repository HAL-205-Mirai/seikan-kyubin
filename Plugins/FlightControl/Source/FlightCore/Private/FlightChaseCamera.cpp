#include "FlightChaseCamera.h"

#include "FlightControlMath.h"
#include "FlightCoreLimits.h"
#include "FlightCoreMath.h"

namespace
{
	/** The boom's pitch stays this far short of vertical, so its yaw stays defined. */
	constexpr double MaxBoomPitchDeg = 89.0;

	/** A view this close to vertical (|Z| of the unit view) has no horizon to keep level against world up. */
	constexpr double MaxLevelViewZ = 0.999;

	/** The shake's rates, rad/s: the prototype's slow sines along the view's right and up, then its fast ones. */
	constexpr double ChaseShakeRightRate = 7.1;
	constexpr double ChaseShakeUpRate = 11.3;
	constexpr double ChaseBurnRightRate = 31.0;
	constexpr double ChaseBurnUpRate = 47.0;

	/** The share of the way an exponential ease covers in Dt at Rate (all of it at Rate 0). */
	double EaseAlpha(double Rate, double Dt)
	{
		return Rate > 0.0 ? 1.0 - FMath::Exp(-Rate * Dt) : 1.0;
	}

	/**
	 * One step after a target moving evenly from From to To over Dt > 0, at LagSpeed > 0. Damping > 0 has inertia: a spring
	 * to the target and a damper on the state's own velocity, x'' = w^2 (target - x) - 2 z w x', with z = Damping (at most
	 * 1) and w = 2 z LagSpeed, solved exactly so it does not depend on the frame rate. Either way a steady target leaves
	 * the state behind by its velocity / LagSpeed. Damping 0 is the plain exponential lag, velocity reported for a switch.
	 */
	void StepFollow(FVector& X, FVector& V, const FVector& From, const FVector& To, double LagSpeed, double Damping, double Dt)
	{
		if (Damping <= 0.0)
		{
			const FVector Last = X;
			X = FMath::Lerp(X, To, EaseAlpha(LagSpeed, Dt));
			V = (X - Last) / Dt;
			return;
		}
		const double Z = FMath::Min(Damping, 1.0);
		const double W = 2.0 * Z * LagSpeed;
		const double ZW = Z * W;
		const FVector TargetV = (To - From) / Dt;
		// Measured from where the state settles, the motion is a plain damped oscillation.
		const FVector Settled = TargetV / LagSpeed;
		const FVector D0 = X - From + Settled;
		const FVector DV0 = V - TargetV;
		const double DampedW = W * FMath::Sqrt(FMath::Max(1.0 - Z * Z, 0.0));
		const double Decay = FMath::Exp(-ZW * Dt);
		const double Cosine = FMath::Cos(DampedW * Dt);
		const double SineOverW = DampedW > UE_DOUBLE_KINDA_SMALL_NUMBER ? FMath::Sin(DampedW * Dt) / DampedW : Dt;
		X = To - Settled + (D0 * Cosine + (DV0 + D0 * ZW) * SineOverW) * Decay;
		V = TargetV + (DV0 * Cosine - (DV0 * ZW + D0 * (W * W)) * SineOverW) * Decay;
	}
}

void FFlightChaseCamera::Reset()
{
	bStarted = false;
}

FQuat FFlightChaseCamera::Update(const FVector& ShipCm, const FVector& Nose, const FQuat& FreeLook, double SpeedMs,
	float Dt, bool bSnap, const FFlightControlParams& C)
{
	// The lag and the look follow the ship's own boom; the free look comes last, as a turn of the whole camera about the
	// ship (#52). The player's hand moves the camera at once, on its sphere, so a fast swing never cuts in toward the
	// ship, and the view turns with it rather than being aimed again, so going over the top never flips it.
	const FRotator Boom = BoomRotation(Nose);
	const FVector Desired = BoomPoint(ShipCm, Boom, C);
	const float TiltTarget = FMath::Clamp(C.CameraSpeedTiltDeg, 0.f, FlightCoreLimits::MaxCameraSpeedTilt)
		* static_cast<float>(SpeedRatio(SpeedMs, C));
	const double LagSpeed = FMath::Max<double>(C.CameraLagSpeed, 0.0);
	if (Dt > 0.f)
	{
		ShakeSeconds += Dt;
	}
	const bool bSnapNow = !bStarted || bSnap;
	if (bSnapNow)
	{
		LocationCm = Desired;
		VelocityCmS = FVector::ZeroVector;
		PreviousBoomPointCm = Desired;
		TiltDeg = TiltTarget;
		bStarted = true;
	}
	else if (Dt > 0.f)
	{
		if (LagSpeed > 0.0)
		{
			// Blocked inertia drops the spring at once rather than easing its damping down: a smaller damping is a weaker
			// spring that swings further, not a gentler one. The plain lag keeps the velocity, so the spring takes over
			// smoothly when the block ends.
			const double Damping = bInertiaBlocked ? 0.0 : static_cast<double>(C.CameraPositionDamping);
			StepFollow(LocationCm, VelocityCmS, PreviousBoomPointCm, Desired, LagSpeed, Damping, Dt);
		}
		else
		{
			LocationCm = Desired;
			VelocityCmS = FVector::ZeroVector;
		}
		PreviousBoomPointCm = Desired;
		TiltDeg += (TiltTarget - TiltDeg) * static_cast<float>(EaseAlpha(FMath::Max<double>(C.CameraTiltInterpSpeed, 0.0), Dt));
	}

	// Aim from the lagged position, the horizon level against world up; a view straight up or down levels against the
	// boom's right instead. Then lift the view by the tilt.
	FVector View = ShipCm - LocationCm;
	if (View.IsNearlyZero())
	{
		View = Boom.Vector();
	}
	const FVector ToShip = View.GetSafeNormal();
	UpdateLook(ToShip, Dt, bSnapNow, C);
	// Leading is the trail mirrored across the line to the ship: as far ahead of the turn as the trail is behind it.
	const FVector Shown = C.bCameraLookLeads
		? (ToShip * (2.0 * (LookDirection | ToShip)) - LookDirection).GetSafeNormal()
		: LookDirection;
	const FVector ViewDir = Shown.IsZero() ? ToShip : Shown;
	const bool bLevelView = FMath::Abs(ViewDir.Z) < MaxLevelViewZ;
	const FQuat Look = bLevelView
		? FRotationMatrix::MakeFromXZ(ViewDir, FVector::UpVector).ToQuat()
		: FRotationMatrix::MakeFromXY(ViewDir, FRotationMatrix(Boom).GetUnitAxis(EAxis::Y)).ToQuat();
	// The free look turns in the frame of the lagged boom the view sees (#52): the heading the view itself has, not the
	// nose's (while the look trails a turn the two differ, and a pitch about any other right axis would tilt the
	// horizon), and its pitch with the camera's own look down at the ship taken off. So a left-right push turns about
	// the boom's up and the picture pans, climbing and diving too, the way the spring arm turns in the ship's frame;
	// flying level the frame is level. A view this close to vertical has no heading of its own, so it takes the boom's
	// frame. A dive steep enough to take the view past vertical (a MaxPitch above about 78, with the camera's height
	// angle and the look's lead) turns that heading round; the plugin's 70 stays clear.
	FRotator Frame = Boom;
	if (bLevelView)
	{
		const double DistanceCm = (LocationCm - ShipCm).Size();
		const double HeightCm = static_cast<double>(C.CameraHeight) * FlightCoreMath::CmPerMeter;
		const double LookDownDeg = DistanceCm > UE_KINDA_SMALL_NUMBER
			? FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(HeightCm / DistanceCm, -1.0, 1.0)))
			: 0.0;
		const double ViewPitchDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ViewDir.Z, -1.0, 1.0)));
		Frame = FRotator(FMath::Clamp(ViewPitchDeg + LookDownDeg, -MaxBoomPitchDeg, MaxBoomPitchDeg),
			FMath::RadiansToDegrees(FMath::Atan2(ViewDir.Y, ViewDir.X)), 0.0);
	}
	const FQuat Turn = FreeLookTurn(Frame, FreeLook);
	CameraLocationCm = ShipCm + Turn.RotateVector(LocationCm - ShipCm);
	return Turn * Look * FRotator(TiltDeg, 0.0, 0.0).Quaternion();
}

void FFlightChaseCamera::UpdateLook(const FVector& ToShip, float Dt, bool bSnapNow, const FFlightControlParams& C)
{
	const double LagSpeed = FMath::Max<double>(C.CameraLookLagSpeed, 0.0);
	const double MaxOffsetRad = FMath::DegreesToRadians(FMath::Max<double>(C.CameraLookMaxOffsetDeg, 0.0));
	const double ScaleTarget = bInertiaBlocked ? 0.0 : 1.0;
	if (bSnapNow || LagSpeed <= 0.0 || MaxOffsetRad <= 0.0)
	{
		LookOffsetScale = ScaleTarget;
		LookDirection = ToShip;
		LookVelocity = FVector::ZeroVector;
		PreviousToShip = ToShip;
		return;
	}
	if (Dt <= 0.f)
	{
		return;
	}

	// Blocking the inertia shrinks the limit rather than cutting it, so the view swings back onto the ship instead of
	// jumping there, and grows it again after.
	LookOffsetScale += (ScaleTarget - LookOffsetScale) * EaseAlpha(LagSpeed, Dt);
	const double LimitRad = MaxOffsetRad * LookOffsetScale;

	StepFollow(LookDirection, LookVelocity, PreviousToShip, ToShip, LagSpeed, C.CameraLookDamping, Dt);
	const FVector Unit = LookDirection.GetSafeNormal();
	LookDirection = Unit.IsZero() ? ToShip : Unit;

	// Past the limit the view rides the limit at the ship's own pace, with no speed built up to carry it further.
	const double Along = LookDirection | ToShip;
	if (Along < FMath::Cos(LimitRad))
	{
		const FVector Side = (LookDirection - ToShip * Along).GetSafeNormal();
		LookDirection = Side.IsZero() ? ToShip : (ToShip * FMath::Cos(LimitRad) + Side * FMath::Sin(LimitRad));
		LookVelocity = (ToShip - PreviousToShip) / Dt;
	}
	PreviousToShip = ToShip;
}

FRotator FFlightChaseCamera::BoomRotation(const FVector& Nose)
{
	const FRotator Level = Nose.Rotation();
	return FRotator(FMath::Clamp(Level.Pitch, -MaxBoomPitchDeg, MaxBoomPitchDeg), Level.Yaw, 0.0);
}

FQuat FFlightChaseCamera::FreeLookTurn(const FRotator& Frame, const FQuat& FreeLook)
{
	// Centred is no turn at all, exactly, so the centred camera is the one the free look never touched.
	if (FreeLook == FQuat::Identity)
	{
		return FQuat::Identity;
	}
	const FQuat FrameQuat = Frame.Quaternion();
	return FrameQuat * FreeLook * FrameQuat.Inverse();
}

FVector FFlightChaseCamera::BoomPoint(const FVector& ShipCm, const FRotator& Boom, const FFlightControlParams& C)
{
	const FRotationMatrix Frame(Boom);
	return ShipCm - Frame.GetUnitAxis(EAxis::X) * (FMath::Max<double>(C.ArmLength, 0.0) * FlightCoreMath::CmPerMeter)
		+ Frame.GetUnitAxis(EAxis::Z) * (static_cast<double>(C.CameraHeight) * FlightCoreMath::CmPerMeter);
}

double FFlightChaseCamera::SpeedRatio(double SpeedMs, const FFlightControlParams& C)
{
	const double Top = FlightControlMath::SpeedLimit(true, C);
	return Top > 0.0 ? FMath::Clamp(SpeedMs / Top, 0.0, 1.0) : 0.0;
}

double FFlightChaseCamera::BurnRatio(double SpeedMs, const FFlightControlParams& C)
{
	const double Cruise = FlightControlMath::SpeedLimit(false, C);
	const double Top = FlightControlMath::SpeedLimit(true, C);
	return Top > Cruise ? FMath::Clamp((SpeedMs - Cruise) / (Top - Cruise), 0.0, 1.0) : 0.0;
}

FVector FFlightChaseCamera::ShakeOffsetCm(double Seconds, double SpeedMs, const FFlightControlParams& C)
{
	const double Slow = FMath::Max<double>(C.CameraShakeAmplitude, 0.0) * FlightCoreMath::CmPerMeter * SpeedRatio(SpeedMs, C);
	const double Fast = FMath::Max<double>(C.CameraBurnShakeAmplitude, 0.0) * FlightCoreMath::CmPerMeter * BurnRatio(SpeedMs, C);
	return FVector(0.0,
		FMath::Sin(Seconds * ChaseShakeRightRate) * Slow + FMath::Sin(Seconds * ChaseBurnRightRate) * Fast,
		FMath::Sin(Seconds * ChaseShakeUpRate) * Slow + FMath::Sin(Seconds * ChaseBurnUpRate) * Fast);
}

float FFlightChaseCamera::TargetFOV(double SpeedMs, const FFlightControlParams& C, const TOptional<float>& OverrideFOV)
{
	const float Target = OverrideFOV.IsSet()
		? OverrideFOV.GetValue()
		: C.BaseFOV + FMath::Max(C.AfterburnerFOVBonus, 0.f) * static_cast<float>(SpeedRatio(SpeedMs, C));
	return FMath::Clamp(Target, FlightCoreLimits::MinCameraFOV, FlightCoreLimits::MaxCameraFOV);
}

float FFlightChaseCamera::UpdateFOV(float CurrentFOV, double SpeedMs, float Dt, const FFlightControlParams& C,
	const TOptional<float>& OverrideFOV)
{
	if (Dt <= 0.f)
	{
		return CurrentFOV;
	}
	const float Target = TargetFOV(SpeedMs, C, OverrideFOV);
	return CurrentFOV + (Target - CurrentFOV) * static_cast<float>(EaseAlpha(FMath::Max<double>(C.FOVInterpSpeed, 0.0), Dt));
}
