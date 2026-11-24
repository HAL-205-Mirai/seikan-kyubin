#include "Misc/AutomationTest.h"

#include "Delivery/World/ShootingGateMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShootingGateMathSpec, "SKKB.Delivery.ShootingGateMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A disc of radius 100 at x = 1000, facing +X. */
	const ShootingGateMath::FDisc Gate{ FVector(1000.0, 0.0, 0.0), FVector::ForwardVector, 100.0 };

	void ExpectCrossing(const TCHAR* What, const FVector& From, const FVector& To, EGateCrossing Expected)
	{
		TestEqual(What, static_cast<int32>(ShootingGateMath::Crossing(From, To, Gate)), static_cast<int32>(Expected));
	}

END_DEFINE_SPEC(FShootingGateMathSpec)

void FShootingGateMathSpec::Define()
{
	Describe("Crossing", [this]()
	{
		It("crosses along the axis through the centre", [this]()
		{
			ExpectCrossing(TEXT("along"), FVector(900.0, 0.0, 0.0), FVector(1100.0, 0.0, 0.0), EGateCrossing::AlongAxis);
		});

		It("crosses against the axis the other way", [this]()
		{
			ExpectCrossing(TEXT("against"), FVector(1100.0, 0.0, 0.0), FVector(900.0, 0.0, 0.0), EGateCrossing::AgainstAxis);
		});

		It("crosses on a slant whose plane point is inside the disc", [this]()
		{
			ExpectCrossing(TEXT("slant"), FVector(900.0, -50.0, 20.0), FVector(1100.0, 50.0, 20.0), EGateCrossing::AlongAxis);
		});

		It("misses a plane point outside the radius", [this]()
		{
			ExpectCrossing(TEXT("outside"), FVector(900.0, 150.0, 0.0), FVector(1100.0, 150.0, 0.0), EGateCrossing::None);
		});

		It("counts a plane point exactly on the rim", [this]()
		{
			ExpectCrossing(TEXT("rim"), FVector(900.0, 100.0, 0.0), FVector(1100.0, 100.0, 0.0), EGateCrossing::AlongAxis);
		});

		It("misses a segment that stops before the plane", [this]()
		{
			ExpectCrossing(TEXT("short"), FVector(800.0, 0.0, 0.0), FVector(999.0, 0.0, 0.0), EGateCrossing::None);
		});

		It("never crosses with a segment parallel to the plane, in it or beside it", [this]()
		{
			ExpectCrossing(TEXT("in the plane"), FVector(1000.0, -50.0, 0.0), FVector(1000.0, 50.0, 0.0), EGateCrossing::None);
			ExpectCrossing(TEXT("beside the plane"), FVector(900.0, -50.0, 0.0), FVector(900.0, 50.0, 0.0), EGateCrossing::None);
		});

		It("never crosses with a zero-length segment, even on the plane", [this]()
		{
			ExpectCrossing(TEXT("on the plane"), FVector(1000.0, 0.0, 0.0), FVector(1000.0, 0.0, 0.0), EGateCrossing::None);
			ExpectCrossing(TEXT("off the plane"), FVector(900.0, 0.0, 0.0), FVector(900.0, 0.0, 0.0), EGateCrossing::None);
		});

		It("counts a move that ends on the plane once, not the move that leaves it", [this]()
		{
			ExpectCrossing(TEXT("ends on the plane"), FVector(900.0, 0.0, 0.0), FVector(1000.0, 0.0, 0.0), EGateCrossing::AlongAxis);
			ExpectCrossing(TEXT("leaves the plane"), FVector(1000.0, 0.0, 0.0), FVector(1100.0, 0.0, 0.0), EGateCrossing::None);
		});
	});
}

#endif
