#include "Flight/Telemetry/FlightReadout.h"

#include "Flight/Telemetry/MiniGaugeMath.h"
#include "Flight/Telemetry/ShipContact.h"

namespace FlightReadout
{
	namespace
	{
		constexpr double MsToKmh = 3.6;
		/** Cells in a readout bar (throttle, thrust). */
		constexpr int32 BarCells = 10;
		/** Vertical speeds under this (m/s) read as 0. */
		constexpr float VSpeedDeadband = 0.05f;
		// Engine debug message keys, in the style of FCS_Jet's readout.
		constexpr int32 KeyMode = 100;
		constexpr int32 KeySpeed = 101;
		constexpr int32 KeyThrottle = 102;
		constexpr int32 KeyRates = 103;
		constexpr int32 KeyAttitude = 104;
		constexpr int32 KeyAltitude = 106;
		constexpr int32 KeyImpact = 107;
		constexpr int32 KeyAutoLevel = 108;
		constexpr int32 KeyLanded = 109;
		constexpr int32 KeyThrustFirst = 110; // one key per EThrustCube, in enum order
		constexpr int32 KeyFreeLook = 116;
		constexpr int32 KeyTurn = 117;
		constexpr int32 KeyBrake = 118;
		const TCHAR* const ThrustLabels[] = { TEXT("FWD"), TEXT("BACK"), TEXT("RIGHT"), TEXT("LEFT"), TEXT("UP"), TEXT("DOWN") };
		static_assert(UE_ARRAY_COUNT(ThrustLabels) == MiniGaugeMath::NumCubes, "one label per EThrustCube");

		constexpr int32 ThrustKey(EThrustCube Cube)
		{
			return KeyThrustFirst + static_cast<int32>(Cube);
		}
	}

	TConstArrayView<int32> Keys()
	{
		static const TArray<int32> AllKeys = []()
		{
			TArray<int32> Result = { KeyMode, KeySpeed, KeyThrottle, KeyRates, KeyAttitude, KeyAltitude, KeyImpact, KeyAutoLevel, KeyLanded };
			for (const EThrustCube Cube : TEnumRange<EThrustCube>())
			{
				Result.Add(ThrustKey(Cube));
			}
			Result.Add(KeyFreeLook);
			Result.Add(KeyTurn);
			Result.Add(KeyBrake);
			return Result;
		}();
		return AllKeys;
	}

	FString Bar(float Fraction)
	{
		const int32 Filled = FMath::RoundToInt(FMath::Clamp(Fraction, 0.f, 1.f) * BarCells);
		FString Result;
		for (int32 Cell = 0; Cell < BarCells; ++Cell)
		{
			Result += Cell < Filled ? TEXT("|") : TEXT(".");
		}
		return Result;
	}

	TArray<FReadoutLine> Build(const FShipTelemetry& T, const FShipFlightParams& P, const FJetControlParams& J)
	{
		TArray<FReadoutLine> Lines;
		auto Add = [&Lines](int32 Key, FColor Color, FString Text) { Lines.Add({ Key, Color, MoveTemp(Text) }); };
		const bool bJet = T.Mode == EShipControlMode::Jet;
		const bool bDrive = T.Mode == EShipControlMode::Drive;

		Add(KeyMode, FColor::White, bJet ? TEXT("MODE  JET") : bDrive ? TEXT("MODE  DRIVE") : TEXT("MODE  OUTER WILDS"));
		Add(KeySpeed, FColor::Cyan, FString::Printf(TEXT("SPD  %6.0f km/h   (%5.1f m/s)   HS %5.1f m/s"),
			T.SpeedMs * MsToKmh, T.SpeedMs, T.HSpeedMs));
		if (bJet || bDrive)
		{
			Add(KeyThrottle, T.bAfterburner ? FColor::Orange : FColor::Green, FString::Printf(TEXT("THR  [%s] %3.0f%%%s"),
				*Bar(T.Throttle), T.Throttle * 100.f, T.bAfterburner ? TEXT("   AFTERBURNER") : TEXT("")));
		}
		Add(KeyRates, FColor::White, FString::Printf(TEXT("RATE P %6.1f   Y %6.1f   R %6.1f  deg/s"),
			T.RatesDeg.Y, T.RatesDeg.Z, T.RatesDeg.X));
		Add(KeyAttitude, FColor::White, FString::Printf(TEXT("ATT  P %+6.1f   R %+6.1f  deg"), T.PitchDeg, T.RollDeg));

		const FString Altitude = T.bHasGround ? FString::Printf(TEXT("%7.1f"), T.AltitudeM) : FString(TEXT("    ---"));
		const float VSpeed = FMath::Abs(T.VSpeedMs) < VSpeedDeadband ? 0.f : T.VSpeedMs;
		Add(KeyAltitude, T.bGravityOn ? FColor::Yellow : FColor::Cyan, FString::Printf(TEXT("ALT %s m   GRAV %3.0f%%%s   VS %+6.1f m/s"),
			*Altitude, T.bGravityOn ? 100.f : 0.f, T.bGravityOn ? TEXT("") : TEXT("  ZERO-G"), VSpeed));

		if (T.bBraking)
		{
			Add(KeyBrake, FColor::Orange, TEXT("BRAKE"));
		}
		if (T.bAutoLevel)
		{
			Add(KeyAutoLevel, FColor::Orange, FString::Printf(TEXT("AUTO-LEVEL   pitch %+5.1f   roll %+6.1f"), T.PitchDeg, T.RollDeg));
		}
		if (T.bLanded)
		{
			Add(KeyLanded, FColor::Green, TEXT("LANDED"));
		}

		if (T.bHasImpact)
		{
			const EImpactSeverity Severity = ShipContact::ClassifyImpact(T.LastImpactMs, P);
			const FColor Color = Severity == EImpactSeverity::Danger ? FColor::Red : Severity == EImpactSeverity::Warn ? FColor::Yellow : FColor::Green;
			Add(KeyImpact, Color, FString::Printf(TEXT("IMPACT %5.0f km/h   (%4.1f m/s)   last"), T.LastImpactMs * MsToKmh, T.LastImpactMs));
		}
		else
		{
			Add(KeyImpact, FColor::Silver, TEXT("IMPACT     -"));
		}

		if (bJet)
		{
			if (T.bFreeLook)
			{
				Add(KeyFreeLook, FColor::Yellow, FString::Printf(TEXT("FREE LOOK  yaw %5.0f  pitch %5.0f"), T.FreeLookOffset.X, T.FreeLookOffset.Y));
			}
			Add(KeyTurn, FColor::White, FString::Printf(TEXT("TURN  max P %3.0f deg/s   corner %3.0f km/h"), T.MaxPitchRateDeg, J.CornerSpeed * MsToKmh));
			return Lines;
		}
		if (bDrive)
		{
			return Lines;
		}

		for (const EThrustCube Cube : TEnumRange<EThrustCube>())
		{
			const float Fraction = static_cast<float>(FMath::Clamp(FVector::DotProduct(MiniGaugeMath::CubeDirection(Cube), T.ThrustInput), 0.0, 1.0));
			Add(ThrustKey(Cube), FColor::Green, FString::Printf(TEXT("THR %-5s [%s] %3.0f%%"),
				ThrustLabels[static_cast<int32>(Cube)], *Bar(Fraction), Fraction * 100.f));
		}
		return Lines;
	}

	TArray<FReadoutLine> Build(const FShipTelemetry& T, const FShipFlightParams& P)
	{
		return Build(T, P, FJetControlParams());
	}
}
