#include "Misc/AutomationTest.h"

#include "Delivery/Presentation/CargoShotPath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoShotPathSpec, "SKKB.Delivery.CargoShotPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A gate at x = 1000 and a planet 9000 further along +X; the ship's forward points along +Y. */
	const FVector Start = FVector(1000.0, 0.0, 0.0);
	const FVector Target = FVector(10000.0, 0.0, 0.0);
	const FVector StartDirection = FVector(0.0, 1.0, 0.0);

	void ExpectVector(const TCHAR* What, const FVector& Actual, const FVector& Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s: %s is %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 1.e-6));
	}

	void ExpectUnit(const TCHAR* What, const FVector& Direction)
	{
		TestEqual(*FString::Printf(TEXT("%s: %s length"), What, *Direction.ToString()), Direction.Size(), 1.0, 1.e-9);
	}

END_DEFINE_SPEC(FCargoShotPathSpec)

void FCargoShotPathSpec::Define()
{
	It("starts at the gate and ends at the planet", [this]()
	{
		const CargoShotPath::FPath Path = CargoShotPath::Make(Start, StartDirection, Target, 0.3f, 0.15f);
		ExpectVector(TEXT("alpha 0"), Path.LocationAt(0.0), Start);
		ExpectVector(TEXT("alpha 1"), Path.LocationAt(1.0), Target);
	});

	It("leaves the gate along StartDirection when LaunchStraightRatio is above 0", [this]()
	{
		const CargoShotPath::FPath Path = CargoShotPath::Make(Start, StartDirection * 4.0, Target, 0.3f, 0.15f);
		ExpectVector(TEXT("tangent at alpha 0"), Path.DirectionAt(0.0), StartDirection);
	});

	It("rises above the straight line in the middle by 3/8 of the curve height when CurveHeightRatio is above 0", [this]()
	{
		const CargoShotPath::FPath Path = CargoShotPath::Make(Start, FVector::ForwardVector, Target, 0.f, 0.2f);
		const FVector Middle = Path.LocationAt(0.5);
		const double Distance = FVector::Distance(Start, Target);
		TestEqual(TEXT("height above the line"), Middle.Z, 3.0 / 8.0 * Distance * 0.2, 1.e-3);
		ExpectVector(TEXT("on the line seen from above"), FVector(Middle.X, Middle.Y, 0.0), FMath::Lerp(Start, Target, 0.5));
	});

	It("is the linear lerp at every alpha with both ratios 0, whatever StartDirection is", [this]()
	{
		const CargoShotPath::FPath Path = CargoShotPath::Make(Start, StartDirection, Target, 0.f, 0.f);
		for (const double Alpha : { 0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0 })
		{
			ExpectVector(*FString::Printf(TEXT("alpha %.2f"), Alpha), Path.LocationAt(Alpha), FMath::Lerp(Start, Target, Alpha));
			ExpectVector(*FString::Printf(TEXT("direction at alpha %.2f"), Alpha), Path.DirectionAt(Alpha), FVector::ForwardVector);
		}
	});

	It("has a unit tangent at the ends and along the way", [this]()
	{
		const CargoShotPath::FPath Path = CargoShotPath::Make(Start, StartDirection, Target, 0.3f, 0.15f);
		for (const double Alpha : { 0.0, 0.2, 0.5, 0.8, 1.0 })
		{
			ExpectUnit(*FString::Printf(TEXT("alpha %.2f"), Alpha), Path.DirectionAt(Alpha));
		}
	});

	It("stays at the gate and points along the chord or world forward for degenerate input", [this]()
	{
		const CargoShotPath::FPath OnTheGate = CargoShotPath::Make(Start, StartDirection, Start, 0.3f, 0.15f);
		ExpectVector(TEXT("location"), OnTheGate.LocationAt(0.5), Start);
		ExpectVector(TEXT("planet on the gate"), OnTheGate.DirectionAt(0.5), FVector::ForwardVector);

		const CargoShotPath::FPath NoDirection = CargoShotPath::Make(Start, FVector::ZeroVector, Target, 0.3f, 0.f);
		ExpectVector(TEXT("no start direction"), NoDirection.DirectionAt(0.0), FVector::ForwardVector);
		ExpectUnit(TEXT("no start direction, middle"), NoDirection.DirectionAt(0.5));
	});

	Describe("LaunchProgress", [this]()
	{
		It("starts at 0 and ends at 1, rising, for any start speed share and exponent", [this]()
		{
			for (const double Share : { 0.0, 0.2, 0.7, 1.0 })
			{
				for (const double Exponent : { 1.0, 2.0, 3.0, 5.5 })
				{
					const FString Case = FString::Printf(TEXT("share %.1f, exponent %.1f"), Share, Exponent);
					TestEqual(*(Case + TEXT(": t 0")), CargoShotPath::LaunchProgress(0.0, Share, Exponent), 0.0, 1.e-12);
					TestEqual(*(Case + TEXT(": t 1")), CargoShotPath::LaunchProgress(1.0, Share, Exponent), 1.0, 1.e-12);
					double Previous = 0.0;
					for (int32 Step = 1; Step <= 100; ++Step)
					{
						const double Progress = CargoShotPath::LaunchProgress(Step / 100.0, Share, Exponent);
						if (!TestTrue(*FString::Printf(TEXT("%s: rises at step %d"), *Case, Step), Progress >= Previous))
						{
							break;
						}
						Previous = Progress;
					}
				}
			}
		});

		It("starts at the start speed share of the average speed", [this]()
		{
			const double Step = 1.e-4;
			for (const double Share : { 0.0, 0.2, 0.7, 1.0 })
			{
				TestEqual(*FString::Printf(TEXT("slope at 0 for share %.1f"), Share),
					CargoShotPath::LaunchProgress(Step, Share, 3.0) / Step, Share, 1.e-3);
			}
		});

		It("is the time share itself with exponent 1", [this]()
		{
			for (const double TimeShare : { 0.0, 0.1, 0.25, 0.5, 0.9, 1.0 })
			{
				TestEqual(*FString::Printf(TEXT("t %.2f"), TimeShare), CargoShotPath::LaunchProgress(TimeShare, 0.3, 1.0), TimeShare, 1.e-12);
			}
		});
	});
}

#endif
