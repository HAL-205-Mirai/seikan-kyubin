#include "Misc/AutomationTest.h"

#include "Curves/RichCurve.h"
#include "Delivery/World/ShootingGateMath.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShootingGateMathSpec, "SKKB.Delivery.ShootingGateMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A disc of radius 100 at x = 1000, facing +X. */
	const ShootingGateMath::FDisc Gate{ FVector(1000.0, 0.0, 0.0), FVector::ForwardVector, 100.0 };

	/** A field of 500 round the same gate; centering takes 2 s with a 0.5 s lead and the pull is capped at 10 m/s. */
	const ShootingGateMath::FSnap Snap{ FVector(1000.0, 0.0, 0.0), FVector::ForwardVector, 100.0, 500.0, 2.0, 0.5, 10.0 };

	double Depth(const FVector& Location) const { return ShootingGateMath::FieldDepth(Location, Snap); }

	bool Approaching(const FVector& Location, const FVector& VelocityCmS) const
	{
		return ShootingGateMath::IsApproaching(Location, VelocityCmS, Snap);
	}

	FVector Target(const FVector& Location, const FVector& VelocityCmS) const
	{
		return ShootingGateMath::PullTargetMs(Location, VelocityCmS, Snap);
	}

	void ExpectVector(const TCHAR* What, const FVector& Actual, const FVector& Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s: %s is %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 1.e-6));
	}

	void ExpectBias(const TCHAR* What, const FVector2D& Bias, double Turn, double Pitch)
	{
		TestEqual(*(FString(What) + TEXT(" turn")), Bias.X, Turn, 1.e-6);
		TestEqual(*(FString(What) + TEXT(" pitch")), Bias.Y, Pitch, 1.e-6);
	}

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

	Describe("FieldDepth", [this]()
	{
		It("is 0 at the field's edge and outside it", [this]()
		{
			TestEqual(TEXT("on the edge"), Depth(FVector(1500.0, 0.0, 0.0)), 0.0);
			TestEqual(TEXT("outside, behind"), Depth(FVector(1600.0, 0.0, 0.0)), 0.0);
			TestEqual(TEXT("outside, beside"), Depth(FVector(1000.0, 0.0, 600.0)), 0.0);
		});

		It("rises inward by the distance from the centre to 1 at the opening radius", [this]()
		{
			TestEqual(TEXT("a quarter in"), Depth(FVector(600.0, 0.0, 0.0)), 0.25, 1.e-9);
			TestEqual(TEXT("halfway, off the axis"), Depth(FVector(1000.0, 300.0, 0.0)), 0.5, 1.e-9);
			TestEqual(TEXT("three quarters in"), Depth(FVector(1200.0, 0.0, 0.0)), 0.75, 1.e-9);
			TestEqual(TEXT("at the opening radius"), Depth(FVector(900.0, 0.0, 0.0)), 1.0, 1.e-9);
			TestEqual(TEXT("at the centre"), Depth(FVector(1000.0, 0.0, 0.0)), 1.0, 1.e-9);
		});

		It("is a step at the field's radius when the field is no larger than the opening", [this]()
		{
			ShootingGateMath::FSnap Small = Snap;
			Small.FieldRadiusCm = 50.0;
			TestEqual(TEXT("inside"), ShootingGateMath::FieldDepth(FVector(1040.0, 0.0, 0.0), Small), 1.0);
			TestEqual(TEXT("outside"), ShootingGateMath::FieldDepth(FVector(1060.0, 0.0, 0.0), Small), 0.0);
			Small.FieldRadiusCm = 0.0;
			TestEqual(TEXT("no field at the centre"), ShootingGateMath::FieldDepth(FVector(1000.0, 0.0, 0.0), Small), 0.0);
		});
	});

	Describe("PullStrength", [this]()
	{
		It("reads the depth itself without a curve or with an empty one, clamped to 0-1", [this]()
		{
			const FRichCurve Empty;
			TestEqual(TEXT("no curve"), ShootingGateMath::PullStrength(nullptr, 0.3), 0.3, 1.e-9);
			TestEqual(TEXT("empty curve"), ShootingGateMath::PullStrength(&Empty, 0.3), 0.3, 1.e-9);
			TestEqual(TEXT("above 1"), ShootingGateMath::PullStrength(&Empty, 1.5), 1.0, 1.e-9);
			TestEqual(TEXT("below 0"), ShootingGateMath::PullStrength(nullptr, -0.5), 0.0, 1.e-9);
		});

		It("applies the curve to the depth", [this]()
		{
			FRichCurve Curve;
			Curve.AddKey(0.f, 0.f);
			Curve.AddKey(0.5f, 0.25f);
			Curve.AddKey(1.f, 1.f);
			TestEqual(TEXT("at the edge"), ShootingGateMath::PullStrength(&Curve, 0.0), 0.0, 1.e-6);
			TestEqual(TEXT("halfway"), ShootingGateMath::PullStrength(&Curve, 0.5), 0.25, 1.e-6);
			TestEqual(TEXT("full"), ShootingGateMath::PullStrength(&Curve, 1.0), 1.0, 1.e-6);
		});
	});

	Describe("IsApproaching", [this]()
	{
		It("acts on a ship before the plane unless it leaves faster than 1 m/s", [this]()
		{
			const FVector Before(900.0, 50.0, 0.0);
			TestTrue(TEXT("at rest"), Approaching(Before, FVector::ZeroVector));
			TestTrue(TEXT("moving toward the plane"), Approaching(Before, FVector(500.0, 0.0, 0.0)));
			TestTrue(TEXT("moving parallel to the plane"), Approaching(Before, FVector(0.0, 500.0, 0.0)));
			TestTrue(TEXT("leaving at exactly 1 m/s"), Approaching(Before, FVector(-100.0, 0.0, 0.0)));
			TestFalse(TEXT("leaving at 2 m/s"), Approaching(Before, FVector(-200.0, 0.0, 0.0)));
		});

		It("acts on a ship behind the plane unless it leaves faster than 1 m/s", [this]()
		{
			const FVector Behind(1100.0, 50.0, 0.0);
			TestTrue(TEXT("at rest"), Approaching(Behind, FVector::ZeroVector));
			TestTrue(TEXT("moving toward the plane"), Approaching(Behind, FVector(-500.0, 0.0, 0.0)));
			TestFalse(TEXT("leaving at 2 m/s"), Approaching(Behind, FVector(200.0, 0.0, 0.0)));
		});

		It("acts on a ship on the plane", [this]()
		{
			TestTrue(TEXT("on the plane"), Approaching(FVector(1000.0, 50.0, 0.0), FVector(500.0, 0.0, 0.0)));
		});
	});

	Describe("ApproachCharge", [this]()
	{
		It("rises from 0 where the snap took the ship to 1 on the plane, by the share of the way", [this]()
		{
			TestEqual(TEXT("at the start"), ShootingGateMath::ApproachCharge(2000.0, 2000.0, 1.0), 0.0, 1e-9);
			TestEqual(TEXT("half way"), ShootingGateMath::ApproachCharge(1000.0, 2000.0, 1.0), 0.5, 1e-9);
			TestEqual(TEXT("on the plane"), ShootingGateMath::ApproachCharge(0.0, 2000.0, 1.0), 1.0, 1e-9);
		});

		It("raises the share to the exponent", [this]()
		{
			TestEqual(TEXT("half way, squared"), ShootingGateMath::ApproachCharge(1000.0, 2000.0, 2.0), 0.25, 1e-9);
		});

		It("clamps to 0-1 and is 1 for a start on the plane", [this]()
		{
			TestEqual(TEXT("farther than the start"), ShootingGateMath::ApproachCharge(3000.0, 2000.0, 1.0), 0.0, 1e-9);
			TestEqual(TEXT("past the plane"), ShootingGateMath::ApproachCharge(-100.0, 2000.0, 1.0), 1.0, 1e-9);
			TestEqual(TEXT("start on the plane"), ShootingGateMath::ApproachCharge(0.0, 0.0, 1.0), 1.0, 1e-9);
		});
	});

	Describe("TravelDirection", [this]()
	{
		It("points toward the plane along the axis from either side", [this]()
		{
			ExpectVector(TEXT("before"), ShootingGateMath::TravelDirection(FVector(900.0, 50.0, 0.0), Snap), FVector(1.0, 0.0, 0.0));
			ExpectVector(TEXT("behind"), ShootingGateMath::TravelDirection(FVector(1100.0, 50.0, 0.0), Snap), FVector(-1.0, 0.0, 0.0));
		});
	});

	Describe("PullTargetMs", [this]()
	{
		It("points at the axis with the offset in metres over the centering time, with no suction on the plane", [this]()
		{
			ExpectVector(TEXT("on the plane"), Target(FVector(1000.0, 400.0, -200.0), FVector::ZeroVector), FVector(0.0, -2.0, 1.0));
		});

		It("adds the capped speed toward the plane along the axis from either side", [this]()
		{
			ExpectVector(TEXT("before"), Target(FVector(800.0, 400.0, 0.0), FVector::ZeroVector), FVector(10.0, -2.0, 0.0));
			ExpectVector(TEXT("behind"), Target(FVector(1200.0, 400.0, 0.0), FVector::ZeroVector), FVector(-10.0, -2.0, 0.0));
		});

		It("leads with the lateral velocity: a ship already moving toward the axis gets a smaller or reversed target", [this]()
		{
			ExpectVector(TEXT("moving toward the axis"), Target(FVector(1000.0, 400.0, 0.0), FVector(0.0, -400.0, 0.0)), FVector(0.0, -1.0, 0.0));
			ExpectVector(TEXT("moving toward the axis fast"), Target(FVector(1000.0, 400.0, 0.0), FVector(0.0, -1200.0, 0.0)), FVector(0.0, 1.0, 0.0));
			ExpectVector(TEXT("axial speed is not led"), Target(FVector(1000.0, 400.0, 0.0), FVector(5000.0, 0.0, 0.0)), FVector(0.0, -2.0, 0.0));
		});

		It("caps the lateral part at MaxPullSpeedMs", [this]()
		{
			ExpectVector(TEXT("capped"), Target(FVector(1000.0, 4000.0, 0.0), FVector::ZeroVector), FVector(0.0, -10.0, 0.0));
		});

		It("is zero with a zero cap", [this]()
		{
			ShootingGateMath::FSnap NoCap = Snap;
			NoCap.MaxPullSpeedMs = 0.0;
			TestTrue(TEXT("no cap"), ShootingGateMath::PullTargetMs(FVector(800.0, 400.0, 0.0), FVector::ZeroVector, NoCap).IsZero());
		});
	});

	Describe("AlignBias", [this]()
	{
		const double FiveDeg = FMath::DegreesToRadians(5.0);

		It("turns toward a direction to the right, full at the full error", [this]()
		{
			ExpectBias(TEXT("90 deg right"), ShootingGateMath::AlignBias(FVector::ForwardVector, FVector::RightVector, 0.5, 10.0), 0.5, 0.0);
			ExpectBias(TEXT("90 deg left"), ShootingGateMath::AlignBias(FVector::ForwardVector, -FVector::RightVector, 0.5, 10.0), -0.5, 0.0);
		});

		It("scales a small error by the full error", [this, FiveDeg]()
		{
			const FVector NoseLeft(FMath::Cos(FiveDeg), -FMath::Sin(FiveDeg), 0.0);
			ExpectBias(TEXT("nose 5 deg left"), ShootingGateMath::AlignBias(NoseLeft, FVector::ForwardVector, 0.5, 10.0), 0.25, 0.0);
			const FVector NoseUp(FMath::Cos(FiveDeg), 0.0, FMath::Sin(FiveDeg));
			ExpectBias(TEXT("nose 5 deg up"), ShootingGateMath::AlignBias(NoseUp, FVector::ForwardVector, 0.5, 10.0), 0.0, -0.25);
		});

		It("turns right for an exactly opposite direction", [this]()
		{
			ExpectBias(TEXT("opposite"), ShootingGateMath::AlignBias(-FVector::ForwardVector, FVector::ForwardVector, 0.5, 10.0), 0.5, 0.0);
		});

		It("is zero when AlignAssist is 0 and caps the assist at 0.95", [this]()
		{
			ExpectBias(TEXT("no assist"), ShootingGateMath::AlignBias(FVector::ForwardVector, FVector::RightVector, 0.0, 10.0), 0.0, 0.0);
			ExpectBias(TEXT("assist 2"), ShootingGateMath::AlignBias(FVector::ForwardVector, FVector::RightVector, 2.0, 10.0), 0.95, 0.0);
		});
	});
}

#endif
