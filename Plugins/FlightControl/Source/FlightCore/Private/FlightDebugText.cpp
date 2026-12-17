#include "FlightDebugText.h"

#include "FlightContact.h"
#include "FlightCoreMath.h"

namespace
{
	/** m/s to km/h, for the speed line. */
	constexpr float MsToKmh = 3.6f;

	const TCHAR* OnOff(bool bValue)
	{
		return bValue ? TEXT("on") : TEXT("off");
	}

	const TCHAR* YesNo(bool bValue)
	{
		return bValue ? TEXT("yes") : TEXT("no");
	}

	/** The last impact's colour: by severity with an impact, silver without one. */
	FColor ImpactColor(const FFlightTelemetry& T, const FFlightBodyParams& P)
	{
		if (!T.bHasImpact)
		{
			return FColor::Silver;
		}
		const EFlightImpactSeverity Severity = FlightContact::ClassifyImpact(T.LastImpactMs, P);
		return Severity == EFlightImpactSeverity::Danger ? FColor::Red
			: Severity == EFlightImpactSeverity::Warn ? FColor::Yellow
			: FColor::Green;
	}
}

namespace FlightDebugText
{
	FString Bar(float Fraction)
	{
		constexpr int32 Cells = 10;
		const int32 Filled = FMath::RoundToInt(FMath::Clamp(Fraction, 0.f, 1.f) * Cells);
		FString Result;
		for (int32 Cell = 0; Cell < Cells; ++Cell)
		{
			Result += Cell < Filled ? TEXT("|") : TEXT(".");
		}
		return Result;
	}

	TArray<FFlightDebugLine> Lines(const FFlightTelemetry& T, const FFlightBodyParams& P, const FVector& LocationCm, const FRotator& Rotation, const FVector& VelocityCmS)
	{
		const FVector LocationM = LocationCm / FlightCoreMath::CmPerMeter;
		const FVector VelocityMs = VelocityCmS / FlightCoreMath::CmPerMeter;
		const FString Altitude = T.bHasGround ? FString::Printf(TEXT("%.1f m"), T.AltitudeM) : FString(TEXT("no ground"));
		const FString Impact = T.bHasImpact ? FString::Printf(TEXT("%.1f m/s"), T.LastImpactMs) : FString(TEXT("none"));
		return {
			{ FString::Printf(TEXT("Speed %.0f km/h  %.1f m/s (H %.1f, V %.1f)"), T.SpeedMs * MsToKmh, T.SpeedMs, T.HSpeedMs, T.VSpeedMs) },
			{ FString::Printf(TEXT("Position %.1f, %.1f, %.1f m"), LocationM.X, LocationM.Y, LocationM.Z) },
			{ FString::Printf(TEXT("Rotation P %.1f  Y %.1f  R %.1f deg  heading %.1f"), Rotation.Pitch, Rotation.Yaw, Rotation.Roll, T.HeadingDeg) },
			{ FString::Printf(TEXT("Velocity %.1f, %.1f, %.1f m/s"), VelocityMs.X, VelocityMs.Y, VelocityMs.Z) },
			{ FString::Printf(TEXT("Rates R %.1f  P %.1f  Y %.1f deg/s"), T.RatesDeg.X, T.RatesDeg.Y, T.RatesDeg.Z) },
			{ FString::Printf(TEXT("Throttle [%s]  %.0f%%  Afterburner %s  Auto-level %s"),
				*Bar(T.Throttle), T.Throttle * 100.f, OnOff(T.bAfterburner), OnOff(T.bAutoLevel)),
				T.bAfterburner ? FColor::Orange : FColor::Green },
			{ FString::Printf(TEXT("Model roll %.1f  pitch %.1f deg"), T.VisualRollDeg, T.VisualPitchDeg) },
			{ FString::Printf(TEXT("Handbrake %s  Drift %s  Slide %.2f  Charge [%s] %.0f%%  Slip %.1f deg  Boost %.2f s (%.0f%%)  Camera roll %.1f deg"),
				OnOff(T.bHandbrake), OnOff(T.bDrifting), T.DriftSlide, *Bar(T.DriftCharge), T.DriftCharge * 100.f, T.SlipDeg,
				T.BoostRemaining, T.BoostPower * 100.f, T.CameraRollDeg) },
			{ FString::Printf(TEXT("Free look %s (%.0f, %.0f deg)"), OnOff(T.bFreeLook), T.FreeLookOffset.X, T.FreeLookOffset.Y) },
			{ FString::Printf(TEXT("Altitude %s  Landed %s  Last impact %s"), *Altitude, YesNo(T.bLanded), *Impact), ImpactColor(T, P) },
			{ T.ActiveDevice == EFlightInputDevice::Gamepad ? FString(TEXT("Device Gamepad")) : FString(TEXT("Device Keyboard/mouse")) },
		};
	}
}
