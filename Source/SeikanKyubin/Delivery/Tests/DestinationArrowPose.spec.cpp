#include "Misc/AutomationTest.h"

#include "Delivery/Presentation/DestinationArrowPose.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDestinationArrowPoseSpec, "SKKB.Delivery.DestinationArrowPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FDestinationArrowPoseSpec)

void FDestinationArrowPoseSpec::Define()
{
	It("points the arrow's X axis along the direction in camera space", [this]()
	{
		struct FNamedDirection
		{
			const TCHAR* Name;
			FVector Direction;
		};
		const FNamedDirection Directions[] = {
			{ TEXT("ahead"), FVector(5000.0, 0.0, 0.0) },
			{ TEXT("right"), FVector(0.0, 300.0, 0.0) },
			{ TEXT("up"), FVector(0.0, 0.0, 70.0) },
			{ TEXT("behind"), FVector(-1.0, 0.0, 0.0) },
			{ TEXT("ahead, left and below"), FVector(400.0, -300.0, -200.0) },
		};
		for (const FNamedDirection& Entry : Directions)
		{
			const FVector ArrowX = DestinationArrowPose::ArrowRotation(Entry.Direction).GetAxisX();
			TestTrue(*FString::Printf(TEXT("%s: X axis %s"), Entry.Name, *ArrowX.ToString()), ArrowX.Equals(Entry.Direction.GetSafeNormal(), 1e-4));
		}
	});

	It("puts the forward ray straight ahead at the depth", [this]()
	{
		const FVector Point = DestinationArrowPose::PointAtDepth(FVector::ForwardVector, 200.f);
		TestTrue(*FString::Printf(TEXT("point %s"), *Point.ToString()), Point.Equals(FVector(200.0, 0.0, 0.0), 1e-3));
	});

	It("keeps a slanted ray's point on the plane at the depth, not at that distance", [this]()
	{
		const FVector Ray = FVector(2.0, 1.0, -0.5).GetSafeNormal();
		const FVector Point = DestinationArrowPose::PointAtDepth(Ray, 200.f);
		TestTrue(*FString::Printf(TEXT("point %s"), *Point.ToString()), Point.Equals(FVector(200.0, 100.0, -50.0), 1e-3));
	});

	It("tilts nothing at elevation 0", [this]()
	{
		const FVector Directions[] = { FVector(5000.0, 0.0, 0.0), FVector(0.0, 300.0, 0.0), FVector(400.0, -300.0, -200.0) };
		for (const FVector& Direction : Directions)
		{
			const FQuat Tilted = DestinationArrowPose::TiltedArrowRotation(Direction, 0.f);
			TestTrue(*FString::Printf(TEXT("%s"), *Direction.ToString()), Tilted.Equals(DestinationArrowPose::ArrowRotation(Direction), 1e-4));
		}
	});

	It("pitches a forward arrow down by the elevation", [this]()
	{
		const FVector ArrowX = DestinationArrowPose::TiltedArrowRotation(FVector::ForwardVector, 35.f).GetAxisX();
		const double Radians = FMath::DegreesToRadians(35.0);
		TestTrue(*FString::Printf(TEXT("X axis %s"), *ArrowX.ToString()),
			ArrowX.Equals(FVector(FMath::Cos(Radians), 0.0, -FMath::Sin(Radians)), 1e-4));
	});

	It("keeps a right-pointing arrow pointing right", [this]()
	{
		const FVector ArrowX = DestinationArrowPose::TiltedArrowRotation(FVector::RightVector, 35.f).GetAxisX();
		TestTrue(*FString::Printf(TEXT("X axis %s"), *ArrowX.ToString()), ArrowX.Equals(FVector::RightVector, 1e-4));
	});

	It("does not roll the arrow: its top stays toward the camera's up", [this]()
	{
		const FVector Directions[] = { FVector(0.0, 300.0, 0.0), FVector(0.0, -1.0, 0.0), FVector(400.0, -300.0, -200.0), FVector(-100.0, 50.0, 0.0) };
		for (const FVector& Direction : Directions)
		{
			const FVector ArrowTop = DestinationArrowPose::TiltedArrowRotation(Direction, 35.f).GetAxisZ();
			const FVector ArrowSide = DestinationArrowPose::TiltedArrowRotation(Direction, 35.f).GetAxisY();
			TestTrue(*FString::Printf(TEXT("%s: top %s, side %s"), *Direction.ToString(), *ArrowTop.ToString(), *ArrowSide.ToString()),
				ArrowTop.Z > 0.0 && FMath::IsNearlyZero(ArrowSide.Z, 1e-4));
		}
	});
}

#endif
