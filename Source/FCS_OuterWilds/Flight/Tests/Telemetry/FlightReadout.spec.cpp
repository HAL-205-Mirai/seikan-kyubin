#include "Misc/AutomationTest.h"
#include "Flight/Telemetry/FlightReadout.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightReadoutSpec, "FCS.Flight.Telemetry.FlightReadout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipFlightParams P;

END_DEFINE_SPEC(FFlightReadoutSpec)

void FFlightReadoutSpec::Define()
{
	BeforeEach([this]() { P = FShipFlightParams(); });

	It("draws ten-cell thrust bars", [this]()
	{
		TestEqual(TEXT("idle"), FlightReadout::Bar(0.f), FString(TEXT("..........")));
		TestEqual(TEXT("40%"), FlightReadout::Bar(0.4f), FString(TEXT("||||......")));
		TestEqual(TEXT("full"), FlightReadout::Bar(1.f), FString(TEXT("||||||||||")));
		TestEqual(TEXT("clamped"), FlightReadout::Bar(1.7f), FString(TEXT("||||||||||")));
		TestEqual(TEXT("negative"), FlightReadout::Bar(-0.3f), FString(TEXT("..........")));
	});

	It("builds the Jet-style readout lines", [this]()
	{
		FShipTelemetry T;
		T.SpeedMs = 12.34f;
		T.HSpeedMs = 10.f;
		T.VSpeedMs = -2.5f;
		T.AltitudeM = 3.21f;
		T.bHasGround = true;
		T.PitchDeg = 4.6f;
		T.RollDeg = -12.4f;
		T.RatesDeg = FVector(1.5, -2.0, 30.0); // roll, pitch, yaw
		T.ThrustInput = FVector(0.4, -1.0, 0.25); // forward 40%, left 100%, up 25%
		const TArray<FReadoutLine> Lines = FlightReadout::Build(T, P);

		TArray<int32> Keys;
		for (const FReadoutLine& Line : Lines)
		{
			Keys.Add(Line.Key);
		}
		TestTrue(TEXT("keys in order"), Keys == TArray<int32>({ 100, 101, 103, 104, 106, 107, 110, 111, 112, 113, 114, 115 }));
		if (Lines.Num() != 12)
		{
			return;
		}
		TestEqual(TEXT("mode"), Lines[0].Text, FString(TEXT("MODE  OUTER WILDS")));
		TestEqual(TEXT("speed"), Lines[1].Text, FString(TEXT("SPD      44 km/h   ( 12.3 m/s)   HS  10.0 m/s")));
		TestTrue(TEXT("speed cyan"), Lines[1].Color == FColor::Cyan);
		TestEqual(TEXT("rates"), Lines[2].Text, FString(TEXT("RATE P   -2.0   Y   30.0   R    1.5  deg/s")));
		TestEqual(TEXT("attitude"), Lines[3].Text, FString(TEXT("ATT  P   +4.6   R  -12.4  deg")));
		TestEqual(TEXT("altitude"), Lines[4].Text, FString(TEXT("ALT     3.2 m   GRAV 100%   VS   -2.5 m/s")));
		TestTrue(TEXT("gravity yellow"), Lines[4].Color == FColor::Yellow);
		TestEqual(TEXT("no impact"), Lines[5].Text, FString(TEXT("IMPACT     -")));
		TestTrue(TEXT("no impact silver"), Lines[5].Color == FColor::Silver);
		TestEqual(TEXT("fwd"), Lines[6].Text, FString(TEXT("THR FWD   [||||......]  40%")));
		TestEqual(TEXT("back"), Lines[7].Text, FString(TEXT("THR BACK  [..........]   0%")));
		TestEqual(TEXT("right"), Lines[8].Text, FString(TEXT("THR RIGHT [..........]   0%")));
		TestEqual(TEXT("left"), Lines[9].Text, FString(TEXT("THR LEFT  [||||||||||] 100%")));
		TestEqual(TEXT("up"), Lines[10].Text, FString(TEXT("THR UP    [|||.......]  25%")));
		TestEqual(TEXT("down"), Lines[11].Text, FString(TEXT("THR DOWN  [..........]   0%")));
		TestTrue(TEXT("bars green"), Lines[6].Color == FColor::Green);

		for (const FReadoutLine& Line : Lines)
		{
			bool bAscii = true;
			for (const TCHAR Char : Line.Text)
			{
				bAscii &= Char < 128;
			}
			TestTrue(*FString::Printf(TEXT("key %d is ASCII"), Line.Key), bAscii);
		}
	});

	It("adds state lines and colours by state", [this]()
	{
		auto Find = [](const TArray<FReadoutLine>& Lines, int32 Key)
		{
			return Lines.FindByPredicate([Key](const FReadoutLine& Line) { return Line.Key == Key; });
		};
		FShipTelemetry T;
		T.bLanded = true;
		T.bAutoLevel = true;
		T.bGravityOn = false;
		T.bHasImpact = true;
		T.LastImpactMs = 9.f;
		const TArray<FReadoutLine> Lines = FlightReadout::Build(T, P);
		const FReadoutLine* Alt = Find(Lines, 106);
		TestTrue(TEXT("zero-g cyan"), Alt && Alt->Color == FColor::Cyan);
		TestEqual(TEXT("zero-g text"), Alt ? Alt->Text : FString(), FString(TEXT("ALT     --- m   GRAV   0%  ZERO-G   VS   +0.0 m/s")));
		const FReadoutLine* Level = Find(Lines, 108);
		TestTrue(TEXT("auto-level orange"), Level && Level->Color == FColor::Orange && Level->Text.StartsWith(TEXT("AUTO-LEVEL")));
		TestNull(TEXT("no brake line"), Find(Lines, 118));
		T.bBraking = true;
		const TArray<FReadoutLine> Braking = FlightReadout::Build(T, P);
		const FReadoutLine* BrakeLine = Find(Braking, 118);
		TestTrue(TEXT("brake orange"), BrakeLine && BrakeLine->Color == FColor::Orange && BrakeLine->Text == TEXT("BRAKE"));
		TestTrue(TEXT("brake key is a readout key"), FlightReadout::Keys().Contains(118));
		T.bBraking = false;
		const FReadoutLine* Landed = Find(Lines, 109);
		TestTrue(TEXT("landed green"), Landed && Landed->Color == FColor::Green && Landed->Text == TEXT("LANDED"));
		const FReadoutLine* Impact = Find(Lines, 107);
		TestTrue(TEXT("danger impact red"), Impact && Impact->Color == FColor::Red);
		TestEqual(TEXT("impact text"), Impact ? Impact->Text : FString(), FString(TEXT("IMPACT    32 km/h   ( 9.0 m/s)   last")));

		T.LastImpactMs = 4.f;
		const TArray<FReadoutLine> Warn = FlightReadout::Build(T, P);
		TestTrue(TEXT("warn impact yellow"), Find(Warn, 107) && Find(Warn, 107)->Color == FColor::Yellow);
		T.LastImpactMs = 1.f;
		const TArray<FReadoutLine> Soft = FlightReadout::Build(T, P);
		TestTrue(TEXT("soft impact green"), Find(Soft, 107) && Find(Soft, 107)->Color == FColor::Green);

		const TArray<FReadoutLine> Plain = FlightReadout::Build(FShipTelemetry(), P);
		TestNull(TEXT("no auto-level line"), Find(Plain, 108));
		TestNull(TEXT("no landed line"), Find(Plain, 109));
		for (const FReadoutLine& Line : Plain)
		{
			TestTrue(*FString::Printf(TEXT("key %d is a known readout key"), Line.Key), FlightReadout::Keys().Contains(Line.Key));
		}
	});

	It("shows the throttle but no thrust bars, free look or turn line in Drive mode", [this]()
	{
		FShipTelemetry T;
		T.Mode = EShipControlMode::Drive;
		T.Throttle = 0.5f;
		T.bAfterburner = true;
		T.bFreeLook = true; // never set in Drive; the readout must not show it anyway
		const TArray<FReadoutLine> Lines = FlightReadout::Build(T, P, FJetControlParams());

		TArray<int32> Keys;
		for (const FReadoutLine& Line : Lines)
		{
			Keys.Add(Line.Key);
		}
		TestTrue(TEXT("keys in order"), Keys == TArray<int32>({ 100, 101, 102, 103, 104, 106, 107 }));
		if (Lines.Num() == 7)
		{
			TestEqual(TEXT("mode"), Lines[0].Text, FString(TEXT("MODE  DRIVE")));
			TestEqual(TEXT("throttle"), Lines[2].Text, FString(TEXT("THR  [|||||.....]  50%   AFTERBURNER")));
		}
	});

	It("swaps the six thrust bars for throttle, free look and turn lines in Jet mode", [this]()
	{
		const auto TextOf = [](const TArray<FReadoutLine>& Lines, int32 Key)
		{
			const FReadoutLine* Line = Lines.FindByPredicate([Key](const FReadoutLine& L) { return L.Key == Key; });
			return Line ? Line->Text : FString(TEXT("<missing>"));
		};
		const auto ColorOf = [](const TArray<FReadoutLine>& Lines, int32 Key)
		{
			const FReadoutLine* Line = Lines.FindByPredicate([Key](const FReadoutLine& L) { return L.Key == Key; });
			return Line ? Line->Color : FColor::Transparent;
		};
		FShipTelemetry T;
		T.Mode = EShipControlMode::Jet;
		T.Throttle = 0.35f;
		T.bAfterburner = true;
		T.MaxPitchRateDeg = 58.f;
		const FJetControlParams J;
		const TArray<FReadoutLine> Lines = FlightReadout::Build(T, P, J);

		TArray<int32> Keys;
		for (const FReadoutLine& Line : Lines)
		{
			Keys.Add(Line.Key);
		}
		TestTrue(TEXT("keys in order"), Keys == TArray<int32>({ 100, 101, 102, 103, 104, 106, 107, 117 }));
		TestEqual(TEXT("mode"), TextOf(Lines, 100), FString(TEXT("MODE  JET")));
		TestEqual(TEXT("throttle"), TextOf(Lines, 102), FString(TEXT("THR  [||||......]  35%   AFTERBURNER")));
		TestTrue(TEXT("afterburner orange"), ColorOf(Lines, 102) == FColor::Orange);
		TestEqual(TEXT("turn"), TextOf(Lines, 117), FString(TEXT("TURN  max P  58 deg/s   corner 338 km/h")));

		T.bAfterburner = false;
		T.bFreeLook = true;
		T.FreeLookOffset = FVector2D(-20.0, 10.0);
		const TArray<FReadoutLine> Looking = FlightReadout::Build(T, P, J);
		TestEqual(TEXT("throttle without afterburner"), TextOf(Looking, 102), FString(TEXT("THR  [||||......]  35%")));
		TestTrue(TEXT("throttle green"), ColorOf(Looking, 102) == FColor::Green);
		TestEqual(TEXT("free look"), TextOf(Looking, 116), FString(TEXT("FREE LOOK  yaw   -20  pitch    10")));
		TestTrue(TEXT("free look yellow"), ColorOf(Looking, 116) == FColor::Yellow);

		for (const FReadoutLine& Line : Looking)
		{
			bool bAscii = true;
			for (const TCHAR Char : Line.Text)
			{
				bAscii &= Char < 128;
			}
			TestTrue(*FString::Printf(TEXT("key %d is ASCII"), Line.Key), bAscii);
			TestTrue(*FString::Printf(TEXT("key %d is a known readout key"), Line.Key), FlightReadout::Keys().Contains(Line.Key));
		}
	});
}

#endif
