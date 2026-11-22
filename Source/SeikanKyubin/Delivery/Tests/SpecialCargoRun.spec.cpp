#include "Misc/AutomationTest.h"

#include "Delivery/SpecialCargoRun.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSpecialCargoRunSpec, "SKKB.Delivery.SpecialCargoRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FSpecialCargoSphere PickupSphere{ FVector(1000.0, 0.0, 0.0), 100.0 };

END_DEFINE_SPEC(FSpecialCargoRunSpec)

void FSpecialCargoRunSpec::Define()
{
	Describe("SegmentHitsSphere", [this]()
	{
		It("hits a sphere the segment passes through while both ends are outside", [this]()
		{
			TestTrue(TEXT("through"), SpecialCargoRun::SegmentHitsSphere(FVector(800.0, 0.0, 0.0), FVector(1200.0, 0.0, 0.0), PickupSphere));
		});

		It("misses a sphere the segment passes beside", [this]()
		{
			TestFalse(TEXT("beside"), SpecialCargoRun::SegmentHitsSphere(FVector(800.0, 200.0, 0.0), FVector(1200.0, 200.0, 0.0), PickupSphere));
		});

		It("misses a sphere beyond the segment's end", [this]()
		{
			TestFalse(TEXT("short"), SpecialCargoRun::SegmentHitsSphere(FVector(0.0, 0.0, 0.0), FVector(800.0, 0.0, 0.0), PickupSphere));
		});

		It("hits when a zero-length segment sits inside the sphere", [this]()
		{
			TestTrue(TEXT("inside"), SpecialCargoRun::SegmentHitsSphere(FVector(1050.0, 0.0, 0.0), FVector(1050.0, 0.0, 0.0), PickupSphere));
		});
	});

	Describe("PickDistinctPair", [this]()
	{
		It("returns two distinct indices in range", [this]()
		{
			FRandomStream Stream(1234);
			for (int32 Count = 2; Count <= 6; ++Count)
			{
				for (int32 Trial = 0; Trial < 50; ++Trial)
				{
					const TOptional<FSpecialCargoPair> Pair = SpecialCargoRun::PickDistinctPair(Count, Stream);
					if (!TestTrue(TEXT("pair"), Pair.IsSet()))
					{
						return;
					}
					TestNotEqual(TEXT("distinct"), Pair->PickupIndex, Pair->DeliveryIndex);
					TestTrue(TEXT("pickup in range"), Pair->PickupIndex >= 0 && Pair->PickupIndex < Count);
					TestTrue(TEXT("delivery in range"), Pair->DeliveryIndex >= 0 && Pair->DeliveryIndex < Count);
				}
			}
		});

		It("fails for fewer than two candidates", [this]()
		{
			FRandomStream Stream(1234);
			TestFalse(TEXT("zero"), SpecialCargoRun::PickDistinctPair(0, Stream).IsSet());
			TestFalse(TEXT("one"), SpecialCargoRun::PickDistinctPair(1, Stream).IsSet());
		});
	});
}

#endif
