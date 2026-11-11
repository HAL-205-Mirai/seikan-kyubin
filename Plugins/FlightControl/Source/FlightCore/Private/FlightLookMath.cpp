#include "FlightLookMath.h"

#include "FlightCoreLimits.h"

namespace
{
	/** The return has arrived once the view is this close to centre (deg) and this slow (deg/s): it lands exactly. */
	constexpr double FreeLookSettledDeg = 1e-3;
	constexpr double FreeLookSettledRateDegS = 1e-2;

	/**
	 * One step of a critically damped spring toward 0 at Rate (1/s), exact for any Dt, so a long frame never overshoots
	 * from rest: X(t) = (X0 + (V0 + Rate X0) t) e^(-Rate t).
	 */
	template <typename TValue>
	void StepFreeLookReturn(TValue& X, TValue& V, double Rate, double Dt)
	{
		const double Decay = FMath::Exp(-Rate * Dt);
		const TValue Carry = V + X * Rate;
		X = (X + Carry * Dt) * Decay;
		V = (V - Carry * (Rate * Dt)) * Decay;
	}

	/**
	 * Q's rotation vector, deg: its axis times its angle, the angle within 180 so it points the shorter way home. Exact
	 * down to the smallest turn (FQuat::ToAxisAndAngle gives up on the axis below about 0.01 deg).
	 */
	FVector FreeLookRotationVectorDeg(const FQuat& Q)
	{
		const double Sign = Q.W < 0.0 ? -1.0 : 1.0;
		const FVector Vector(Q.X * Sign, Q.Y * Sign, Q.Z * Sign);
		const double HalfSine = Vector.Size();
		return HalfSine > 0.0 ? Vector * (FMath::RadiansToDegrees(2.0 * FMath::Atan2(HalfSine, Q.W * Sign)) / HalfSine) : FVector::ZeroVector;
	}

	/** The rotation a rotation vector in deg stands for. */
	FQuat FreeLookFromRotationVectorDeg(const FVector& RotationDeg)
	{
		const double AngleDeg = RotationDeg.Size();
		return AngleDeg > 0.0 ? FQuat(RotationDeg / AngleDeg, FMath::DegreesToRadians(AngleDeg)) : FQuat::Identity;
	}

	/**
	 * How fast the rotation vector goes from From's to To's over Dt > 0, deg/s: the rate the return's spring runs on.
	 * To's is read on From's side of 180, so a turn across it is not a jump.
	 */
	FVector FreeLookRotationVectorRateDegS(const FQuat& From, const FQuat& To, double Dt)
	{
		const FVector Start = FreeLookRotationVectorDeg(From);
		FVector End = FreeLookRotationVectorDeg(To);
		if ((End - Start).Size() > 180.0 && !End.IsZero())
		{
			End -= End.GetSafeNormal() * 360.0;
		}
		return (End - Start) / Dt;
	}

	/** The yaw and pitch a free look rotation reads as, deg (any roll the orbit has picked up is left out). */
	FVector2D FreeLookOffsetOf(const FQuat& Rotation)
	{
		const FRotator Angles = Rotation.Rotator();
		return FVector2D(Angles.Yaw, Angles.Pitch);
	}

	/** A limit of 180 is none: the angle wraps within (-180, 180]. */
	bool FreeLookWraps(double Limit)
	{
		return Limit >= 180.0;
	}

	/**
	 * One turntable angle turned by Delta (StickDelta of it from the stick) over Dt: held at Limit, or wrapped at a
	 * limit of 180. Rate becomes the stick's rate, which the return carries on from, deg/s (0 against the limit).
	 */
	void TurnFreeLookAngle(double& Angle, double& Rate, double Delta, double StickDelta, double Limit, double Dt)
	{
		const double Turned = Angle + Delta;
		Angle = FreeLookWraps(Limit) ? FRotator::NormalizeAxis(Turned) : FMath::Clamp(Turned, -Limit, Limit);
		const bool bAgainstLimit = !FreeLookWraps(Limit) && Angle != Turned;
		Rate = Dt > 0.0 && !bAgainstLimit ? StickDelta / Dt : 0.0;
	}

	/**
	 * A returning turntable angle never swings out past its limit: it stops at the limit, or where it was when a lowered
	 * limit left it outside. Inward it is free.
	 */
	void HoldFreeLookAngle(double Was, double& Angle, double& Rate, double Limit)
	{
		if (!FreeLookWraps(Limit) && FMath::Abs(Angle) > Limit && FMath::Abs(Angle) > FMath::Abs(Was))
		{
			Angle = FMath::Sign(Angle) * FMath::Max(Limit, FMath::Abs(Was));
			Rate = 0.0;
		}
	}

	/** The turntable limits, deg, within what the plugin allows. */
	FVector2D FreeLookLimits(const FFlightControlParams& C)
	{
		return FVector2D(FMath::Clamp<double>(C.FreeLookYawLimit, 0.0, FlightCoreLimits::MaxFreeLookYaw),
			FMath::Clamp<double>(C.FreeLookPitchLimit, 0.0, FlightCoreLimits::MaxFreeLookPitch));
	}

	void CentreFreeLook(FFlightFreeLook& Look)
	{
		Look.Rotation = FQuat::Identity;
		Look.Offset = FVector2D::ZeroVector;
		Look.RateDegS = FVector::ZeroVector;
	}

	/**
	 * A limit changed while flying (a tuning edit) switched the mode: the view keeps where it looks, and the rate, which
	 * means another thing in the other mode, starts again from 0. The turntable has no roll, so it stands the view
	 * upright.
	 */
	void SwitchFreeLookMode(FFlightFreeLook& Look, bool bOrbit)
	{
		Look.bOrbit = bOrbit;
		Look.RateDegS = FVector::ZeroVector;
		if (!bOrbit && !Look.Rotation.Equals(FQuat::Identity, 0.0))
		{
			const FVector Forward = Look.Rotation.GetForwardVector();
			Look.Offset = FVector2D(FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X)),
				FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Forward.Z, -1.0, 1.0))));
			Look.Rotation = FRotator(Look.Offset.Y, Look.Offset.X, 0.0).Quaternion();
		}
	}
}

namespace FlightLookMath
{
	bool IsStickLooking(const FVector2D& Stick, const FFlightControlParams& C)
	{
		return Stick.SizeSquared() > FMath::Square(C.StickLookEngageThreshold);
	}

	bool IsFreeOrbit(const FFlightControlParams& C)
	{
		return C.FreeLookYawLimit >= 180.f && C.FreeLookPitchLimit >= 180.f;
	}

	void UpdateFreeLook(FFlightFreeLook& Look, const FVector2D& MouseDelta, const FVector2D& Stick, bool bLooking, float Dt, const FFlightControlParams& C)
	{
		const bool bOrbit = IsFreeOrbit(C);
		if (bOrbit != Look.bOrbit)
		{
			SwitchFreeLookMode(Look, bOrbit);
		}
		if (bLooking)
		{
			// Both inputs report up as +Y (the input mapping flips the right stick's Y, which the engine reports as + down), so no sign flip here.
			const double PitchSign = C.bInvertFreeLookPitch ? -1.0 : 1.0;
			const double StickRight = Stick.X * C.FreeLookStickRate * Dt;
			const double StickUp = Stick.Y * C.FreeLookStickRate * Dt * PitchSign;
			const double Right = MouseDelta.X * C.FreeLookSensitivity + StickRight;
			const double Up = MouseDelta.Y * C.FreeLookSensitivity * PitchSign + StickUp;
			// The return carries on from the stick's own turn only: the mouse has already stopped the view where the hand
			// stopped, and one frame's mouse delta is no steady rate.
			if (bOrbit)
			{
				// The turn goes on from the one the view has, about its own up and right (#52): right always moves the
				// picture right, upside down and straight over the ship too.
				const FQuat Before = Look.Rotation;
				Look.Rotation = (Before * FRotator(Up, Right, 0.0).Quaternion()).GetNormalized();
				Look.Offset = FreeLookOffsetOf(Look.Rotation);
				// The spring runs on the rotation vector, so it carries that vector's own rate, not the view's angular
				// velocity: the two only agree along the rotation's own axis, and the difference would kink the release.
				const FQuat StickTurned = (Before * FRotator(StickUp, StickRight, 0.0).Quaternion()).GetNormalized();
				Look.RateDegS = Dt > 0.f ? FreeLookRotationVectorRateDegS(Before, StickTurned, Dt) : FVector::ZeroVector;
				return;
			}
			const FVector2D Limits = FreeLookLimits(C);
			Look.RateDegS = FVector::ZeroVector;
			TurnFreeLookAngle(Look.Offset.X, Look.RateDegS.X, Right, StickRight, Limits.X, Dt);
			TurnFreeLookAngle(Look.Offset.Y, Look.RateDegS.Y, Up, StickUp, Limits.Y, Dt);
			Look.Rotation = FRotator(Look.Offset.Y, Look.Offset.X, 0.0).Quaternion();
			return;
		}

		// Let go: back to centre on a critically damped spring, from the stick's own rate.
		if (Dt <= 0.f)
		{
			return;
		}
		const double ReturnRate = FMath::Max<double>(C.FreeLookReturnSpeed, 0.0);
		if (ReturnRate <= 0.0)
		{
			CentreFreeLook(Look);
			return;
		}
		if (bOrbit)
		{
			FVector RotationDeg = FreeLookRotationVectorDeg(Look.Rotation);
			FVector RateDegS = Look.RateDegS;
			StepFreeLookReturn(RotationDeg, RateDegS, ReturnRate, Dt);
			if (RotationDeg.Size() < FreeLookSettledDeg && RateDegS.Size() < FreeLookSettledRateDegS)
			{
				CentreFreeLook(Look);
				return;
			}
			Look.Rotation = FreeLookFromRotationVectorDeg(RotationDeg);
			Look.Offset = FreeLookOffsetOf(Look.Rotation);
			Look.RateDegS = RateDegS;
			return;
		}
		const FVector2D Limits = FreeLookLimits(C);
		const FVector2D Was(FRotator::NormalizeAxis(Look.Offset.X), FRotator::NormalizeAxis(Look.Offset.Y));
		FVector2D Angles = Was;
		FVector2D AngleRates(Look.RateDegS.X, Look.RateDegS.Y);
		StepFreeLookReturn(Angles, AngleRates, ReturnRate, Dt);
		HoldFreeLookAngle(Was.X, Angles.X, AngleRates.X, Limits.X);
		HoldFreeLookAngle(Was.Y, Angles.Y, AngleRates.Y, Limits.Y);
		if (Angles.Size() < FreeLookSettledDeg && AngleRates.Size() < FreeLookSettledRateDegS)
		{
			CentreFreeLook(Look);
			return;
		}
		Look.Offset = Angles;
		Look.Rotation = FRotator(Angles.Y, Angles.X, 0.0).Quaternion();
		Look.RateDegS = FVector(AngleRates.X, AngleRates.Y, 0.0);
	}

	FRotator ArmRotation(const FQuat& FreeLook, float MeshYawOffsetDeg)
	{
		return (FRotator(0.0, MeshYawOffsetDeg, 0.0).Quaternion() * FreeLook).Rotator();
	}

	double CameraRollShare(const FQuat& FreeLook)
	{
		return FreeLook.GetForwardVector().X;
	}

	float UpdateFOV(float CurrentFOV, bool bAfterburner, float Dt, const FFlightControlParams& C, TOptional<float> OverrideFOV)
	{
		const float Target = OverrideFOV.IsSet() ? OverrideFOV.GetValue() : C.BaseFOV + (bAfterburner ? C.AfterburnerFOVBonus : 0.f);
		return FMath::FInterpTo(CurrentFOV, FMath::Clamp(Target, FlightCoreLimits::MinCameraFOV, FlightCoreLimits::MaxCameraFOV), Dt, C.FOVInterpSpeed);
	}
}
