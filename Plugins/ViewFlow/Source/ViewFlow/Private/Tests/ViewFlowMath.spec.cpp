#include "Misc/AutomationTest.h"

#include "ViewFlowMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowMathSpec, "ViewFlow.Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void TestNear(const TCHAR* What, const float Actual, const float Expected)
	{
		TestTrue(FString::Printf(TEXT("%s: %.5f is %.5f"), What, Actual, Expected), FMath::IsNearlyEqual(Actual, Expected, 1e-4f));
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
			TestNear(TEXT("centre in the top-left corner"), ViewFlowMath::IrisRadius(FVector2D(0.0, 0.0), ViewSize, 0.f), 500.f);
			TestNear(TEXT("centre in the bottom-right corner"), ViewFlowMath::IrisRadius(FVector2D(400.0, 300.0), ViewSize, 0.f), 500.f);
			TestNear(TEXT("centre in the middle"), ViewFlowMath::IrisRadius(FVector2D(200.0, 150.0), ViewSize, 0.f), 250.f);
			TestNear(TEXT("centre off-screen"), ViewFlowMath::IrisRadius(FVector2D(-200.0, -150.0), ViewSize, 0.f), 750.f);
		});

		It("closes to 0 at Cover 1", [this, ViewSize]()
		{
			TestNear(TEXT("corner"), ViewFlowMath::IrisRadius(FVector2D(0.0, 0.0), ViewSize, 1.f), 0.f);
			TestNear(TEXT("middle"), ViewFlowMath::IrisRadius(FVector2D(200.0, 150.0), ViewSize, 1.f), 0.f);
			TestNear(TEXT("off-screen"), ViewFlowMath::IrisRadius(FVector2D(-200.0, -150.0), ViewSize, 1.f), 0.f);
		});

		It("scales with the uncovered share", [this, ViewSize]()
		{
			TestNear(TEXT("half cover"), ViewFlowMath::IrisRadius(FVector2D(-200.0, -150.0), ViewSize, 0.5f), 375.f);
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
}

#endif
