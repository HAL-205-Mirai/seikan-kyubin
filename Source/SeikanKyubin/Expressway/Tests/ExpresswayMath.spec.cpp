#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/ExpresswayMath.h"
#include "Misc/AutomationTest.h"

namespace
{
	SKKBExpresswayMath::FShape ExpresswayMathBaseShape()
	{
		SKKBExpresswayMath::FShape Shape;
		Shape.GateACm = FVector(0.0, 0.0, 0.0);
		Shape.GateBCm = FVector(200000.0, 0.0, 0.0);
		Shape.GateRadiusCm = 1500.0;
		Shape.GateFieldRadiusCm = 8000.0;
		Shape.FunnelLengthCm = 0.0;
		Shape.TubeRadiusCm = 1500.0;
		Shape.TubeFieldRadiusCm = 8000.0;
		return Shape;
	}
}

BEGIN_DEFINE_SPEC(FExpresswayMathSpec, "SKKB.Expressway.Math",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
END_DEFINE_SPEC(FExpresswayMathSpec)

void FExpresswayMathSpec::Define()
{
	It("keeps the corridor at the tube radius when the gates are as wide as the tube", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		TestEqual(TEXT("gate A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0), 1500.0);
		TestEqual(TEXT("middle"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 100000.0), 1500.0);
		TestEqual(TEXT("gate B"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 200000.0), 1500.0);
		TestEqual(TEXT("before A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, -1.0), 0.0);
		TestEqual(TEXT("past B"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 200001.0), 0.0);
	});

	It("tapers a wider gate into the tube and mirrors it at gate B", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 10000.0;
		Shape.GateRadiusCm = 3000.0;
		TestEqual(TEXT("gate A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0), 3000.0);
		TestEqual(TEXT("quarter way"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 2500.0), 2625.0);
		TestEqual(TEXT("half way"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 5000.0), 2250.0);
		TestEqual(TEXT("mouth A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 10000.0), 1500.0);
		TestEqual(TEXT("tube"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 100000.0), 1500.0);
		TestEqual(TEXT("mouth B"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 190000.0), 1500.0);
		TestEqual(TEXT("mirrored half way"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 195000.0), 2250.0);
		TestEqual(TEXT("gate B"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 200000.0), 3000.0);
	});

	It("tapers a narrower gate up into the tube", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 10000.0;
		Shape.GateRadiusCm = 1000.0;
		TestEqual(TEXT("gate A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0), 1000.0);
		TestEqual(TEXT("half way"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 5000.0), 1250.0);
		TestEqual(TEXT("mouth"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 10000.0), 1500.0);
		TestEqual(TEXT("gate B"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 200000.0), 1000.0);
	});

	It("clamps a funnel longer than half the length and stays symmetric", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 150000.0;
		Shape.GateRadiusCm = 3000.0;
		TestEqual(TEXT("funnel clamp"), SKKBExpresswayMath::FunnelCm(Shape), 100000.0);
		TestFalse(TEXT("gate finite"), FMath::IsNaN(SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0)));
		TestFalse(TEXT("middle finite"), FMath::IsNaN(SKKBExpresswayMath::ProfileRadiusCm(Shape, 100000.0)));
		TestEqual(TEXT("gate A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0), 3000.0);
		TestEqual(TEXT("midpoint"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 100000.0), 1500.0);
		TestTrue(TEXT("just before the midpoint is wider"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 99999.0) > 1500.0);
		TestTrue(TEXT("just after the midpoint is wider"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 100001.0) > 1500.0);
		for (const double AlongCm : { 0.0, 25000.0, 50000.0, 75000.0, 100000.0 })
		{
			TestEqual(TEXT("symmetric"), SKKBExpresswayMath::ProfileRadiusCm(Shape, AlongCm),
				SKKBExpresswayMath::ProfileRadiusCm(Shape, 200000.0 - AlongCm));
		}
	});

	It("keeps the tube radius at the gate when the funnel is zero and the gate is wider", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 0.0;
		Shape.GateRadiusCm = 3000.0;
		TestEqual(TEXT("funnel"), SKKBExpresswayMath::FunnelCm(Shape), 0.0);
		TestEqual(TEXT("gate A"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0), 1500.0);
		TestEqual(TEXT("middle"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 100000.0), 1500.0);
		TestEqual(TEXT("gate B"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 200000.0), 1500.0);
	});

	It("probes the corridor, its field and the axis outside it", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		const SKKBExpresswayMath::FProbe Centre = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 1000.0, 0.0));
		TestEqual(TEXT("axis"), Centre.Axis, FVector(1.0, 0.0, 0.0));
		TestEqual(TEXT("length"), Centre.LengthCm, 200000.0);
		TestEqual(TEXT("along"), Centre.AlongCm, 100000.0);
		TestEqual(TEXT("closest"), Centre.ClosestCm, FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("offset"), Centre.OffsetCm, FVector(0.0, 1000.0, 0.0));
		TestTrue(TEXT("in corridor"), Centre.bInCorridor);
		TestTrue(TEXT("in field"), Centre.bInField);
		TestTrue(TEXT("in region"), Centre.bInRegion);
		TestEqual(TEXT("depth"), Centre.Depth, 1.0);

		const SKKBExpresswayMath::FProbe Field = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 4750.0, 0.0));
		TestFalse(TEXT("field is outside the corridor"), Field.bInCorridor);
		TestTrue(TEXT("in field"), Field.bInField);
		TestTrue(TEXT("in region"), Field.bInRegion);
		TestEqual(TEXT("half depth"), Field.Depth, 0.5);

		const SKKBExpresswayMath::FProbe Above = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 1600.0));
		TestFalse(TEXT("above the tube is outside the corridor"), Above.bInCorridor);

		const SKKBExpresswayMath::FProbe BeforeA = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 0.0, 0.0));
		TestFalse(TEXT("before A is outside the corridor"), BeforeA.bInCorridor);
		TestTrue(TEXT("before A is in gate A's field"), BeforeA.bInField);
		TestTrue(TEXT("before A is in the region"), BeforeA.bInRegion);

		const SKKBExpresswayMath::FProbe FarBeforeA = SKKBExpresswayMath::Probe(Shape, FVector(-9000.0, 0.0, 0.0));
		TestFalse(TEXT("far before A is outside the corridor"), FarBeforeA.bInCorridor);
		TestFalse(TEXT("far before A is outside the field"), FarBeforeA.bInField);
		TestFalse(TEXT("far before A is outside the region"), FarBeforeA.bInRegion);
	});

	It("lets the funnel widen the corridor for a point beside the tube", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 10000.0;
		Shape.GateRadiusCm = 3000.0;
		TestTrue(TEXT("wider gate"), SKKBExpresswayMath::Probe(Shape, FVector(5000.0, 2000.0, 0.0)).bInCorridor);
		Shape.GateRadiusCm = 1500.0;
		TestFalse(TEXT("tube-wide gate"), SKKBExpresswayMath::Probe(Shape, FVector(5000.0, 2000.0, 0.0)).bInCorridor);
	});

	It("counts a long funnel's corridor as the region even outside both fields", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 50000.0;
		Shape.GateRadiusCm = 3000.0;
		const SKKBExpresswayMath::FProbe Inside = SKKBExpresswayMath::Probe(Shape, FVector(25000.0, 1000.0, 0.0));
		TestTrue(TEXT("in corridor"), Inside.bInCorridor);
		TestFalse(TEXT("outside the fields"), Inside.bInField);
		TestTrue(TEXT("in region"), Inside.bInRegion);
		TestEqual(TEXT("depth"), Inside.Depth, 1.0);
	});

	It("survives both gates at one point without a corridor", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.GateBCm = Shape.GateACm;
		const SKKBExpresswayMath::FProbe AtA = SKKBExpresswayMath::Probe(Shape, FVector(0.0, 0.0, 0.0));
		const SKKBExpresswayMath::FProbe Away = SKKBExpresswayMath::Probe(Shape, FVector(1000.0, 0.0, 0.0));
		for (const SKKBExpresswayMath::FProbe* ProbeValue : { &AtA, &Away })
		{
			TestEqual(TEXT("axis falls back to +X"), ProbeValue->Axis, FVector(1.0, 0.0, 0.0));
			TestFalse(TEXT("axis finite"), ProbeValue->Axis.ContainsNaN());
			TestFalse(TEXT("along finite"), FMath::IsNaN(ProbeValue->AlongCm));
			TestFalse(TEXT("offset finite"), ProbeValue->OffsetCm.ContainsNaN());
			TestFalse(TEXT("closest finite"), ProbeValue->ClosestCm.ContainsNaN());
			TestFalse(TEXT("depth finite"), FMath::IsNaN(ProbeValue->Depth));
			TestFalse(TEXT("no corridor"), ProbeValue->bInCorridor);
		}
	});

	It("reads a field smaller than its radius as a hard edge", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.GateRadiusCm = 0.0;
		Shape.GateFieldRadiusCm = 0.0;
		Shape.TubeFieldRadiusCm = 1000.0;
		const SKKBExpresswayMath::FProbe Inside = SKKBExpresswayMath::Probe(Shape, FVector(-1000.0, 0.0, 0.0));
		TestFalse(TEXT("not in corridor"), Inside.bInCorridor);
		TestTrue(TEXT("inside the tube field"), Inside.bInField);
		TestEqual(TEXT("depth"), Inside.Depth, 1.0);
		const SKKBExpresswayMath::FProbe Outside = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 2000.0, 0.0));
		TestFalse(TEXT("outside the tube field"), Outside.bInField);
		TestEqual(TEXT("no depth"), Outside.Depth, 0.0);
	});

	It("reads negative sizes as zero", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.GateRadiusCm = -1500.0;
		Shape.GateFieldRadiusCm = -8000.0;
		Shape.FunnelLengthCm = -10000.0;
		Shape.TubeRadiusCm = -1500.0;
		Shape.TubeFieldRadiusCm = -8000.0;
		TestEqual(TEXT("funnel"), SKKBExpresswayMath::FunnelCm(Shape), 0.0);
		TestEqual(TEXT("profile"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 0.0), 0.0);
		TestEqual(TEXT("profile middle"), SKKBExpresswayMath::ProfileRadiusCm(Shape, 100000.0), 0.0);
		const SKKBExpresswayMath::FProbe ProbeValue = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 5000.0, 0.0));
		TestFalse(TEXT("outside the region"), ProbeValue.bInRegion);
		TestEqual(TEXT("depth"), ProbeValue.Depth, 0.0);
		TestFalse(TEXT("depth finite"), FMath::IsNaN(ProbeValue.Depth));
	});

	It("approaches in the caps unless the velocity clearly points out of the corridor", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		const SKKBExpresswayMath::FProbe BeforeA = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 0.0, 0.0));
		TestTrue(TEXT("toward the gate"), SKKBExpresswayMath::IsApproaching(BeforeA, FVector(6000.0, 0.0, 0.0)));
		TestTrue(TEXT("at rest"), SKKBExpresswayMath::IsApproaching(BeforeA, FVector::ZeroVector));
		TestTrue(TEXT("sideways"), SKKBExpresswayMath::IsApproaching(BeforeA, FVector(0.0, 3000.0, 0.0)));
		TestTrue(TEXT("slowly away"), SKKBExpresswayMath::IsApproaching(BeforeA, FVector(-50.0, 0.0, 0.0)));
		TestFalse(TEXT("clearly away"), SKKBExpresswayMath::IsApproaching(BeforeA, FVector(-6000.0, 0.0, 0.0)));

		const SKKBExpresswayMath::FProbe Beside = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 5000.0, 0.0));
		TestTrue(TEXT("beside and toward"), SKKBExpresswayMath::IsApproaching(Beside, FVector(6000.0, 0.0, 0.0)));
		TestTrue(TEXT("beside and away"), SKKBExpresswayMath::IsApproaching(Beside, FVector(-6000.0, 0.0, 0.0)));
		TestTrue(TEXT("beside and sideways"), SKKBExpresswayMath::IsApproaching(Beside, FVector(0.0, 3000.0, 0.0)));

		const SKKBExpresswayMath::FProbe PastB = SKKBExpresswayMath::Probe(Shape, FVector(203000.0, 0.0, 0.0));
		TestFalse(TEXT("past B and away"), SKKBExpresswayMath::IsApproaching(PastB, FVector(6000.0, 0.0, 0.0)));
		TestTrue(TEXT("past B at rest"), SKKBExpresswayMath::IsApproaching(PastB, FVector::ZeroVector));
	});

	It("takes the ride direction from the velocity, then from the nose", [this]()
	{
		const FVector Axis(1.0, 0.0, 0.0);
		TestEqual(TEXT("negative axial velocity"), SKKBExpresswayMath::RideSign(Axis, FVector(-5000.0, 0.0, 0.0), FVector(1.0, 0.0, 0.0)), -1);
		TestEqual(TEXT("slow velocity reads the nose"), SKKBExpresswayMath::RideSign(Axis, FVector(50.0, 0.0, 0.0), FVector(-1.0, 0.0, 0.0)), -1);
		TestEqual(TEXT("rest with a sideways nose"), SKKBExpresswayMath::RideSign(Axis, FVector::ZeroVector, FVector(0.0, 1.0, 0.0)), 1);
	});

	It("pushes the stick toward the flow's direction by the nose's yaw and pitch errors", [this]()
	{
		const FVector Nose = FVector::ForwardVector;
		const FVector2D Level = SKKBExpresswayMath::AlignBias(Nose, Nose, 0.5, 10.0);
		TestEqual(TEXT("aligned: no turn"), Level.X, 0.0, 1.0e-9);
		TestEqual(TEXT("aligned: no pitch"), Level.Y, 0.0, 1.0e-9);

		// Flow to the right: a full 90 degree error clamps the push at the assist share.
		const FVector2D Right = SKKBExpresswayMath::AlignBias(Nose, FVector(0.0, 1.0, 0.0), 0.5, 10.0);
		TestEqual(TEXT("flow right: half a stick right"), Right.X, 0.5, 1.0e-9);
		TestEqual(TEXT("flow right: no pitch"), Right.Y, 0.0, 1.0e-9);

		// 5 degrees of error is half of the 10 degree full-error angle, so half of the assist.
		const double FiveDeg = FMath::DegreesToRadians(5.0);
		const FVector2D FiveRight = SKKBExpresswayMath::AlignBias(
			Nose, FVector(FMath::Cos(FiveDeg), FMath::Sin(FiveDeg), 0.0), 0.5, 10.0);
		TestEqual(TEXT("5 degrees right: a quarter stick"), FiveRight.X, 0.25, 1.0e-9);
		TestEqual(TEXT("5 degrees right: no pitch"), FiveRight.Y, 0.0, 1.0e-9);
		const FVector2D FiveUp = SKKBExpresswayMath::AlignBias(
			Nose, FVector(FMath::Cos(FiveDeg), 0.0, FMath::Sin(FiveDeg)), 0.5, 10.0);
		TestEqual(TEXT("5 degrees up: a quarter stick of pitch"), FiveUp.Y, 0.25, 1.0e-9);
		TestEqual(TEXT("5 degrees up: no turn"), FiveUp.X, 0.0, 1.0e-9);

		// An exactly opposite flow reads +180 degrees, so the push is a right turn.
		const FVector2D Opposite = SKKBExpresswayMath::AlignBias(Nose, FVector(-1.0, 0.0, 0.0), 0.5, 10.0);
		TestEqual(TEXT("opposite flow: half a stick right"), Opposite.X, 0.5, 1.0e-9);
		TestEqual(TEXT("opposite flow: no pitch"), Opposite.Y, 0.0, 1.0e-9);
	});

	It("caps the align assist below full stick and stays finite without a horizontal nose", [this]()
	{
		const FVector Nose = FVector::ForwardVector;
		const FVector FlowRight(0.0, 1.0, 0.0);
		TestEqual(TEXT("assist above the cap"), SKKBExpresswayMath::AlignBias(Nose, FlowRight, 2.0, 10.0).X, 0.95, 1.0e-9);
		const FVector2D Off = SKKBExpresswayMath::AlignBias(Nose, FlowRight, 0.0, 10.0);
		TestEqual(TEXT("zero assist: no turn"), Off.X, 0.0, 1.0e-9);
		TestEqual(TEXT("zero assist: no pitch"), Off.Y, 0.0, 1.0e-9);

		// A nose straight up has no horizontal part: the yaw error is zero, never NaN. A zero full-error angle
		// reads as 0.1 degrees rather than dividing by zero.
		const FVector2D Vertical = SKKBExpresswayMath::AlignBias(FVector(0.0, 0.0, 1.0), Nose, 0.5, 0.0);
		TestFalse(TEXT("vertical nose: finite"), Vertical.ContainsNaN());
		TestEqual(TEXT("vertical nose: no turn"), Vertical.X, 0.0, 1.0e-9);
		TestEqual(TEXT("vertical nose: the full pitch push down"), Vertical.Y, -0.5, 1.0e-9);
		const FVector2D ZeroFullError = SKKBExpresswayMath::AlignBias(Nose, FlowRight, 0.5, 0.0);
		TestFalse(TEXT("zero full error: finite"), ZeroFullError.ContainsNaN());
		TestEqual(TEXT("zero full error: still capped at one"), ZeroFullError.X, 0.5, 1.0e-9);
	});

	It("strafes across the flow, flipping right with the flow and falling back to +X up when vertical", [this]()
	{
		const FVector FlowX(1.0, 0.0, 0.0);
		TestEqual(TEXT("full turn slides right (+Y)"),
			SKKBExpresswayMath::StrafeTargetMs(FlowX, 1.f, 0.f, 60.0), FVector(0.0, 60.0, 0.0));
		TestEqual(TEXT("full pitch slides up (+Z)"),
			SKKBExpresswayMath::StrafeTargetMs(FlowX, 0.f, 1.f, 60.0), FVector(0.0, 0.0, 60.0));
		TestEqual(TEXT("half a turn slides at half the speed"),
			SKKBExpresswayMath::StrafeTargetMs(FlowX, 0.5f, 0.f, 60.0), FVector(0.0, 30.0, 0.0));
		// Riding toward -X: up stays +Z, so right (up x flow) is -Y.
		TestEqual(TEXT("a -X flow's right is -Y"),
			SKKBExpresswayMath::StrafeTargetMs(FVector(-1.0, 0.0, 0.0), 1.f, 0.f, 60.0), FVector(0.0, -60.0, 0.0));

		// A vertical flow has no up to take from +Z: +X stands in, and nothing reads NaN.
		const FVector VerticalUp = SKKBExpresswayMath::StrafeTargetMs(FVector(0.0, 0.0, 1.0), 0.f, 1.f, 60.0);
		TestEqual(TEXT("a vertical flow's up falls back to +X"), VerticalUp, FVector(60.0, 0.0, 0.0));
		const FVector VerticalBoth = SKKBExpresswayMath::StrafeTargetMs(FVector(0.0, 0.0, 1.0), 1.f, 1.f, 60.0);
		TestFalse(TEXT("a vertical flow with both axes: finite"), VerticalBoth.ContainsNaN());

		TestEqual(TEXT("a turn above full stick clamps"),
			SKKBExpresswayMath::StrafeTargetMs(FlowX, 2.f, 0.f, 60.0), FVector(0.0, 60.0, 0.0));
	});

	It("centres the pull on the axis line and leads the lateral velocity", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		const SKKBExpresswayMath::FProbe Offset = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 1000.0, 0.0));
		TestEqual(TEXT("at rest"), SKKBExpresswayMath::PullTargetMs(Offset, FVector::ZeroVector, 1.0, 0.3, 30.0), FVector(0.0, -10.0, 0.0));
		TestEqual(TEXT("moving inward"), SKKBExpresswayMath::PullTargetMs(Offset, FVector(0.0, -2000.0, 0.0), 1.0, 0.3, 30.0), FVector(0.0, -4.0, 0.0));

		const SKKBExpresswayMath::FProbe Far = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 5000.0, 0.0));
		TestEqual(TEXT("capped length"), SKKBExpresswayMath::PullTargetMs(Far, FVector::ZeroVector, 1.0, 0.3, 30.0).Size(), 30.0);
	});

	It("draws a ship in a cap toward the corridor without braking at the gate", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		const SKKBExpresswayMath::FProbe BeforeA = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 0.0, 0.0));
		TestEqual(TEXT("before A"), SKKBExpresswayMath::PullTargetMs(BeforeA, FVector::ZeroVector, 1.0, 0.3, 30.0), FVector(30.0, 0.0, 0.0));

		const SKKBExpresswayMath::FProbe NearA = SKKBExpresswayMath::Probe(Shape, FVector(-100.0, 0.0, 0.0));
		TestEqual(TEXT("at the gate"), SKKBExpresswayMath::PullTargetMs(NearA, FVector::ZeroVector, 1.0, 0.3, 30.0), FVector(30.0, 0.0, 0.0));

		const SKKBExpresswayMath::FProbe BeforeASide = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 1000.0, 0.0));
		TestEqual(TEXT("before A and off the axis"), SKKBExpresswayMath::PullTargetMs(BeforeASide, FVector::ZeroVector, 1.0, 0.3, 30.0), FVector(30.0, -10.0, 0.0));

		const SKKBExpresswayMath::FProbe PastB = SKKBExpresswayMath::Probe(Shape, FVector(201000.0, 0.0, 0.0));
		TestEqual(TEXT("past B"), SKKBExpresswayMath::PullTargetMs(PastB, FVector::ZeroVector, 1.0, 0.3, 30.0), FVector(-30.0, 0.0, 0.0));

		const SKKBExpresswayMath::FProbe Offset = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 1000.0, 0.0));
		const FVector ZeroCentering = SKKBExpresswayMath::PullTargetMs(Offset, FVector::ZeroVector, 0.0, 0.3, 30.0);
		TestFalse(TEXT("zero centering is finite"), ZeroCentering.ContainsNaN());
		TestEqual(TEXT("zero centering still caps"), ZeroCentering.Size(), 30.0);
	});

	It("reads the pull strength from the curve, clamped to the unit range", [this]()
	{
		TestEqual(TEXT("null curve reads the depth"), SKKBExpresswayMath::PullStrength(nullptr, 0.3), 0.3);
		FRichCurve Empty;
		TestEqual(TEXT("empty curve reads the depth"), SKKBExpresswayMath::PullStrength(&Empty, 0.3), 0.3);
		FRichCurve Curve;
		Curve.AddKey(0.0f, 0.0f);
		Curve.AddKey(0.5f, 0.25f);
		Curve.AddKey(1.0f, 1.0f);
		TestEqual(TEXT("default keys"), SKKBExpresswayMath::PullStrength(&Curve, 0.5), 0.25);
		TestEqual(TEXT("depth above one"), SKKBExpresswayMath::PullStrength(&Curve, 1.5), 1.0);
		FRichCurve Overshoot;
		Overshoot.AddKey(0.0f, 0.0f);
		Overshoot.AddKey(0.5f, 2.0f);
		Overshoot.AddKey(1.0f, 1.0f);
		TestEqual(TEXT("output above one"), SKKBExpresswayMath::PullStrength(&Overshoot, 0.5), 1.0);
	});

	It("fades at a half-life rate and treats a tiny half-life as 0.01 s", [this]()
	{
		TestEqual(TEXT("half-life"), SKKBExpresswayMath::FadeRateMs2(372.0, 0.3), 859.5025, 1e-4);
		TestEqual(TEXT("zero half-life"), SKKBExpresswayMath::FadeRateMs2(372.0, 0.0), SKKBExpresswayMath::FadeRateMs2(372.0, 0.01), 1e-9);
		TestEqual(TEXT("negative speed"), SKKBExpresswayMath::FadeRateMs2(-5.0, 0.3), 0.0);
	});

	It("is faded at or below the floor plus half a metre per second", [this]()
	{
		TestTrue(TEXT("below the floor"), SKKBExpresswayMath::IsFaded(0.4, 0.0));
		TestFalse(TEXT("above the floor"), SKKBExpresswayMath::IsFaded(60.6, 60.0));
	});

	It("eases a speed out along a smoothstep curve", [this]()
	{
		// 372 m/s over 3 s: the curve holds at the start, halves at the midpoint and reaches zero at the end.
		TestEqual(TEXT("the start"), SKKBExpresswayMath::EaseOutSpeed(372.0, 0.0, 3.0), 372.0, 1.0e-9);
		TestEqual(TEXT("the midpoint is half"), SKKBExpresswayMath::EaseOutSpeed(372.0, 1.5, 3.0), 186.0, 1.0e-9);
		TestEqual(TEXT("a third in: 372 * (1 - 7/27)"), SKKBExpresswayMath::EaseOutSpeed(372.0, 1.0, 3.0),
			372.0 * 20.0 / 27.0, 1.0e-9);
		TestEqual(TEXT("the end"), SKKBExpresswayMath::EaseOutSpeed(372.0, 3.0, 3.0), 0.0, 1.0e-9);
		TestEqual(TEXT("past the end"), SKKBExpresswayMath::EaseOutSpeed(372.0, 4.0, 3.0), 0.0, 1.0e-9);
		TestEqual(TEXT("no duration"), SKKBExpresswayMath::EaseOutSpeed(372.0, 0.0, 0.0), 0.0, 1.0e-9);
		TestEqual(TEXT("a negative duration"), SKKBExpresswayMath::EaseOutSpeed(372.0, 1.0, -1.0), 0.0, 1.0e-9);
	});

	It("tells a path through a gate's opening from one across the wall", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		// Through gate B's opening: the path crosses the plane 150 cm off the axis (opening 1500).
		TestTrue(TEXT("through B's opening"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199000.0, 100.0, 0.0), FVector(201000.0, 200.0, 0.0)));
		// Across the wall first: past the plane the path is already 2500 off the axis, and the crossing is at 1950.
		TestFalse(TEXT("across the wall before B's plane"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199000.0, 1400.0, 0.0), FVector(201000.0, 2500.0, 0.0)));
		// Gate A, mirrored.
		TestTrue(TEXT("through A's opening"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(1000.0, -100.0, 0.0), FVector(-1000.0, -200.0, 0.0)));
		TestFalse(TEXT("across the wall before A's plane"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(1000.0, -1400.0, 0.0), FVector(-1000.0, -2500.0, 0.0)));
		// Still between the planes: no gate was crossed, however far off the axis.
		TestFalse(TEXT("between the planes"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(100000.0, 0.0, 0.0), FVector(100000.0, 5000.0, 0.0)));
		// A crossing exactly on the opening counts as through it.
		TestTrue(TEXT("on the opening's edge"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199000.0, 1500.0, 0.0), FVector(201000.0, 1500.0, 0.0)));
		// A path in three dimensions measures the crossing's distance from the axis, not one coordinate.
		TestFalse(TEXT("off the axis in y and z together"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199000.0, 1100.0, 1100.0), FVector(201000.0, 1100.0, 1100.0)));
		TestTrue(TEXT("inside the opening in y and z together"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199000.0, 1000.0, 1000.0), FVector(201000.0, 1000.0, 1000.0)));
	});

	It("measures the opening at the gate's own radius at a funnelled end", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		Shape.FunnelLengthCm = 10000.0;
		Shape.GateRadiusCm = 1000.0;
		Shape.TubeRadiusCm = 1500.0;
		// The opening is 1000 cm; a crossing at 1200 is inside the tube's radius but outside the opening.
		TestFalse(TEXT("outside the gate's opening, inside the tube radius"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199500.0, 1100.0, 0.0), FVector(200500.0, 1300.0, 0.0)));
		TestTrue(TEXT("inside the gate's opening"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199500.0, 900.0, 0.0), FVector(200500.0, 1000.0, 0.0)));
		// A gate wider than the tube opens wider than it.
		Shape.GateRadiusCm = 3000.0;
		TestTrue(TEXT("a wide gate's opening"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(199500.0, 2500.0, 0.0), FVector(200500.0, 2600.0, 0.0)));
	});

	It("reads a path with no length, or no corridor, from the current point alone", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayMathBaseShape();
		// The previous point is the current one: the path has no direction, so the point itself is the crossing.
		TestTrue(TEXT("past B inside the opening"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(201000.0, 100.0, 0.0), FVector(201000.0, 100.0, 0.0)));
		TestFalse(TEXT("past B outside the opening"), SKKBExpresswayMath::CrossesGateOpening(Shape,
			FVector(201000.0, 2500.0, 0.0), FVector(201000.0, 2500.0, 0.0)));
		// Both gates at one point: no corridor, so no gate to leave through.
		SKKBExpresswayMath::FShape Degenerate = Shape;
		Degenerate.GateBCm = Degenerate.GateACm;
		TestFalse(TEXT("no corridor"), SKKBExpresswayMath::CrossesGateOpening(Degenerate,
			FVector(-1000.0, 0.0, 0.0), FVector(1000.0, 0.0, 0.0)));
	});
}

#endif
