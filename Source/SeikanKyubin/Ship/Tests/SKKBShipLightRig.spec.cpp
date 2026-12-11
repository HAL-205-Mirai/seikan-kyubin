#include "Misc/AutomationTest.h"

#include "Ship/SKKBShipLightRig.h"
#include "Ship/SKKBShipLightRigSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipLightRigSpec, "SKKB.Ship.LightRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The numbers the expectations below are worked out from, written out here so they do not move with the asset's. */
	USKKBShipLightRigSettings* Settings = nullptr;
	FSKKBShipLightRig Rig;

	static FSKKBShipLightStar Star(const FVector& Location, const FVector& Illuminance, int32 SystemIndex = 0)
	{
		return {Location, Illuminance, SystemIndex};
	}

	/** A step with the ship at the origin and the camera looking down +X. */
	static FSKKBShipLightRigInput With(TArray<FSKKBShipLightStar> Stars, float Dt = 0.1f)
	{
		FSKKBShipLightRigInput In;
		In.Stars = MoveTemp(Stars);
		In.Dt = Dt;
		return In;
	}

	static float Luminance(const FVector& Illuminance) { return FLinearColor(Illuminance).GetLuminance(); }

	/** The key's luminance on a surface facing it: what the top-up asks for. */
	static float KeyLuminance(const FSKKBShipLightRigFrame& Frame) { return Frame.Key.Intensity * Frame.Key.Color.GetLuminance(); }

	/** The direction AngleDeg from From towards To, turning in their common plane. */
	static FVector Turned(const FVector& From, const FVector& To, float AngleDeg)
	{
		const FVector Axis = (From ^ To).GetSafeNormal();
		return FQuat(Axis, FMath::DegreesToRadians(AngleDeg)).RotateVector(From);
	}

END_DEFINE_SPEC(FSKKBShipLightRigSpec)

void FSKKBShipLightRigSpec::Define()
{
	BeforeEach([this]()
	{
		Rig = FSKKBShipLightRig();
		Settings = NewObject<USKKBShipLightRigSettings>();
		Settings->Key.TargetLux = 4.f;
		Settings->Key.MinLux = 1.f;
		Settings->Key.ElevationDeg = 0.f;
		Settings->Key.TransitionSeconds = 1.f;
		Settings->Key.HysteresisRatio = 1.1f;
		Settings->Fill.Lux = 2.f;
		Settings->Fill.Color = FLinearColor::White;
		Settings->Fill.YawDeg = 0.f;
		Settings->Fill.PitchDeg = 0.f;
		Settings->Rim.Lux = 5.f;
		Settings->Rim.Color = FLinearColor::White;
		Settings->Rim.PitchDeg = 0.f;
		Settings->Rim.BacklitFade = 0.5f;
	});

	Describe("the key's strength", [this]()
	{
		It("tops the dominant system's star light up to TargetLux", [this]()
		{
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({Star(FVector(1000, 0, 0), FVector(3.0))}), *Settings);
			TestEqual(TEXT("star luminance"), Frame.StarLuminance, Luminance(FVector(3.0)), 1e-4f);
			TestEqual(TEXT("key adds the rest"), KeyLuminance(Frame), 4.f - Luminance(FVector(3.0)), 1e-4f);
		});

		It("gives all of TargetLux from the star's direction while the stars do not light the ship", [this]()
		{
			FSKKBShipLightRigInput In = With({Star(FVector(1000, 0, 0), FVector(3.0))});
			In.bStarsLightShip = false;
			const FSKKBShipLightRigFrame Frame = Rig.Step(In, *Settings);
			TestEqual(TEXT("TargetLux"), KeyLuminance(Frame), 4.f, 1e-4f);
			TestTrue(TEXT("from the star"), Frame.Key.DirectionToLight.Equals(FVector::ForwardVector, 1e-4));
		});

		It("adds at least MinLux under a bright star", [this]()
		{
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({Star(FVector(1000, 0, 0), FVector(3.8))}), *Settings);
			TestEqual(TEXT("MinLux"), KeyLuminance(Frame), 1.f, 1e-4f);
		});

		It("gives TargetLux on its own outside every system", [this]()
		{
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({}), *Settings);
			TestEqual(TEXT("dominant"), Frame.DominantSystem, static_cast<int32>(INDEX_NONE));
			TestEqual(TEXT("TargetLux"), KeyLuminance(Frame), 4.f, 1e-4f);
		});

		It("raises a coloured key's intensity until its luminance is the one asked for", [this]()
		{
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({Star(FVector(1000, 0, 0), FVector(2.0, 0.0, 0.0))}), *Settings);
			TestTrue(TEXT("red, scaled to 1"), Frame.Key.Color.Equals(FLinearColor(1.f, 0.f, 0.f), 1e-4f));
			const float Asked = 4.f - Luminance(FVector(2.0, 0.0, 0.0));
			TestEqual(TEXT("intensity"), Frame.Key.Intensity, Asked / FLinearColor(1.f, 0.f, 0.f).GetLuminance(), 1e-3f);
		});
	});

	Describe("the key's direction", [this]()
	{
		It("points at the dominant system's stars, weighted by luminance", [this]()
		{
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({
				Star(FVector(1000, 0, 0), FVector(3.0)),
				Star(FVector(0, 1000, 0), FVector(1.0))}), *Settings);
			TestTrue(*FString::Printf(TEXT("3:1 towards +X: %s"), *Frame.Key.DirectionToLight.ToString()),
				Frame.Key.DirectionToLight.Equals(FVector(3, 1, 0).GetSafeNormal(), 1e-4));
		});

		It("lifts towards world Z by ElevationDeg", [this]()
		{
			Settings->Key.ElevationDeg = 20.f;
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({Star(FVector(1000, 0, 0), FVector(1.0))}), *Settings);
			TestTrue(*FString::Printf(TEXT("20 deg up: %s"), *Frame.Key.DirectionToLight.ToString()),
				Frame.Key.DirectionToLight.Equals(Turned(FVector::ForwardVector, FVector::UpVector, 20.f), 1e-4));
		});

		It("keeps its direction while one system's stars cancel out", [this]()
		{
			Rig.Step(With({Star(FVector(1000, 0, 0), FVector(1.0))}), *Settings);
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({
				Star(FVector(1000, 0, 0), FVector(1.0)),
				Star(FVector(-1000, 0, 0), FVector(1.0))}), *Settings);
			TestTrue(*FString::Printf(TEXT("still +X: %s"), *Frame.Key.DirectionToLight.ToString()),
				Frame.Key.DirectionToLight.Equals(FVector::ForwardVector, 1e-4));
		});

		It("keeps the last system's direction and colour outside every system", [this]()
		{
			Rig.Step(With({Star(FVector(1000, 0, 0), FVector(2.0, 1.0, 1.0))}), *Settings);
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({}), *Settings);
			TestTrue(TEXT("direction"), Frame.Key.DirectionToLight.Equals(FVector::ForwardVector, 1e-4));
			TestTrue(TEXT("colour"), Frame.Key.Color.Equals(FLinearColor(1.f, 0.5f, 0.5f), 1e-4f));
		});
	});

	Describe("the dominant system", [this]()
	{
		It("is the system whose stars give the ship the most light", [this]()
		{
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({
				Star(FVector(1000, 0, 0), FVector(1.0), 0),
				Star(FVector(-1000, 0, 0), FVector(2.0), 1)}), *Settings);
			TestEqual(TEXT("system 1"), Frame.DominantSystem, 1);
			TestTrue(TEXT("snaps to it on the first step"), Frame.Key.DirectionToLight.Equals(FVector::BackwardVector, 1e-4));
		});

		It("stays until another system gives HysteresisRatio times its light", [this]()
		{
			Rig.Step(With({Star(FVector(1000, 0, 0), FVector(1.0), 0), Star(FVector(-1000, 0, 0), FVector(0.5), 1)}), *Settings);
			TestEqual(TEXT("1.05 times"), Rig.Step(With({
				Star(FVector(1000, 0, 0), FVector(1.0), 0), Star(FVector(-1000, 0, 0), FVector(1.05), 1)}), *Settings).DominantSystem, 0);
			TestEqual(TEXT("1.2 times"), Rig.Step(With({
				Star(FVector(1000, 0, 0), FVector(1.0), 0), Star(FVector(-1000, 0, 0), FVector(1.2), 1)}), *Settings).DominantSystem, 1);
		});

		It("treats one system's stars as one, so the ship between them does not switch", [this]()
		{
			for (const double Y : {1.0, 0.0, -1.0})
			{
				const FSKKBShipLightRigFrame Frame = Rig.Step(With({
					Star(FVector(1000, 2000, 0), FVector(1.0 + 0.1 * Y), 0),
					Star(FVector(1000, -2000, 0), FVector(1.0 - 0.1 * Y), 0)}), *Settings);
				TestEqual(*FString::Printf(TEXT("one system at %g"), Y), Frame.DominantSystem, 0);
				TestEqual(*FString::Printf(TEXT("no turn at %g"), Y), Frame.TransitionAlpha, 1.f);
			}
		});
	});

	Describe("the turn to a new system", [this]()
	{
		const auto SwitchToTheOtherSide = [this](float Dt)
		{
			return Rig.Step(With({
				Star(FVector(1000, 0, 0), FVector(0.1, 0.0, 0.0), 0),
				Star(FVector(-1000, 0, 0), FVector(0.0, 0.0, 2.0), 1)}, Dt), *Settings);
		};

		BeforeEach([this]()
		{
			Rig.Step(With({Star(FVector(1000, 0, 0), FVector(2.0, 0.0, 0.0), 0)}), *Settings);
		});

		It("passes world Z halfway through TransitionSeconds", [this, SwitchToTheOtherSide]()
		{
			const FSKKBShipLightRigFrame Frame = SwitchToTheOtherSide(0.5f);
			TestEqual(TEXT("system 1"), Frame.DominantSystem, 1);
			TestEqual(TEXT("halfway"), Frame.TransitionAlpha, 0.5f, 1e-4f);
			TestTrue(*FString::Printf(TEXT("up: %s"), *Frame.Key.DirectionToLight.ToString()), Frame.Key.DirectionToLight.Equals(FVector::UpVector, 1e-4));
		});

		It("eases in with smoothstep", [this, SwitchToTheOtherSide]()
		{
			// A quarter of the time is smoothstep 0.15625 of the turn: 0.3125 of the first half, +X to Z.
			const FSKKBShipLightRigFrame Frame = SwitchToTheOtherSide(0.25f);
			TestTrue(*FString::Printf(TEXT("28.125 deg up: %s"), *Frame.Key.DirectionToLight.ToString()),
				Frame.Key.DirectionToLight.Equals(Turned(FVector::ForwardVector, FVector::UpVector, 28.125f), 1e-4));
		});

		It("ends on the new system's stars", [this, SwitchToTheOtherSide]()
		{
			SwitchToTheOtherSide(0.5f);
			const FSKKBShipLightRigFrame Frame = SwitchToTheOtherSide(0.5f);
			TestEqual(TEXT("done"), Frame.TransitionAlpha, 1.f);
			TestTrue(TEXT("-X"), Frame.Key.DirectionToLight.Equals(FVector::BackwardVector, 1e-4));
		});

		It("blends the colour on the way", [this, SwitchToTheOtherSide]()
		{
			const FSKKBShipLightRigFrame Frame = SwitchToTheOtherSide(0.5f);
			TestTrue(*FString::Printf(TEXT("red to blue: %s"), *Frame.Key.Color.ToString()),
				Frame.Key.Color.Equals(FLinearColor(0.5f, 0.f, 0.5f), 1e-4f));
		});

		It("turns at once with TransitionSeconds 0", [this, SwitchToTheOtherSide]()
		{
			Settings->Key.TransitionSeconds = 0.f;
			TestTrue(TEXT("-X"), SwitchToTheOtherSide(0.1f).Key.DirectionToLight.Equals(FVector::BackwardVector, 1e-4));
		});

		It("turns from the last system's direction after flying through empty space", [this]()
		{
			Rig.Step(With({}), *Settings);
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({Star(FVector(-1000, 0, 0), FVector(1.0), 1)}, 0.5f), *Settings);
			TestEqual(TEXT("system 1"), Frame.DominantSystem, 1);
			TestEqual(TEXT("halfway"), Frame.TransitionAlpha, 0.5f, 1e-4f);
			TestTrue(TEXT("up halfway"), Frame.Key.DirectionToLight.Equals(FVector::UpVector, 1e-4));
		});

		It("keeps a direction all the way when the lifted midpoint cancels out", [this]()
		{
			// Opposite horizontals at Z = (1 - sqrt 5) / 2 make From + To + Z * (1 - From.To) exactly zero.
			const double Z = (1.0 - FMath::Sqrt(5.0)) / 2.0;
			const FVector Below(FMath::Sqrt(1.0 - Z * Z), 0.0, Z);
			const FVector OtherSide(-Below.X, 0.0, Z);
			Rig.Step(With({Star(Below * 1000.0, FVector(1.0), 0)}), *Settings);
			FVector Previous = Below;
			for (int32 StepIndex = 1; StepIndex <= 20; ++StepIndex)
			{
				const FVector Direction = Rig.Step(With({Star(OtherSide * 1000.0, FVector(2.0), 1)}, 0.05f), *Settings).Key.DirectionToLight;
				const double TurnDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Direction | Previous, -1.0, 1.0)));
				TestTrue(*FString::Printf(TEXT("step %d is a direction: %s"), StepIndex, *Direction.ToString()), Direction.IsUnit(1e-4));
				TestTrue(*FString::Printf(TEXT("step %d turns %.1f deg, under 30"), StepIndex, TurnDeg), TurnDeg < 30.0);
				Previous = Direction;
			}
			TestTrue(TEXT("ends on the other side"), Previous.Equals(OtherSide, 1e-4));
		});
	});

	Describe("the fill", [this]()
	{
		It("shines from the camera's side, turned by YawDeg and PitchDeg", [this]()
		{
			Settings->Fill.YawDeg = 30.f;
			Settings->Fill.PitchDeg = -15.f;
			FSKKBShipLightRigInput In = With({});
			In.CameraRotation = FRotator(0.0, 90.0, 0.0).Quaternion();
			const FSKKBShipLightRigFrame Frame = Rig.Step(In, *Settings);
			const FVector Expected = -(In.CameraRotation * FRotator(-15.0, 30.0, 0.0).Vector());
			TestTrue(*FString::Printf(TEXT("%s"), *Frame.Fill.DirectionToLight.ToString()), Frame.Fill.DirectionToLight.Equals(Expected, 1e-4));
			TestTrue(TEXT("from above"), Frame.Fill.DirectionToLight.Z > 0.0);
		});

		It("gives Lux as luminance in its colour", [this]()
		{
			Settings->Fill.Color = FLinearColor(0.55f, 0.65f, 1.f);
			const FSKKBShipLightRigFrame Frame = Rig.Step(With({}), *Settings);
			TestTrue(TEXT("colour"), Frame.Fill.Color.Equals(Settings->Fill.Color));
			TestEqual(TEXT("luminance"), Frame.Fill.Intensity * Frame.Fill.Color.GetLuminance(), 2.f, 1e-4f);
		});
	});

	Describe("the rim", [this]()
	{
		It("shines from behind the ship towards the camera, from above at a negative PitchDeg", [this]()
		{
			Settings->Rim.PitchDeg = -25.f;
			FSKKBShipLightRigInput In = With({});
			In.CameraRotation = FRotator(0.0, 90.0, 0.0).Quaternion();
			const FSKKBShipLightRigFrame Frame = Rig.Step(In, *Settings);
			const double Cos = FMath::Cos(FMath::DegreesToRadians(25.0));
			const double Sin = FMath::Sin(FMath::DegreesToRadians(25.0));
			TestTrue(*FString::Printf(TEXT("ahead of the camera and up: %s"), *Frame.Rim.DirectionToLight.ToString()),
				Frame.Rim.DirectionToLight.Equals(FVector(0.0, Cos, Sin), 1e-4));
		});

		It("fades to BacklitFade as the key comes from beyond the ship, between dots 0.3 and 0.7", [this]()
		{
			const auto RimLuminanceWithKeyAt = [this](const FVector& Direction)
			{
				FSKKBShipLightRig Fresh;
				const FSKKBShipLightRigFrame Frame = Fresh.Step(With({Star(Direction * 1000.0, FVector(1.0))}), *Settings);
				return Frame.Rim.Intensity * Frame.Rim.Color.GetLuminance();
			};
			TestEqual(TEXT("key from the side"), RimLuminanceWithKeyAt(FVector::RightVector), 5.f, 1e-4f);
			TestEqual(TEXT("dot 0.3"), RimLuminanceWithKeyAt(FVector(0.3, FMath::Sqrt(0.91), 0.0)), 5.f, 1e-4f);
			TestEqual(TEXT("dot 0.5"), RimLuminanceWithKeyAt(FVector(0.5, FMath::Sqrt(0.75), 0.0)), 3.75f, 1e-4f);
			TestEqual(TEXT("key from beyond"), RimLuminanceWithKeyAt(FVector::ForwardVector), 2.5f, 1e-4f);
		});
	});
}

#endif
