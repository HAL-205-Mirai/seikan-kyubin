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

	Describe(TEXT("ProjectedRadiusPx"), [this]()
	{
		It(TEXT("is f R / (d - R) on the axis, with f from the horizontal FOV"), [this]()
		{
			// 90 degrees across 1920 px: f = 960 px.
			const float Radius = CargoTargeting::ProjectedRadiusPx(FVector(10000.0, 0.0, 0.0), 500.0, 90.f, 1920.f);
			TestEqual(TEXT("on axis"), Radius, 960.f * 500.f / 9500.f, 0.01f);
		});

		It(TEXT("grows off the axis"), [this]()
		{
			const float OnAxis = CargoTargeting::ProjectedRadiusPx(FVector(10000.0, 0.0, 0.0), 500.0, 90.f, 1920.f);
			const float OffAxis = CargoTargeting::ProjectedRadiusPx(FVector(10000.0, 4000.0, 2000.0), 500.0, 90.f, 1920.f);
			TestTrue(TEXT("off axis is larger"), OffAxis > OnAxis);
		});
	});
}

#endif
