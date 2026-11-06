#include "Misc/AutomationTest.h"

#include "Cargo/CargoTargetingComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoTargetingSpec, "SeikanKyubin.Cargo.Targeting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** 1920 x 1080 is twice the 960 x 540 design size: the frame is 360 x 202.5 px each side, corner 28 px. */
	const FVector2f Viewport = FVector2f(1920.f, 1080.f);
	const FVector2f Centre = FVector2f(960.f, 540.f);

END_DEFINE_SPEC(FCargoTargetingSpec)

void FCargoTargetingSpec::Define()
{
	Describe(TEXT("IsInsideAimFrame"), [this]()
	{
		It(TEXT("takes the viewport centre"), [this]()
		{
			TestTrue(TEXT("centre"), CargoTargeting::IsInsideAimFrame(Centre, Viewport));
		});

		It(TEXT("takes a point on a straight edge and refuses one just past it"), [this]()
		{
			TestTrue(TEXT("on the right edge"), CargoTargeting::IsInsideAimFrame(Centre + FVector2f(360.f, 0.f), Viewport));
			TestFalse(TEXT("past the right edge"), CargoTargeting::IsInsideAimFrame(Centre + FVector2f(361.f, 0.f), Viewport));
			TestTrue(TEXT("on the top edge"), CargoTargeting::IsInsideAimFrame(Centre - FVector2f(0.f, 202.5f), Viewport));
		});

		It(TEXT("refuses the box's corner outside the rounded corner"), [this]()
		{
			TestFalse(TEXT("box corner"), CargoTargeting::IsInsideAimFrame(Centre + FVector2f(359.f, 201.f), Viewport));
			TestTrue(TEXT("inside the rounding"), CargoTargeting::IsInsideAimFrame(Centre + FVector2f(350.f, 190.f), Viewport));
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

		It(TEXT("spans the silhouette's edge rays off the axis, centred between them"), [this, FocalPx]()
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

	It(TEXT("is configured to tick in PostUpdateWork"), [this]()
	{
		TestTrue(TEXT("TG_PostUpdateWork"), GetDefault<UCargoTargetingComponent>()->PrimaryComponentTick.TickGroup == TG_PostUpdateWork);
	});
}

#endif
