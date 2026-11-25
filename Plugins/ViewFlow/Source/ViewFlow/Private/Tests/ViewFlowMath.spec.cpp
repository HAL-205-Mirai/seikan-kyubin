#include "Misc/AutomationTest.h"

#include "ViewFlowMath.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Prototype golden data in UE units (see .agent-stores/captures/flow-reference/golden-camera-ue.json); distances have no ship scale.
	struct FGoldenSample
	{
		float U;
		float Eased;
		float Bell;
		float AzimuthDeg;
		float ElevationDeg;
		float DistanceCm;
		FVector PositionCm;
	};

	struct FGoldenTransition
	{
		const TCHAR* Name;
		EViewFlowEase Ease;
		FViewFlowOrbit From;
		FViewFlowOrbit To;
		float AzimuthDeltaDeg;
		float ArcDistanceCm;
		float ArcElevationDeg;
		TArray<FGoldenSample> Samples;
	};

	const TArray<FGoldenTransition>& GoldenTransitions()
	{
		static const TArray<FGoldenTransition> Transitions = {
			{TEXT("main-to-pregame"), EViewFlowEase::QuintInOut, {-26.0, 26.0, 1400.0}, {90.0, 12.0, 2000.0}, 116.0, 200.0, 4.0, {
				{0.0, 0.0, 0.0, -26.0, 26.0, 1400.0, FVector(1130.963033, -551.6075275, 613.7196055)},
				{0.25, 0.015625, 0.04906767433, -24.1875, 25.9775207, 1419.188535, FVector(1163.798914, -522.7268165, 621.6308079)},
				{0.5, 0.5, 1.0, 32.0, 23.0, 1900.0, FVector(1483.201538, 926.8071839, 742.3891441)},
				{0.75, 0.984375, 0.04906767433, 88.1875, 12.4150207, 2000.438535, FVector(61.79195997, 1952.682732, 430.0770108)},
				{1.0, 1.0, 1.224646799e-16, 90.0, 12.0, 2000.0, FVector(1.197885328e-13, 1956.295201, 415.8233816)},
			}},
			{TEXT("pregame-to-gameplay"), EViewFlowEase::CubicInOut, {90.0, 12.0, 2000.0}, {180.0, 18.0, 2600.0}, 90.0, 300.0, 6.0, {
				{0.0, 0.0, 0.0, 90.0, 12.0, 2000.0, FVector(1.197885328e-13, 1956.295201, 415.8233816)},
				{0.25, 0.0625, 0.195090322, 95.625, 13.54554193, 2096.027097, FVector(-199.7318918, 2027.911929, 490.9276617)},
				{0.5, 0.5, 1.0, 135.0, 21.0, 2600.0, FVector(-1716.366731, 1716.366731, 931.7566688)},
				{0.75, 0.9375, 0.195090322, 174.375, 18.79554193, 2621.027097, FVector(-2469.311135, 243.2059191, 844.4740603)},
				{1.0, 1.0, 1.224646799e-16, 180.0, 18.0, 2600.0, FVector(-2472.746942, 3.028241628e-13, 803.4441854)},
			}},
			{TEXT("gameplay-to-ending"), EViewFlowEase::CubicInOut, {180.0, 18.0, 2600.0}, {0.0, 8.0, 4200.0}, 180.0, 400.0, 10.0, {
				{0.0, 0.0, 0.0, 180.0, 18.0, 2600.0, FVector(-2472.746942, 3.028241628e-13, 803.4441854)},
				{0.25, 0.0625, 0.195090322, 191.25, 19.32590322, 2778.036129, FVector(-2571.126423, -511.4288436, 919.3661879)},
				{0.5, 0.5, 1.0, 270.0, 23.0, 3800.0, FVector(-6.425571938e-13, -3497.918443, 1484.778288)},
				{0.75, 0.9375, 0.195090322, 348.75, 10.57590322, 4178.036129, FVector(4028.146218, -801.2481004, 766.8281571)},
				{1.0, 1.0, 1.224646799e-16, 360.0, 8.0, 4200.0, FVector(4159.125889, -1.018692041e-12, 584.527024)},
			}},
			{TEXT("ending-to-main"), EViewFlowEase::QuintInOut, {0.0, 8.0, 4200.0}, {-26.0, 26.0, 1400.0}, -26.0, 0.0, 0.0, {
				{0.0, 0.0, 0.0, 0.0, 8.0, 4200.0, FVector(4159.125889, 0.0, 584.527024)},
				{0.25, 0.015625, 0.04906767433, -0.40625, 8.28125, 4156.25, FVector(4112.809298, -29.1619521, 598.634545)},
				{0.5, 0.5, 1.0, -13.0, 17.0, 2800.0, FVector(2609.025236, -602.3409368, 818.6407732)},
				{0.75, 0.984375, 0.04906767433, -25.59375, 25.71875, 1443.75, FVector(1173.097405, -561.8967698, 626.5209982)},
				{1.0, 1.0, 1.224646799e-16, -26.0, 26.0, 1400.0, FVector(1130.963033, -551.6075275, 613.7196055)},
			}},
		};
		return Transitions;
	}

	FViewFlowCameraState OrbitEnd(const FViewFlowOrbit& Orbit)
	{
		FViewFlowCameraState State;
		State.Orbit = Orbit;
		return State;
	}
}

BEGIN_DEFINE_SPEC(FViewFlowMathSpec, "ViewFlow.Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void TestNear(const TCHAR* What, const float Actual, const float Expected, const float Tolerance = 1e-4f)
	{
		TestTrue(FString::Printf(TEXT("%s: %.5f is %.5f"), What, Actual, Expected), FMath::IsNearlyEqual(Actual, Expected, Tolerance));
	}

	void TestNearVector(const TCHAR* What, const FVector& Actual, const FVector& Expected, const double Tolerance)
	{
		TestTrue(FString::Printf(TEXT("%s: %s is %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, Tolerance));
	}

	void TestSameRotation(const TCHAR* What, const FQuat& Actual, const FQuat& Expected)
	{
		TestTrue(FString::Printf(TEXT("%s: %s is %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.AngularDistance(Expected) < 1e-4);
	}

END_DEFINE_SPEC(FViewFlowMathSpec)

void FViewFlowMathSpec::Define()
{
	Describe("Ease", [this]()
	{
		It("starts at 0 and ends at 1 for every curve", [this]()
		{
			for (const EViewFlowEase Kind : { EViewFlowEase::Linear, EViewFlowEase::CubicInOut, EViewFlowEase::QuintInOut })
			{
				TestNear(TEXT("start"), ViewFlowMath::Ease(Kind, 0.f), 0.f);
				TestNear(TEXT("end"), ViewFlowMath::Ease(Kind, 1.f), 1.f);
			}
		});

		It("passes through 0.5 at the middle of every curve", [this]()
		{
			for (const EViewFlowEase Kind : { EViewFlowEase::Linear, EViewFlowEase::CubicInOut, EViewFlowEase::QuintInOut })
			{
				TestNear(TEXT("middle"), ViewFlowMath::Ease(Kind, 0.5f), 0.5f);
			}
		});

		It("is slow at the start of the in-out curves", [this]()
		{
			TestNear(TEXT("linear"), ViewFlowMath::Ease(EViewFlowEase::Linear, 0.25f), 0.25f);
			TestNear(TEXT("cubic"), ViewFlowMath::Ease(EViewFlowEase::CubicInOut, 0.25f), 0.0625f);
			TestNear(TEXT("quint"), ViewFlowMath::Ease(EViewFlowEase::QuintInOut, 0.25f), 0.015625f);
			TestNear(TEXT("cubic mirrored"), ViewFlowMath::Ease(EViewFlowEase::CubicInOut, 0.75f), 0.9375f);
		});

		It("clamps U to 0..1", [this]()
		{
			TestNear(TEXT("below"), ViewFlowMath::Ease(EViewFlowEase::QuintInOut, -3.f), 0.f);
			TestNear(TEXT("above"), ViewFlowMath::Ease(EViewFlowEase::QuintInOut, 3.f), 1.f);
		});
	});

	Describe("CoverAt", [this]()
	{
		const FVector2D Window(0.2, 0.8);

		It("holds the start cover before the window", [this, Window]()
		{
			TestNear(TEXT("u 0"), ViewFlowMath::CoverAt(1.f, 0.f, 0.f, Window), 1.f);
			TestNear(TEXT("u 0.1"), ViewFlowMath::CoverAt(1.f, 0.f, 0.1f, Window), 1.f);
		});

		It("holds the end cover after the window", [this, Window]()
		{
			TestNear(TEXT("u 0.9"), ViewFlowMath::CoverAt(1.f, 0.f, 0.9f, Window), 0.f);
			TestNear(TEXT("u 1"), ViewFlowMath::CoverAt(1.f, 0.f, 1.f, Window), 0.f);
		});

		It("is halfway at the middle of the window", [this, Window]()
		{
			TestNear(TEXT("closing"), ViewFlowMath::CoverAt(1.f, 0.f, 0.5f, Window), 0.5f);
			TestNear(TEXT("opening"), ViewFlowMath::CoverAt(0.f, 1.f, 0.5f, Window), 0.5f);
		});

		It("follows the cubic curve inside the window", [this, Window]()
		{
			TestNear(TEXT("quarter of the window"), ViewFlowMath::CoverAt(1.f, 0.f, 0.35f, Window), 0.9375f);
		});
	});

	Describe("IrisRadius", [this]()
	{
		const FVector2D ViewSize(400.0, 300.0);

		It("reaches the farthest corner at Cover 0", [this, ViewSize]()
		{
			TestNear(TEXT("centre in the top-left corner"), ViewFlowMath::IrisRadius(FVector2D(0.0, 0.0), ViewSize, 0.f, 2.f), 500.f);
			TestNear(TEXT("centre in the bottom-right corner"), ViewFlowMath::IrisRadius(FVector2D(400.0, 300.0), ViewSize, 0.f, 2.f), 500.f);
			TestNear(TEXT("centre in the middle"), ViewFlowMath::IrisRadius(FVector2D(200.0, 150.0), ViewSize, 0.f, 2.f), 250.f);
			TestNear(TEXT("centre off-screen"), ViewFlowMath::IrisRadius(FVector2D(-200.0, -150.0), ViewSize, 0.f, 2.f), 750.f);
		});

		It("closes to 0 at Cover 1", [this, ViewSize]()
		{
			TestNear(TEXT("corner"), ViewFlowMath::IrisRadius(FVector2D(0.0, 0.0), ViewSize, 1.f, 2.f), 0.f);
			TestNear(TEXT("middle"), ViewFlowMath::IrisRadius(FVector2D(200.0, 150.0), ViewSize, 1.f, 2.f), 0.f);
			TestNear(TEXT("off-screen"), ViewFlowMath::IrisRadius(FVector2D(-200.0, -150.0), ViewSize, 1.f, 2.f), 0.f);
		});

		It("scales with the uncovered share", [this, ViewSize]()
		{
			TestNear(TEXT("half cover"), ViewFlowMath::IrisRadius(FVector2D(-200.0, -150.0), ViewSize, 0.5f, 2.f), 375.f);
		});

		It("measures an astroid with exponent 2/3", [this, ViewSize]()
		{
			const float Astroid = 2.f / 3.f;
			const FVector2D Middle(200.0, 150.0);
			const float Expected = static_cast<float>(FMath::Pow(FMath::Pow(200.0, 2.0 / 3.0) + FMath::Pow(150.0, 2.0 / 3.0), 1.5));
			TestNear(TEXT("cover 0"), ViewFlowMath::IrisRadius(Middle, ViewSize, 0.f, Astroid), Expected, 0.01f);
			TestNear(TEXT("cover 0 is about 493.3"), Expected, 493.3f, 0.1f);
			TestNear(TEXT("cover 1"), ViewFlowMath::IrisRadius(Middle, ViewSize, 1.f, Astroid), 0.f);
			TestNear(TEXT("cover 0.5"), ViewFlowMath::IrisRadius(Middle, ViewSize, 0.5f, Astroid), Expected * 0.5f, 0.01f);
		});

		It("measures a diamond with exponent 1", [this, ViewSize]()
		{
			TestNear(TEXT("cover 0"), ViewFlowMath::IrisRadius(FVector2D(200.0, 150.0), ViewSize, 0.f, 1.f), 350.f);
		});
	});

	Describe("IrisStageCover", [this]()
	{
		const FVector2D Window(0.2, 0.6);

		It("stays covered until the progress enters the window", [this, Window]()
		{
			TestNear(TEXT("cover 1"), ViewFlowMath::IrisStageCover(1.f, Window), 1.f);
			TestNear(TEXT("progress 0.1"), ViewFlowMath::IrisStageCover(0.9f, Window), 1.f);
		});

		It("opens linearly inside the window", [this, Window]()
		{
			TestNear(TEXT("progress 0.4"), ViewFlowMath::IrisStageCover(0.6f, Window), 0.5f);
		});

		It("is open once the progress leaves the window", [this, Window]()
		{
			TestNear(TEXT("progress 0.7"), ViewFlowMath::IrisStageCover(0.3f, Window), 0.f);
			TestNear(TEXT("cover 0"), ViewFlowMath::IrisStageCover(0.f, Window), 0.f);
		});
	});

	Describe("MenuLightWeight", [this]()
	{
		It("is 0 below the start and 1 above the end", [this]()
		{
			TestNear(TEXT("cover 0"), ViewFlowMath::MenuLightWeight(0.f, 0.2f, 0.9f), 0.f);
			TestNear(TEXT("at the start"), ViewFlowMath::MenuLightWeight(0.2f, 0.2f, 0.9f), 0.f);
			TestNear(TEXT("at the end"), ViewFlowMath::MenuLightWeight(0.9f, 0.2f, 0.9f), 1.f);
			TestNear(TEXT("cover 1"), ViewFlowMath::MenuLightWeight(1.f, 0.2f, 0.9f), 1.f);
		});

		It("is the smoothstep between start and end", [this]()
		{
			TestNear(TEXT("midpoint"), ViewFlowMath::MenuLightWeight(0.55f, 0.2f, 0.9f), 0.5f);
			TestNear(TEXT("a quarter"), ViewFlowMath::MenuLightWeight(0.375f, 0.2f, 0.9f), 0.15625f);
		});

		It("steps at the start when start equals end", [this]()
		{
			TestNear(TEXT("below"), ViewFlowMath::MenuLightWeight(0.4f, 0.5f, 0.5f), 0.f);
			TestNear(TEXT("at"), ViewFlowMath::MenuLightWeight(0.5f, 0.5f, 0.5f), 1.f);
			TestNear(TEXT("above"), ViewFlowMath::MenuLightWeight(0.6f, 0.5f, 0.5f), 1.f);
		});

		It("steps at the start when start is above end", [this]()
		{
			TestNear(TEXT("between end and start"), ViewFlowMath::MenuLightWeight(0.6f, 0.8f, 0.3f), 0.f);
			TestNear(TEXT("at the start"), ViewFlowMath::MenuLightWeight(0.8f, 0.8f, 0.3f), 1.f);
		});
	});

	Describe("MenuLevelTransform", [this]()
	{
		It("equals Home when the subject anchor is the level origin", [this]()
		{
			const FTransform Home(FRotator(0.0, 30.0, 0.0), FVector(1000.0, 2000.0, 0.0));
			const FTransform Level = ViewFlowMath::MenuLevelTransform(FTransform::Identity, Home);
			TestTrue(TEXT("location"), Level.GetLocation().Equals(Home.GetLocation(), 1e-3));
			TestTrue(TEXT("rotation"), Level.Rotator().Equals(Home.Rotator(), 1e-3));
		});

		It("puts the subject anchor of the level on Home", [this]()
		{
			const FTransform Anchor(FRotator(0.0, 90.0, 0.0), FVector(500.0, 0.0, 0.0));
			const FTransform Home(FRotator(0.0, 30.0, 0.0), FVector(1000.0, 2000.0, 0.0));
			const FTransform Level = ViewFlowMath::MenuLevelTransform(Anchor, Home);

			const FTransform AnchorInWorld = Anchor * Level;
			TestTrue(TEXT("location"), AnchorInWorld.GetLocation().Equals(Home.GetLocation(), 1e-3));
			TestNear(TEXT("yaw"), static_cast<float>(AnchorInWorld.Rotator().Yaw), 30.f);
		});
	});

	Describe("Menu scene anchor", [this]()
	{
		It("keeps the location and only the yaw of the subject", [this]()
		{
			const FTransform Anchor = ViewFlowMath::YawOnlyAnchor(FVector(100.0, 200.0, 300.0), FRotator(30.0, 90.0, 45.0));
			TestTrue(TEXT("location"), Anchor.GetLocation().Equals(FVector(100.0, 200.0, 300.0), 1e-3));
			TestTrue(TEXT("rotation"), Anchor.Rotator().Equals(FRotator(0.0, 90.0, 0.0), 1e-3));
		});

		It("carries the old anchor onto the target and keeps offsets relative to it", [this]()
		{
			const FTransform Current(FRotator(0.0, 90.0, 0.0), FVector(100.0, 0.0, 0.0));
			const FTransform Target(FRotator(0.0, 0.0, 0.0), FVector(0.0, 500.0, 0.0));
			const FTransform Delta = ViewFlowMath::RelocationDelta(Current, Target);

			const FTransform AtAnchor = Current * Delta;
			TestTrue(TEXT("anchor location"), AtAnchor.GetLocation().Equals(Target.GetLocation(), 1e-3));
			TestTrue(TEXT("anchor rotation"), AtAnchor.Rotator().Equals(Target.Rotator(), 1e-3));

			// Ahead of the old anchor along its local X (world +Y at yaw 90) ends ahead of the target along its local X (world +X).
			const FTransform Ahead(FRotator(0.0, 90.0, 0.0), FVector(100.0, 10.0, 0.0));
			TestTrue(TEXT("offset"), (Ahead * Delta).GetLocation().Equals(FVector(10.0, 500.0, 0.0), 1e-3));
		});
	});

	Describe("Bell", [this]()
	{
		It("is 0 at both ends and 1 in the middle", [this]()
		{
			TestNear(TEXT("start"), ViewFlowMath::Bell(0.f), 0.f);
			TestNear(TEXT("middle"), ViewFlowMath::Bell(0.5f), 1.f);
			TestNear(TEXT("end"), ViewFlowMath::Bell(1.f), 0.f);
			TestNear(TEXT("quarter"), ViewFlowMath::Bell(0.25f), 0.70710678f);
		});
	});

	Describe("Azimuth delta", [this]()
	{
		It("wraps the shortest delta to [-180, 180)", [this]()
		{
			TestNear(TEXT("0 to 180"), ViewFlowMath::ShortestAzimuthDelta(0.f, 180.f), -180.f);
			TestNear(TEXT("0 to -180"), ViewFlowMath::ShortestAzimuthDelta(0.f, -180.f), -180.f);
			TestNear(TEXT("0 to 179"), ViewFlowMath::ShortestAzimuthDelta(0.f, 179.f), 179.f);
			TestNear(TEXT("0 to 181"), ViewFlowMath::ShortestAzimuthDelta(0.f, 181.f), -179.f);
			TestNear(TEXT("0 to 360"), ViewFlowMath::ShortestAzimuthDelta(0.f, 360.f), 0.f);
			TestNear(TEXT("350 to 10"), ViewFlowMath::ShortestAzimuthDelta(350.f, 10.f), 20.f);
			TestNear(TEXT("10 to 350"), ViewFlowMath::ShortestAzimuthDelta(10.f, 350.f), -20.f);
		});

		It("resolves to the shortest delta without an override", [this]()
		{
			TestNear(TEXT("0 to 10"), ViewFlowMath::ResolveAzimuthDelta(0.f, 10.f, TOptional<float>()), 10.f);
			TestNear(TEXT("10 to 350"), ViewFlowMath::ResolveAzimuthDelta(10.f, 350.f, TOptional<float>()), -20.f);
		});

		It("resolves an override to the equivalent delta closest to it", [this]()
		{
			TestNear(TEXT("0 to 10 override -180"), ViewFlowMath::ResolveAzimuthDelta(0.f, 10.f, TOptional<float>(-180.f)), -350.f);
			TestNear(TEXT("0 to 10 override 90"), ViewFlowMath::ResolveAzimuthDelta(0.f, 10.f, TOptional<float>(90.f)), 10.f);
			TestNear(TEXT("180 to 0 override 180"), ViewFlowMath::ResolveAzimuthDelta(180.f, 0.f, TOptional<float>(180.f)), 180.f);
		});

		It("keeps From + Delta equal to To modulo 360 while both ends move", [this]()
		{
			FViewFlowAzimuthTrack Track{-350.f, 0.f, 10.f};
			TestNear(TEXT("unchanged ends"), ViewFlowMath::TrackAzimuth(Track, 0.f, 10.f).DeltaDeg, Track.DeltaDeg);

			for (int32 Step = 1; Step <= 100; ++Step)
			{
				const float From = 7.f * Step;
				const float To = 10.f - 5.f * Step;
				Track = ViewFlowMath::TrackAzimuth(Track, From, To);
				TestNear(*FString::Printf(TEXT("step %d"), Step), ViewFlowMath::ShortestAzimuthDelta(From + Track.DeltaDeg, To), 0.f, 1e-3f);
			}
		});

		It("is continuous when the ends drift by far more than 180 degrees in total", [this]()
		{
			FViewFlowAzimuthTrack Track{-350.f, 0.f, 10.f};
			for (int32 Step = 1; Step <= 40; ++Step)
			{
				const float Previous = Track.DeltaDeg;
				Track = ViewFlowMath::TrackAzimuth(Track, 7.f * Step, 10.f - 5.f * Step);
				TestNear(*FString::Printf(TEXT("step %d"), Step), Track.DeltaDeg - Previous, -12.f, 1e-3f);
			}
		});
	});

	Describe("TrackRotationArc", [this]()
	{
		It("picks the shortest arc without a previous arc", [this]()
		{
			const FQuat Arc = FQuat(FVector::UpVector, FMath::DegreesToRadians(200.0));
			const FQuat Tracked = ViewFlowMath::TrackRotationArc(TOptional<FQuat>(), Arc);
			TestTrue(TEXT("W >= 0"), Tracked.W >= 0.0);
			TestSameRotation(TEXT("same rotation"), Tracked, Arc);
			TestTrue(TEXT("W >= 0 from the other sign"), ViewFlowMath::TrackRotationArc(TOptional<FQuat>(), Arc * -1.0).W >= 0.0);
		});

		It("keeps the sign of the previous arc", [this]()
		{
			const FQuat Previous = FQuat(FVector::UpVector, FMath::DegreesToRadians(170.0));
			const FQuat Arc = FQuat(FVector::UpVector, FMath::DegreesToRadians(200.0));
			TestTrue(TEXT("shortest form of the arc has the other sign"), (Previous | ViewFlowMath::TrackRotationArc(TOptional<FQuat>(), Arc)) < 0.0);

			const FQuat Tracked = ViewFlowMath::TrackRotationArc(TOptional<FQuat>(Previous), Arc);
			TestTrue(TEXT("dot with previous"), (Tracked | Previous) >= 0.0);
			TestSameRotation(TEXT("same rotation"), Tracked, Arc);
			TestTrue(TEXT("negated input"), (ViewFlowMath::TrackRotationArc(TOptional<FQuat>(Previous), Arc * -1.0) | Previous) >= 0.0);
		});
	});

	Describe("Orbit", [this]()
	{
		It("places the camera on the orbit", [this]()
		{
			TestNearVector(TEXT("forward"), ViewFlowMath::OrbitPosition({0.f, 0.f, 100.f}), FVector(100.0, 0.0, 0.0), 1e-3);
			TestNearVector(TEXT("right"), ViewFlowMath::OrbitPosition({90.f, 0.f, 100.f}), FVector(0.0, 100.0, 0.0), 1e-3);
			TestNearVector(TEXT("up"), ViewFlowMath::OrbitPosition({0.f, 90.f, 100.f}), FVector(0.0, 0.0, 100.0), 1e-3);
			TestNearVector(TEXT("mixed"), ViewFlowMath::OrbitPosition({45.f, 30.f, 200.f}), FVector(122.474487, 122.474487, 100.0), 1e-3);
		});

		It("recovers the orbit from its offset", [this]()
		{
			for (const FViewFlowOrbit& Orbit : { FViewFlowOrbit{-26.f, 26.f, 1400.f}, FViewFlowOrbit{135.f, -40.f, 300.f}, FViewFlowOrbit{170.f, 75.f, 4200.f} })
			{
				const FViewFlowOrbit Back = ViewFlowMath::OrbitFromOffset(ViewFlowMath::OrbitPosition(Orbit));
				TestNear(TEXT("azimuth"), Back.AzimuthDeg, Orbit.AzimuthDeg, 1e-3f);
				TestNear(TEXT("elevation"), Back.ElevationDeg, Orbit.ElevationDeg, 1e-3f);
				TestNear(TEXT("distance"), Back.DistanceCm, Orbit.DistanceCm, 1e-3f);
			}
		});

		It("returns an all-zero orbit for a zero offset", [this]()
		{
			const FViewFlowOrbit Orbit = ViewFlowMath::OrbitFromOffset(FVector::ZeroVector);
			TestNear(TEXT("azimuth"), Orbit.AzimuthDeg, 0.f);
			TestNear(TEXT("elevation"), Orbit.ElevationDeg, 0.f);
			TestNear(TEXT("distance"), Orbit.DistanceCm, 0.f);
		});
	});

	Describe("LookAtRotation", [this]()
	{
		It("points the forward axis at the target", [this]()
		{
			const FVector From(100.0, -50.0, 20.0);
			const FVector Target(400.0, 250.0, 320.0);
			const FQuat Rotation = ViewFlowMath::LookAtRotation(From, Target, 0.f);
			TestNearVector(TEXT("forward"), Rotation.GetForwardVector(), (Target - From).GetSafeNormal(), 1e-5);
			TestTrue(TEXT("horizon stays level"), FMath::Abs(Rotation.GetRightVector().Z) < 1e-5);
			TestTrue(TEXT("up stays up"), Rotation.GetUpVector().Z > 0.0);
		});

		It("pitches towards a target above", [this]()
		{
			const FQuat Rotation = ViewFlowMath::LookAtRotation(FVector::ZeroVector, FVector(100.0, 0.0, 100.0), 0.f);
			TestTrue(TEXT("pitch 45"), Rotation.Rotator().Equals(FRotator(45.0, 0.0, 0.0), 1e-3));
		});

		It("rolls about the forward axis like the roll of a rotator", [this]()
		{
			const FQuat Rotation = ViewFlowMath::LookAtRotation(FVector::ZeroVector, FVector(100.0, 0.0, 0.0), 30.f);
			TestTrue(TEXT("roll 30"), Rotation.Rotator().Equals(FRotator(0.0, 0.0, 30.0), 1e-3));
			TestNearVector(TEXT("forward"), Rotation.GetForwardVector(), FVector::XAxisVector, 1e-5);
		});
	});

	Describe("BlendAnchor", [this]()
	{
		const FTransform A(FRotator(0.0, 0.0, 0.0), FVector(0.0, 0.0, 0.0));
		const FTransform B(FRotator(0.0, 90.0, 0.0), FVector(100.0, 200.0, 0.0));

		It("returns the ends at 0 and 1", [this, A, B]()
		{
			TestNearVector(TEXT("location 0"), ViewFlowMath::BlendAnchor(A, B, 0.f).GetLocation(), A.GetLocation(), 1e-3);
			TestSameRotation(TEXT("rotation 0"), ViewFlowMath::BlendAnchor(A, B, 0.f).GetRotation(), A.GetRotation());
			TestNearVector(TEXT("location 1"), ViewFlowMath::BlendAnchor(A, B, 1.f).GetLocation(), B.GetLocation(), 1e-3);
			TestSameRotation(TEXT("rotation 1"), ViewFlowMath::BlendAnchor(A, B, 1.f).GetRotation(), B.GetRotation());
		});

		It("lerps the location and slerps the rotation in between", [this, A, B]()
		{
			const FTransform Middle = ViewFlowMath::BlendAnchor(A, B, 0.5f);
			TestNearVector(TEXT("location"), Middle.GetLocation(), FVector(50.0, 100.0, 0.0), 1e-3);
			TestTrue(TEXT("yaw 45"), Middle.Rotator().Equals(FRotator(0.0, 45.0, 0.0), 1e-3));
		});
	});

	Describe("BlendCamera", [this]()
	{
		It("reproduces the prototype golden data", [this]()
		{
			for (const FGoldenTransition& Transition : GoldenTransitions())
			{
				const FViewFlowCameraState From = OrbitEnd(Transition.From);
				const FViewFlowCameraState To = OrbitEnd(Transition.To);
				for (const FGoldenSample& Sample : Transition.Samples)
				{
					const FString What = FString::Printf(TEXT("%s u %.2f"), Transition.Name, Sample.U);
					TestNear(*(What + TEXT(" ease")), ViewFlowMath::Ease(Transition.Ease, Sample.U), Sample.Eased, 1e-5f);
					TestNear(*(What + TEXT(" bell")), ViewFlowMath::Bell(Sample.Eased), Sample.Bell, 1e-5f);

					TOptional<FQuat> RotationArc;
					const FViewFlowCameraPose Pose = ViewFlowMath::BlendCamera(From, To, Transition.AzimuthDeltaDeg,
						Transition.ArcDistanceCm, Transition.ArcElevationDeg, Sample.Eased, Sample.Bell, RotationArc);
					TestNearVector(*(What + TEXT(" position")), Pose.LocationCm, Sample.PositionCm, 1e-3);

					const FViewFlowOrbit Orbit = ViewFlowMath::OrbitFromOffset(Pose.LocationCm);
					TestNear(*(What + TEXT(" azimuth")), ViewFlowMath::ShortestAzimuthDelta(Sample.AzimuthDeg, Orbit.AzimuthDeg), 0.f, 1e-3f);
					TestNear(*(What + TEXT(" elevation")), Orbit.ElevationDeg, Sample.ElevationDeg, 1e-3f);
					TestNear(*(What + TEXT(" distance")), Orbit.DistanceCm, Sample.DistanceCm, 1e-3f);
				}
			}
		});

		It("looks at the target and lerps the field of view and off-centre offset", [this]()
		{
			FViewFlowCameraState From = OrbitEnd({0.f, 0.f, 100.f});
			From.HorizontalFovDeg = 60.f;
			From.OffCenter = FVector2D(0.2, 0.0);
			FViewFlowCameraState To = OrbitEnd({0.f, 0.f, 100.f});
			To.TargetCm = FVector(0.0, 200.0, 0.0);
			To.HorizontalFovDeg = 90.f;
			To.OffCenter = FVector2D(0.0, -0.4);

			TOptional<FQuat> RotationArc;
			const FViewFlowCameraPose Pose = ViewFlowMath::BlendCamera(From, To, 0.f, 0.f, 0.f, 0.5f, 0.f, RotationArc);
			TestNearVector(TEXT("location"), Pose.LocationCm, FVector(100.0, 100.0, 0.0), 1e-3);
			TestNearVector(TEXT("forward"), Pose.Rotation.GetForwardVector(), FVector(-1.0, 0.0, 0.0), 1e-5);
			TestNear(TEXT("fov"), Pose.HorizontalFovDeg, 75.f);
			TestNear(TEXT("off-centre x"), static_cast<float>(Pose.OffCenter.X), 0.1f);
			TestNear(TEXT("off-centre y"), static_cast<float>(Pose.OffCenter.Y), -0.2f);
		});

		It("returns the live camera at the end of a live end", [this]()
		{
			const FTransform LivePose(FRotator(-10.0, 120.0, 5.0), FVector(300.0, -200.0, 150.0));
			const FViewFlowCameraState Live = ViewFlowMath::LiveState(LivePose, 70.f, FVector2D(0.05, -0.1));
			const FViewFlowCameraState From = OrbitEnd({-26.f, 26.f, 1400.f});
			const float Delta = ViewFlowMath::ResolveAzimuthDelta(From.Orbit.AzimuthDeg, Live.Orbit.AzimuthDeg, TOptional<float>());

			TOptional<FQuat> RotationArc;
			const FViewFlowCameraPose Pose = ViewFlowMath::BlendCamera(From, Live, Delta, 400.f, 10.f, 1.f, 0.f, RotationArc);
			TestNearVector(TEXT("location"), Pose.LocationCm, LivePose.GetLocation(), 1e-2);
			TestSameRotation(TEXT("rotation"), Pose.Rotation, LivePose.GetRotation());
			TestNear(TEXT("fov"), Pose.HorizontalFovDeg, 70.f);
			TestNear(TEXT("off-centre x"), static_cast<float>(Pose.OffCenter.X), 0.05f);
			TestNear(TEXT("off-centre y"), static_cast<float>(Pose.OffCenter.Y), -0.1f);
		});

		It("returns the live camera at the start of a live end", [this]()
		{
			const FTransform LivePose(FRotator(15.0, -40.0, 0.0), FVector(-500.0, 100.0, 250.0));
			const FViewFlowCameraState Live = ViewFlowMath::LiveState(LivePose, 80.f, FVector2D::ZeroVector);
			const FViewFlowCameraState To = OrbitEnd({90.f, 12.f, 2000.f});
			const float Delta = ViewFlowMath::ResolveAzimuthDelta(Live.Orbit.AzimuthDeg, To.Orbit.AzimuthDeg, TOptional<float>());

			TOptional<FQuat> RotationArc;
			const FViewFlowCameraPose Pose = ViewFlowMath::BlendCamera(Live, To, Delta, 300.f, 6.f, 0.f, 0.f, RotationArc);
			TestNearVector(TEXT("location"), Pose.LocationCm, LivePose.GetLocation(), 1e-2);
			TestSameRotation(TEXT("rotation"), Pose.Rotation, LivePose.GetRotation());
		});

		It("keeps the rotation continuous when the ends are about 180 degrees apart", [this]()
		{
			const FViewFlowCameraState Live = ViewFlowMath::LiveState(FTransform(FRotator::ZeroRotator, FVector(-2000.0, 0.0, 300.0)), 70.f, FVector2D::ZeroVector);
			const FViewFlowCameraState To = OrbitEnd({20.f, 8.f, 4200.f});
			const float Delta = 200.f;

			TOptional<FQuat> RotationArc;
			TOptional<FQuat> PreviousRotation;
			bool bSawPositiveDot = false;
			bool bSawNegativeDot = false;
			double LargestStepDeg = 0.0;
			for (int32 Step = 0; Step <= 400; ++Step)
			{
				const float Eased = Step / 400.f;
				const FViewFlowCameraPose Pose = ViewFlowMath::BlendCamera(Live, To, Delta, 0.f, 0.f, Eased, 0.f, RotationArc);

				const FQuat ToRotation = ViewFlowMath::LookAtRotation(Pose.LocationCm, FVector::ZeroVector, 0.f);
				const double Dot = Live.LiveRotation.GetValue() | ToRotation;
				bSawPositiveDot |= Dot > 0.0;
				bSawNegativeDot |= Dot < 0.0;

				if (PreviousRotation.IsSet())
				{
					LargestStepDeg = FMath::Max(LargestStepDeg, FMath::RadiansToDegrees(Pose.Rotation.AngularDistance(PreviousRotation.GetValue())));
				}
				PreviousRotation = Pose.Rotation;
			}
			TestTrue(TEXT("the dot product of the ends changed sign"), bSawPositiveDot && bSawNegativeDot);
			TestTrue(*FString::Printf(TEXT("largest step %.2f deg"), LargestStepDeg), LargestStepDeg < 3.0);
		});
	});

	Describe("LiveState", [this]()
	{
		It("is an orbit around the anchor that keeps the live rotation", [this]()
		{
			const FTransform LivePose(FRotator(0.0, 30.0, 0.0), FVector(0.0, 0.0, 100.0));
			const FViewFlowCameraState State = ViewFlowMath::LiveState(LivePose, 65.f, FVector2D(0.1, 0.2));
			TestNearVector(TEXT("target"), State.TargetCm, FVector::ZeroVector, 1e-6);
			TestNear(TEXT("distance"), State.Orbit.DistanceCm, 100.f);
			TestNear(TEXT("elevation"), State.Orbit.ElevationDeg, 90.f);
			TestTrue(TEXT("rotation is set"), State.LiveRotation.IsSet());
			TestSameRotation(TEXT("rotation"), State.LiveRotation.Get(FQuat::Identity), LivePose.GetRotation());
			TestNear(TEXT("fov"), State.HorizontalFovDeg, 65.f);
			TestNear(TEXT("off-centre x"), static_cast<float>(State.OffCenter.X), 0.1f);
		});
	});

	Describe("WindowProgress", [this]()
	{
		It("runs linearly from 0 at the start to 1 at the end of the window", [this]()
		{
			TestNear(TEXT("before"), ViewFlowMath::WindowProgress(0.1f, 0.2f, 0.4f), 0.f);
			TestNear(TEXT("start"), ViewFlowMath::WindowProgress(0.2f, 0.2f, 0.4f), 0.f);
			TestNear(TEXT("quarter"), ViewFlowMath::WindowProgress(0.3f, 0.2f, 0.4f), 0.25f);
			TestNear(TEXT("middle"), ViewFlowMath::WindowProgress(0.4f, 0.2f, 0.4f), 0.5f);
			TestNear(TEXT("end"), ViewFlowMath::WindowProgress(0.6f, 0.2f, 0.4f), 1.f);
			TestNear(TEXT("after"), ViewFlowMath::WindowProgress(2.f, 0.2f, 0.4f), 1.f);
		});

		It("steps at the start when the window has no length", [this]()
		{
			TestNear(TEXT("before"), ViewFlowMath::WindowProgress(0.4f, 0.5f, 0.f), 0.f);
			TestNear(TEXT("at"), ViewFlowMath::WindowProgress(0.5f, 0.5f, 0.f), 1.f);
		});
	});

	Describe("FractionWindowProgress", [this]()
	{
		It("reads the window as shares of the duration", [this]()
		{
			const FVector2D Whole(0.0, 1.0);
			TestNear(TEXT("start"), ViewFlowMath::FractionWindowProgress(0.f, 2.f, Whole), 0.f);
			TestNear(TEXT("middle"), ViewFlowMath::FractionWindowProgress(1.f, 2.f, Whole), 0.5f);
			TestNear(TEXT("end"), ViewFlowMath::FractionWindowProgress(2.f, 2.f, Whole), 1.f);
			const FVector2D Inner(0.25, 0.75);
			TestNear(TEXT("inner before"), ViewFlowMath::FractionWindowProgress(0.4f, 2.f, Inner), 0.f);
			TestNear(TEXT("inner middle"), ViewFlowMath::FractionWindowProgress(1.f, 2.f, Inner), 0.5f);
			TestNear(TEXT("inner after"), ViewFlowMath::FractionWindowProgress(1.6f, 2.f, Inner), 1.f);
		});
	});

	Describe("PanelTransitionReveal", [this]()
	{
		It("fades the start end out, the end end in, and keeps a class on both ends at 1", [this]()
		{
			TestNear(TEXT("from"), ViewFlowMath::PanelTransitionReveal(EViewFlowPanelRole::From, 0.75f, 0.25f), 0.75f);
			TestNear(TEXT("to"), ViewFlowMath::PanelTransitionReveal(EViewFlowPanelRole::To, 0.75f, 0.25f), 0.25f);
			TestNear(TEXT("both"), ViewFlowMath::PanelTransitionReveal(EViewFlowPanelRole::Both, 0.75f, 0.25f), 1.f);
			TestNear(TEXT("neither"), ViewFlowMath::PanelTransitionReveal(EViewFlowPanelRole::Neither, 0.75f, 0.25f), 0.f);
		});
	});

	Describe("LayerStateForCover", [this]()
	{
		It("shows only the world layer at cover 0 and only the menu layer at cover 1, without retained rendering", [this]()
		{
			const FViewFlowLayerState Open = ViewFlowMath::LayerStateForCover(0.f);
			TestFalse(TEXT("open retain"), Open.bRetainRendering);
			TestFalse(TEXT("open menu"), Open.bMenuShown);
			TestTrue(TEXT("open world"), Open.bWorldShown);

			const FViewFlowLayerState Covered = ViewFlowMath::LayerStateForCover(1.f);
			TestFalse(TEXT("covered retain"), Covered.bRetainRendering);
			TestTrue(TEXT("covered menu"), Covered.bMenuShown);
			TestFalse(TEXT("covered world"), Covered.bWorldShown);
		});

		It("shows both layers with retained rendering between 0 and 1", [this]()
		{
			for (const float Cover : {0.001f, 0.5f, 0.999f})
			{
				const FViewFlowLayerState Iris = ViewFlowMath::LayerStateForCover(Cover);
				TestTrue(*FString::Printf(TEXT("retain %g"), Cover), Iris.bRetainRendering);
				TestTrue(*FString::Printf(TEXT("menu %g"), Cover), Iris.bMenuShown);
				TestTrue(*FString::Printf(TEXT("world %g"), Cover), Iris.bWorldShown);
			}
		});
	});

	Describe("PanelLayerForCover", [this]()
	{
		It("puts a panel of a covered view in the menu layer and of an open view in the world layer", [this]()
		{
			TestTrue(TEXT("cover 1"), ViewFlowMath::PanelLayerForCover(1.f) == EViewFlowStageLayer::Menu);
			TestTrue(TEXT("cover 0"), ViewFlowMath::PanelLayerForCover(0.f) == EViewFlowStageLayer::World);
		});
	});

	Describe("IsLayerShownAtCover", [this]()
	{
		It("shows the menu layer above cover 0 and the world layer below cover 1", [this]()
		{
			TestTrue(TEXT("menu at 1"), ViewFlowMath::IsLayerShownAtCover(EViewFlowStageLayer::Menu, 1.f));
			TestTrue(TEXT("menu at 0.5"), ViewFlowMath::IsLayerShownAtCover(EViewFlowStageLayer::Menu, 0.5f));
			TestFalse(TEXT("menu at 0"), ViewFlowMath::IsLayerShownAtCover(EViewFlowStageLayer::Menu, 0.f));
			TestFalse(TEXT("world at 1"), ViewFlowMath::IsLayerShownAtCover(EViewFlowStageLayer::World, 1.f));
			TestTrue(TEXT("world at 0.5"), ViewFlowMath::IsLayerShownAtCover(EViewFlowStageLayer::World, 0.5f));
			TestTrue(TEXT("world at 0"), ViewFlowMath::IsLayerShownAtCover(EViewFlowStageLayer::World, 0.f));
		});
	});

	Describe("Stage", [this]()
	{
		const FVector2D Stage16By9(1920.0, 1080.0);
		const FVector2D UltraWide(2560.0, 1080.0);
		const FVector2D Narrow(1440.0, 1080.0);

		It("converts the vertical FOV to the usual 16:9 horizontal FOV at 1920x1080", [this, Stage16By9]()
		{
			const float Usual = FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(40.f) * 0.5f) * 16.f / 9.f));
			TestNear(TEXT("40 against the usual formula"), ViewFlowMath::StageHorizontalFov(40.f, Stage16By9), Usual, 1e-3f);
			TestNear(TEXT("40"), ViewFlowMath::StageHorizontalFov(40.f, Stage16By9), 65.810435f, 1e-3f);
			TestNear(TEXT("60"), ViewFlowMath::StageHorizontalFov(60.f, Stage16By9), 91.492845f, 1e-3f);
		});

		It("widens the FOV on a wider view and keeps the 16:9 stage on a narrower one", [this, UltraWide, Narrow]()
		{
			TestNear(TEXT("2560x1080"), ViewFlowMath::StageHorizontalFov(40.f, UltraWide), 81.571588f, 1e-3f);
			TestNear(TEXT("1440x1080"), ViewFlowMath::StageHorizontalFov(40.f, Narrow), 65.810435f, 1e-3f);
		});

		It("maps the screen offset to the off-centre offset", [this, Stage16By9, UltraWide, Narrow]()
		{
			const FVector2D Offset(0.12, -0.1);
			const FVector2D At16By9 = ViewFlowMath::StageOffCenter(Offset, Stage16By9);
			TestNear(TEXT("1920x1080 x"), static_cast<float>(At16By9.X), -0.24f);
			TestNear(TEXT("1920x1080 y"), static_cast<float>(At16By9.Y), 0.2f);

			const FVector2D AtUltraWide = ViewFlowMath::StageOffCenter(Offset, UltraWide);
			TestNear(TEXT("2560x1080 x"), static_cast<float>(AtUltraWide.X), -0.18f);
			TestNear(TEXT("2560x1080 y"), static_cast<float>(AtUltraWide.Y), 0.2f);

			const FVector2D AtNarrow = ViewFlowMath::StageOffCenter(Offset, Narrow);
			TestNear(TEXT("1440x1080 x"), static_cast<float>(AtNarrow.X), -0.24f);
			TestNear(TEXT("1440x1080 y"), static_cast<float>(AtNarrow.Y), 0.15f);
		});
	});
}

#endif
