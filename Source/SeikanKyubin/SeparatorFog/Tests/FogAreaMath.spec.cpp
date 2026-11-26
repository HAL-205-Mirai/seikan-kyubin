#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Expressway/ExpresswayLook.h"
#include "SeparatorFog/FogAreaMath.h"

BEGIN_DEFINE_SPEC(FFogAreaMathSpec, "SKKB.SeparatorFog.Area",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	FogAreaMath::FShape Make(const EFogAreaShape Kind) const
	{
		FogAreaMath::FShape Shape;
		Shape.Kind = Kind;
		Shape.ExtentCm = FVector(6000.0, 2000.0, 1500.0);
		Shape.RingRadiusCm = 4000.0;
		Shape.TubeRadiusCm = 1200.0;
		return Shape;
	}

	const FVector AreaOrigin = FVector(100000.0, 0.0, 0.0);
	static constexpr double Reach = 1000.0;

	FogAreaMath::FCorridor AlongX(const double Y, const double StartX = 90000.0, const double EndX = 110000.0) const
	{
		FogAreaMath::FCorridor Corridor;
		Corridor.StartCm = FVector(StartX, Y, 0.0);
		Corridor.EndCm = FVector(EndX, Y, 0.0);
		Corridor.TubeRadiusCm = 500.0;
		Corridor.GateRadiusCm = 300.0;
		return Corridor;
	}

	/** A 200 m tunnel along +X from the origin: 30 m tube, 50 m gates, 50 m funnels with the default bell. */
	SKKBExpresswayMath::FShape FunnelledShape() const
	{
		SKKBExpresswayMath::FShape Shape;
		Shape.GateACm = FVector::ZeroVector;
		Shape.GateBCm = FVector(20000.0, 0.0, 0.0);
		Shape.TubeRadiusCm = 3000.0;
		Shape.GateRadiusCm = 5000.0;
		Shape.FunnelLengthCm = 5000.0;
		return Shape;
	}

	static constexpr double BellFlare = 3.0;

	FogAreaMath::FCorridor CorridorOf(const SKKBExpresswayMath::FShape& Shape, const double FlarePower) const
	{
		FogAreaMath::FCorridor Corridor;
		Corridor.StartCm = Shape.GateACm;
		Corridor.EndCm = Shape.GateBCm;
		Corridor.TubeRadiusCm = Shape.TubeRadiusCm;
		Corridor.GateRadiusCm = Shape.GateRadiusCm;
		Corridor.FunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
		Corridor.FlarePower = FlarePower;
		return Corridor;
	}

	int32 CountThroughBox(const TArray<FogAreaMath::FCorridor>& Corridors, const FQuat& Rotation = FQuat::Identity) const
	{
		return FogAreaMath::CorridorsThroughArea(Make(EFogAreaShape::Box), AreaOrigin, Rotation, Corridors, Reach).Num();
	}
END_DEFINE_SPEC(FFogAreaMathSpec)

void FFogAreaMathSpec::Define()
{
	It("measures a box from its faces", [this]()
	{
		const FogAreaMath::FShape Box = Make(EFogAreaShape::Box);
		TestEqual(TEXT("centre"), FogAreaMath::SignedDistance(Box, FVector::ZeroVector), -1500.0, 0.01);
		TestEqual(TEXT("on a face"), FogAreaMath::SignedDistance(Box, FVector(6000.0, 0.0, 0.0)), 0.0, 0.01);
		TestEqual(TEXT("past a face"), FogAreaMath::SignedDistance(Box, FVector(0.0, 2500.0, 0.0)), 500.0, 0.01);
		TestEqual(TEXT("past a corner"), FogAreaMath::SignedDistance(Box, FVector(6300.0, 2400.0, 1500.0)), 500.0, 0.01);
	});

	It("measures an ellipsoid from its surface", [this]()
	{
		const FogAreaMath::FShape Sphere = Make(EFogAreaShape::Sphere);
		TestTrue(TEXT("centre is inside"), FogAreaMath::SignedDistance(Sphere, FVector::ZeroVector) < -1000.0);
		TestEqual(TEXT("on the long axis"), FogAreaMath::SignedDistance(Sphere, FVector(6000.0, 0.0, 0.0)), 0.0, 1.0);
		TestEqual(TEXT("on the short axis"), FogAreaMath::SignedDistance(Sphere, FVector(0.0, 0.0, -1500.0)), 0.0, 1.0);
		TestEqual(TEXT("past the short axis"), FogAreaMath::SignedDistance(Sphere, FVector(0.0, 0.0, 2000.0)), 500.0, 1.0);
		TestTrue(TEXT("a box corner is outside"), FogAreaMath::SignedDistance(Sphere, FVector(6000.0, 2000.0, 1500.0)) > 0.0);
	});

	It("measures a donut from its tube, with a hole in the middle", [this]()
	{
		const FogAreaMath::FShape Donut = Make(EFogAreaShape::Donut);
		TestEqual(TEXT("middle of the tube"), FogAreaMath::SignedDistance(Donut, FVector(0.0, 4000.0, 0.0)), -1200.0, 0.01);
		TestEqual(TEXT("centre of the hole"), FogAreaMath::SignedDistance(Donut, FVector::ZeroVector), 2800.0, 0.01);
		TestEqual(TEXT("top of the tube"), FogAreaMath::SignedDistance(Donut, FVector(4000.0, 0.0, 1200.0)), 0.0, 0.01);
		TestEqual(TEXT("outside the ring"), FogAreaMath::SignedDistance(Donut, FVector(-5700.0, 0.0, 0.0)), 500.0, 0.01);
	});

	It("bounds every shape with a box that holds all of it and touches it", [this]()
	{
		for (const EFogAreaShape Kind : { EFogAreaShape::Box, EFogAreaShape::Sphere, EFogAreaShape::Donut })
		{
			const FogAreaMath::FShape Shape = Make(Kind);
			const FVector Half = FogAreaMath::BoundsHalfExtent(Shape);
			int32 InsidePoints = 0;
			bool bAllInsideBounds = true;
			for (int32 X = -14; X <= 14; ++X) for (int32 Y = -14; Y <= 14; ++Y) for (int32 Z = -14; Z <= 14; ++Z)
			{
				const FVector Point = FVector(X, Y, Z) * 500.0;
				if (FogAreaMath::SignedDistance(Shape, Point) > 0.0) continue;
				++InsidePoints;
				bAllInsideBounds &= FMath::Abs(Point.X) <= Half.X + 0.01 && FMath::Abs(Point.Y) <= Half.Y + 0.01 && FMath::Abs(Point.Z) <= Half.Z + 0.01;
			}
			const FString Name = StaticEnum<EFogAreaShape>()->GetNameStringByValue(int64(Kind));
			TestTrue(Name + TEXT(": has an inside"), InsidePoints > 50);
			TestTrue(Name + TEXT(": the box holds the shape"), bAllInsideBounds);
			TestTrue(Name + TEXT(": the box touches the shape on X"), FogAreaMath::SignedDistance(Shape, FVector(Half.X + 100.0, 0.0, 0.0)) < 150.0);
			TestTrue(Name + TEXT(": the box touches the shape on Z"),
				FogAreaMath::SignedDistance(Shape, FVector(Kind == EFogAreaShape::Donut ? Shape.RingRadiusCm : 0.0, 0.0, Half.Z + 100.0)) < 150.0);
		}
	});

	It("finds overlapping bounds and leaves separate ones alone", [this]()
	{
		const FogAreaMath::FShape Box = Make(EFogAreaShape::Box);
		const FQuat Level = FQuat::Identity;
		TestTrue(TEXT("same place"), FogAreaMath::BoundsOverlap(Box, AreaOrigin, Level, Box, AreaOrigin, Level));
		// Half-sizes along X: 6000 + 6000.
		TestTrue(TEXT("11000 apart on X"), FogAreaMath::BoundsOverlap(Box, AreaOrigin, Level, Box, AreaOrigin + FVector(11000.0, 0.0, 0.0), Level));
		TestFalse(TEXT("13000 apart on X"), FogAreaMath::BoundsOverlap(Box, AreaOrigin, Level, Box, AreaOrigin + FVector(13000.0, 0.0, 0.0), Level));
		TestFalse(TEXT("5000 apart on Y"), FogAreaMath::BoundsOverlap(Box, AreaOrigin, Level, Box, AreaOrigin + FVector(0.0, 5000.0, 0.0), Level));
	});

	It("tests the bounds in each area's own axes", [this]()
	{
		// Two long, thin boxes side by side along the diagonal: their world-aligned boxes overlap, the turned boxes do not.
		FogAreaMath::FShape Plate = Make(EFogAreaShape::Box);
		Plate.ExtentCm = FVector(10000.0, 500.0, 500.0);
		const FQuat Diagonal(FVector::UpVector, UE_DOUBLE_HALF_PI * 0.5);
		const FVector Beside = Diagonal.GetAxisY() * 3000.0;
		TestFalse(TEXT("1000 cm gap across the diagonal"), FogAreaMath::BoundsOverlap(Plate, AreaOrigin, Diagonal, Plate, AreaOrigin + Beside, Diagonal));
		TestTrue(TEXT("one turned across the other"),
			FogAreaMath::BoundsOverlap(Plate, AreaOrigin, Diagonal, Plate, AreaOrigin + Beside, FQuat(FVector::UpVector, -UE_DOUBLE_HALF_PI * 0.5)));
	});

	It("finds the overlap of CloudFog_A and CloudFog_B in L_SolarSystem", [this]()
	{
		FogAreaMath::FShape A = Make(EFogAreaShape::Box);
		A.ExtentCm = FVector(52000.0, 119000.0, 60000.0);
		FogAreaMath::FShape B = Make(EFogAreaShape::Box);
		B.ExtentCm = FVector(52000.0, 188000.0, 65000.0);
		TestTrue(TEXT("overlap"), FogAreaMath::BoundsOverlap(A, FVector(148000.0, 0.0, 0.0), FQuat::Identity,
			B, FVector(75559.0, 129579.0, 0.0), FQuat(FVector::UpVector, FMath::DegreesToRadians(59.75))));
	});

	It("measures a corridor's wall from the tube", [this]()
	{
		const FogAreaMath::FCorridor Corridor = CorridorOf(FunnelledShape(), BellFlare);
		TestEqual(TEXT("on the axis"), FogAreaMath::CorridorWallDistance(Corridor, FVector(10000.0, 0.0, 0.0)), -3000.0, 0.01);
		TestEqual(TEXT("on the wall"), FogAreaMath::CorridorWallDistance(Corridor, FVector(10000.0, 0.0, 3000.0)), 0.0, 0.01);
		TestEqual(TEXT("outside the wall"), FogAreaMath::CorridorWallDistance(Corridor, FVector(10000.0, 4000.0, 0.0)), 1000.0, 0.01);
	});

	It("follows the drawn funnel flare at both gates", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = FunnelledShape();
		const FogAreaMath::FCorridor Corridor = CorridorOf(Shape, BellFlare);
		for (const double AlongCm : { 0.0, 1000.0, 2500.0, 4000.0, 17500.0, 19500.0, 20000.0 })
		{
			const double DrawnRadiusCm = SKKBExpresswayLook::LookProfileRadiusCm(Shape, AlongCm, BellFlare);
			TestEqual(FString::Printf(TEXT("%.0f cm along"), AlongCm),
				FogAreaMath::CorridorWallDistance(Corridor, FVector(AlongCm, 0.0, 8000.0)), 8000.0 - DrawnRadiusCm, 0.01);
		}
	});

	It("rounds the clear zone past a gate onto the gate's opening", [this]()
	{
		const FogAreaMath::FCorridor Corridor = CorridorOf(FunnelledShape(), BellFlare);
		TestEqual(TEXT("in front of the opening"), FogAreaMath::CorridorWallDistance(Corridor, FVector(-1000.0, 0.0, 2000.0)), 1000.0, 0.01);
		TestEqual(TEXT("beside the opening"), FogAreaMath::CorridorWallDistance(Corridor, FVector(-1000.0, 8000.0, 0.0)), FMath::Sqrt(3000.0 * 3000.0 + 1000.0 * 1000.0), 0.01);
		TestEqual(TEXT("past gate B"), FogAreaMath::CorridorWallDistance(Corridor, FVector(21500.0, 0.0, 0.0)), 1500.0, 0.01);
	});

	It("keeps the tube radius to the gates without a funnel", [this]()
	{
		SKKBExpresswayMath::FShape Shape = FunnelledShape();
		Shape.FunnelLengthCm = 0.0;
		const FogAreaMath::FCorridor Corridor = CorridorOf(Shape, BellFlare);
		TestEqual(TEXT("at gate A"), FogAreaMath::CorridorWallDistance(Corridor, FVector(0.0, 4000.0, 0.0)), 1000.0, 0.01);
		TestEqual(TEXT("past gate A"), FogAreaMath::CorridorWallDistance(Corridor, FVector(-1000.0, 4000.0, 0.0)), FMath::Sqrt(2.0) * 1000.0, 0.01);
	});

	It("keeps a corridor that crosses the area", [this]()
	{
		TestEqual(TEXT("through the centre"), CountThroughBox({ AlongX(0.0) }), 1);
	});

	It("keeps a corridor beside the area only within its radius plus the reach", [this]()
	{
		// Bounds Y 2000 + radius 500 + reach 1000 = 3500.
		TestEqual(TEXT("3000 to the side"), CountThroughBox({ AlongX(3000.0) }), 1);
		TestEqual(TEXT("5000 to the side"), CountThroughBox({ AlongX(5000.0) }), 0);
	});

	It("keeps a corridor that only starts inside the area, and drops one that stops short of it", [this]()
	{
		TestEqual(TEXT("starts inside"), CountThroughBox({ AlongX(0.0, 100000.0, 150000.0) }), 1);
		TestEqual(TEXT("stops short"), CountThroughBox({ AlongX(0.0, 50000.0, 90000.0) }), 0);
	});

	It("orders the corridors nearest the centre first", [this]()
	{
		const TArray<FogAreaMath::FCorridor> Through = FogAreaMath::CorridorsThroughArea(
			Make(EFogAreaShape::Box), AreaOrigin, FQuat::Identity, { AlongX(1500.0), AlongX(0.0), AlongX(-800.0), AlongX(9000.0) }, Reach);
		if (!TestEqual(TEXT("count"), Through.Num(), 3)) return;
		TestEqual(TEXT("first"), Through[0].StartCm.Y, 0.0);
		TestEqual(TEXT("second"), Through[1].StartCm.Y, -800.0);
		TestEqual(TEXT("third"), Through[2].StartCm.Y, 1500.0);
	});

	It("tests the corridor in the area's own axes", [this]()
	{
		// Turned 90 degrees, the area's long X axis lies along world Y.
		const FQuat Turned(FVector::UpVector, UE_DOUBLE_HALF_PI);
		TestEqual(TEXT("not turned"), CountThroughBox({ AlongX(4000.0) }), 0);
		TestEqual(TEXT("turned"), CountThroughBox({ AlongX(4000.0) }, Turned), 1);
	});

	It("keeps the near steps inside an area and at its surface", [this]()
	{
		TestEqual(TEXT("inside"), FogAreaMath::StepsAtDistance(24.0, 12.0, -500.0, 100000.0), 24.0);
		TestEqual(TEXT("surface"), FogAreaMath::StepsAtDistance(24.0, 12.0, 0.0, 100000.0), 24.0);
	});

	It("falls evenly to the far steps by FarFromCm and stays there", [this]()
	{
		TestEqual(TEXT("halfway"), FogAreaMath::StepsAtDistance(24.0, 12.0, 50000.0, 100000.0), 18.0);
		TestEqual(TEXT("at FarFromCm"), FogAreaMath::StepsAtDistance(24.0, 12.0, 100000.0, 100000.0), 12.0);
		TestEqual(TEXT("beyond"), FogAreaMath::StepsAtDistance(24.0, 12.0, 300000.0, 100000.0), 12.0);
	});

	It("never adds steps, and keeps the near steps when switched off", [this]()
	{
		TestEqual(TEXT("far above near"), FogAreaMath::StepsAtDistance(24.0, 40.0, 100000.0, 100000.0), 24.0);
		TestEqual(TEXT("switched off"), FogAreaMath::StepsAtDistance(24.0, 12.0, 100000.0, 0.0), 24.0);
	});
}

#endif
