#include "FlightDebugText.h"

#include "FlightCoreMath.h"

namespace
{
	const TCHAR* OnOff(bool bValue)
	{
		return bValue ? TEXT("on") : TEXT("off");
	}

	const TCHAR* YesNo(bool bValue)
	{
		return bValue ? TEXT("yes") : TEXT("no");
	}
}

namespace FlightDebugText
{
	TArray<FString> Lines(const FFlightTelemetry& T, const FVector& LocationCm, const FRotator& Rotation, const FVector& VelocityCmS)
	{
		const FVector LocationM = LocationCm / FlightCoreMath::CmPerMeter;
		const FVector VelocityMs = VelocityCmS / FlightCoreMath::CmPerMeter;
		const FString Altitude = T.bHasGround ? FString::Printf(TEXT("%.1f m"), T.AltitudeM) : FString(TEXT("no ground"));
		const FString Impact = T.bHasImpact ? FString::Printf(TEXT("%.1f m/s"), T.LastImpactMs) : FString(TEXT("none"));
		return {
			FString::Printf(TEXT("Speed %.1f m/s (H %.1f, V %.1f)"), T.SpeedMs, T.HSpeedMs, T.VSpeedMs),
			FString::Printf(TEXT("Position %.1f, %.1f, %.1f m"), LocationM.X, LocationM.Y, LocationM.Z),
			FString::Printf(TEXT("Rotation P %.1f  Y %.1f  R %.1f deg"), Rotation.Pitch, Rotation.Yaw, Rotation.Roll),
			FString::Printf(TEXT("Velocity %.1f, %.1f, %.1f m/s"), VelocityMs.X, VelocityMs.Y, VelocityMs.Z),
			FString::Printf(TEXT("Rates R %.1f  P %.1f  Y %.1f deg/s"), T.RatesDeg.X, T.RatesDeg.Y, T.RatesDeg.Z),
			FString::Printf(TEXT("Throttle %.2f  Afterburner %s  Auto-level %s"), T.Throttle, OnOff(T.bAfterburner), OnOff(T.bAutoLevel)),
			FString::Printf(TEXT("Model roll %.1f  pitch %.1f deg"), T.VisualRollDeg, T.VisualPitchDeg),
			FString::Printf(TEXT("Free look %s (%.0f, %.0f deg)"), OnOff(T.bFreeLook), T.FreeLookOffset.X, T.FreeLookOffset.Y),
			FString::Printf(TEXT("Altitude %s  Landed %s  Last impact %s"), *Altitude, YesNo(T.bLanded), *Impact),
			T.ActiveDevice == EFlightInputDevice::Gamepad ? FString(TEXT("Device Gamepad")) : FString(TEXT("Device Keyboard/mouse")),
		};
	}
}
