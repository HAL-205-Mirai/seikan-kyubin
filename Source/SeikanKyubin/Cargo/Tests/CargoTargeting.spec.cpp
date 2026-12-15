#include "Misc/AutomationTest.h"

#include "Cargo/CargoTargetingComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoTargetingSpec, "SKKB.Cargo.Targeting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** 1600 x 900 with half size (0.25, 0.25) and corner 0.04: the area is 400 px wide and 225 px high each side, corner 36 px. */
	const FVector2f Viewport = FVector2f(1600.f, 900.f);
	const FVector2f Centre = FVector2f(800.f, 450.f);
	const FVector2f HalfSizeRatio = FVector2f(0.25f, 0.25f);
	const float CornerRatio = 0.04f;

END_DEFINE_SPEC(FCargoTargetingSpec)

void FCargoTargetingSpec::Define()
{
	Describe(TEXT("IsInsideShootArea"), [this]()
	{
		It(TEXT("takes the viewport centre"), [this]()
		{
			TestTrue(TEXT("centre"), CargoTargeting::IsInsideShootArea(Centre, Viewport, HalfSizeRatio, CornerRatio));
		});

		It(TEXT("takes a point on a straight edge and refuses one just past it, on both axes of a wide viewport"), [this]()
		{
			TestTrue(TEXT("on the right edge"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(400.f, 0.f), Viewport, HalfSizeRatio, CornerRatio));
			TestFalse(TEXT("past the right edge"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(401.f, 0.f), Viewport, HalfSizeRatio, CornerRatio));
			TestTrue(TEXT("on the top edge"), CargoTargeting::IsInsideShootArea(Centre - FVector2f(0.f, 225.f), Viewport, HalfSizeRatio, CornerRatio));
			TestFalse(TEXT("past the top edge"), CargoTargeting::IsInsideShootArea(Centre - FVector2f(0.f, 226.f), Viewport, HalfSizeRatio, CornerRatio));
		});

		It(TEXT("refuses the box's corner outside the rounded corner"), [this]()
		{
			TestFalse(TEXT("box corner"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(399.f, 224.f), Viewport, HalfSizeRatio, CornerRatio));
			TestTrue(TEXT("inside the rounding"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(380.f, 205.f), Viewport, HalfSizeRatio, CornerRatio));
		});

		It(TEXT("follows the half-size ratio"), [this]()
		{
			const FVector2f Narrow(0.1f, 0.2f);
			TestTrue(TEXT("on the right edge"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(160.f, 0.f), Viewport, Narrow, 0.f));
			TestFalse(TEXT("past the right edge"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(161.f, 0.f), Viewport, Narrow, 0.f));
			TestTrue(TEXT("on the bottom edge"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(0.f, 180.f), Viewport, Narrow, 0.f));
			TestFalse(TEXT("past the bottom edge"), CargoTargeting::IsInsideShootArea(Centre + FVector2f(0.f, 181.f), Viewport, Narrow, 0.f));
		});
	});

	Describe(TEXT("IsOccluded"), [this]()
	{
		const CargoTargeting::FSphere Target{ FVector(10000.0, 0.0, 0.0), 500.0 };

		It(TEXT("is hidden by a sphere on the line in front of it"), [this, Target]()
		{
			const CargoTargeting::FSphere Between{ FVector(5000.0, 0.0, 0.0), 300.0 };
			TestTrue(TEXT("between"), CargoTargeting::IsOccluded(FVector::ZeroVector, Target, { Between }));
		});

		It(TEXT("is not hidden by a sphere behind it or beside the line"), [this, Target]()
		{
			const CargoTargeting::FSphere Behind{ FVector(20000.0, 0.0, 0.0), 2000.0 };
			const CargoTargeting::FSphere Beside{ FVector(5000.0, 1000.0, 0.0), 300.0 };
			const CargoTargeting::FSphere AtEyeBack{ FVector(-5000.0, 0.0, 0.0), 300.0 };
			TestFalse(TEXT("behind or beside"), CargoTargeting::IsOccluded(FVector::ZeroVector, Target, { Behind, Beside, AtEyeBack }));
		});

		It(TEXT("skips a sphere the eye is inside"), [this, Target]()
		{
			const CargoTargeting::FSphere AroundEye{ FVector(100.0, 0.0, 0.0), 1000.0 };
			TestFalse(TEXT("around the eye"), CargoTargeting::IsOccluded(FVector::ZeroVector, Target, { AroundEye }));
		});
	});

	Describe(TEXT("silhouette"), [this]()
	{
		// 90 degrees across 1920 px: f = 960 px.
		const double FocalPx = 960.0;

		It(TEXT("has the sphere's angular radius on the axis, with f from the horizontal FOV"), [this, FocalPx]()
		{
			const float Radius = CargoTargeting::ProjectedRadiusPx(FVector(10000.0, 0.0, 0.0), 500.0, 90.f, 1920.f);
			TestEqual(TEXT("on axis"), Radius, static_cast<float>(FocalPx * FMath::Tan(FMath::Asin(500.0 / 10000.0))), 0.01f);
		});

		It(TEXT("centres between the silhouette's edge rays off the axis"), [this, FocalPx]()
		{
			// The silhouette's edges along the screen's x axis are the rays at the centre's angle plus and minus the sphere's.
			const FVector ViewPos(10000.0, 6000.0, 0.0);
			const double SphereRadius = 2000.0;
			const double CentreAngle = FMath::Atan(ViewPos.Y / ViewPos.X);
			const double HalfAngle = FMath::Asin(SphereRadius / ViewPos.Size());
			const double OuterEdge = FocalPx * FMath::Tan(CentreAngle + HalfAngle);
			const double InnerEdge = FocalPx * FMath::Tan(CentreAngle - HalfAngle);

			const float Radius = CargoTargeting::ProjectedRadiusPx(ViewPos, SphereRadius, 90.f, 1920.f);
			TestEqual(TEXT("radius is half the span"), Radius, static_cast<float>(0.5 * (OuterEdge - InnerEdge)), 0.01f);

			const FVector2f CentrePx = Centre + FVector2f(static_cast<float>(FocalPx * ViewPos.Y / ViewPos.X), 0.f);
			const FVector2f RingCentre = CargoTargeting::SilhouetteCentrePx(CentrePx, Viewport, ViewPos, SphereRadius);
			TestEqual(TEXT("centre is midway between the edges"), RingCentre.X, Centre.X + static_cast<float>(0.5 * (OuterEdge + InnerEdge)), 0.01f);
			TestEqual(TEXT("centre stays on the row"), RingCentre.Y, Centre.Y, 0.01f);
		});
	});
}

#endif
