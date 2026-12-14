#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/ExpresswayMath.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Misc/AutomationTest.h"

namespace
{
	/** The ride tests' base shape: 2 km of 15 m tube between 15 m gates, both fields 80 m. */
	SKKBExpresswayMath::FShape ExpresswayRideBaseShape()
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

BEGIN_DEFINE_SPEC(FExpresswayRideSpec, "SKKB.Expressway.Ride",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
END_DEFINE_SPEC(FExpresswayRideSpec)

void FExpresswayRideSpec::Define()
{
	It("rides when free, in the corridor, approaching and unlocked", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 0.0));
		TestTrue(TEXT("in the corridor"), Probe.bInCorridor);
		const bool bApproaching = SKKBExpresswayMath::IsApproaching(Probe, FVector(6000.0, 0.0, 0.0));
		TestTrue(TEXT("approaching"), bApproaching);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Free, Probe,
			bApproaching, /*bHit*/false, /*bReentryLocked*/false), ESKKBExpresswayRide::Riding);
	});

	It("captures when free, in a cap and approaching", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 0.0, 0.0));
		TestTrue(TEXT("in the region"), Probe.bInRegion);
		TestFalse(TEXT("outside the corridor"), Probe.bInCorridor);
		const bool bApproaching = SKKBExpresswayMath::IsApproaching(Probe, FVector::ZeroVector);
		TestTrue(TEXT("a ship at rest approaches"), bApproaching);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Free, Probe,
			bApproaching, false, false), ESKKBExpresswayRide::Captured);
	});

	It("captures when free in the corridor but locked", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Free, Probe,
			true, false, /*bReentryLocked*/true), ESKKBExpresswayRide::Captured);
	});

	It("stays free outside the region", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(-20000.0, 0.0, 0.0));
		TestFalse(TEXT("outside the region"), Probe.bInRegion);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Free, Probe,
			true, false, false), ESKKBExpresswayRide::Free);
	});

	It("stays free in a cap moving away fast", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 0.0, 0.0));
		const bool bApproaching = SKKBExpresswayMath::IsApproaching(Probe, FVector(-6000.0, 0.0, 0.0));
		TestFalse(TEXT("not approaching"), bApproaching);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Free, Probe,
			bApproaching, false, false), ESKKBExpresswayRide::Free);
	});

	It("rides from a long funnel's corridor outside every field", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		Shape.FunnelLengthCm = 50000.0;
		Shape.GateRadiusCm = 3000.0;
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(25000.0, 1000.0, 0.0));
		TestTrue(TEXT("in the corridor"), Probe.bInCorridor);
		TestFalse(TEXT("outside the fields"), Probe.bInField);
		TestTrue(TEXT("in the region"), Probe.bInRegion);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Free, Probe,
			true, false, false), ESKKBExpresswayRide::Riding);
	});

	It("rides from captured in the corridor once unlocked", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Captured, Probe,
			true, false, false), ESKKBExpresswayRide::Riding);
	});

	It("stays captured in the corridor while locked", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Captured, Probe,
			true, false, /*bReentryLocked*/true), ESKKBExpresswayRide::Captured);
	});

	It("stays captured in a field off the corridor", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 2000.0, 0.0));
		TestTrue(TEXT("in the region"), Probe.bInRegion);
		TestFalse(TEXT("outside the corridor"), Probe.bInCorridor);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Captured, Probe,
			true, false, false), ESKKBExpresswayRide::Captured);
	});

	It("frees captured outside the region", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(-20000.0, 0.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Captured, Probe,
			true, false, false), ESKKBExpresswayRide::Free);
	});

	It("captures a riding ship on a hit", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Riding, Probe,
			true, /*bHit*/true, false), ESKKBExpresswayRide::Captured);
	});

	It("takes a hit before the end when both apply", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(205000.0, 0.0, 0.0));
		TestTrue(TEXT("past gate B"), Probe.AlongCm > Probe.LengthCm);
		TestEqual(TEXT("the hit wins"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Riding, Probe,
			true, /*bHit*/true, false), ESKKBExpresswayRide::Captured);
	});

	It("gate-cools a riding ship that passes gate A", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(-3000.0, 0.0, 0.0));
		TestTrue(TEXT("before gate A"), Probe.AlongCm < 0.0);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Riding, Probe,
			true, false, false), ESKKBExpresswayRide::GateCooldown);
	});

	It("gate-cools a riding ship that passes gate B", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(205000.0, 0.0, 0.0));
		TestTrue(TEXT("past gate B"), Probe.AlongCm > Probe.LengthCm);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Riding, Probe,
			true, false, false), ESKKBExpresswayRide::GateCooldown);
	});

	It("captures a riding ship off the corridor", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 2000.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Riding, Probe,
			true, false, false), ESKKBExpresswayRide::Captured);
	});

	It("stays riding in the corridor without a hit", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(100000.0, 0.0, 0.0));
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::Riding, Probe,
			true, false, false), ESKKBExpresswayRide::Riding);
	});

	It("stays gate-cooling in the region", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(205000.0, 0.0, 0.0));
		TestTrue(TEXT("in the region"), Probe.bInRegion);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::GateCooldown, Probe,
			true, false, false), ESKKBExpresswayRide::GateCooldown);
	});

	It("frees a gate-cooling ship outside the region", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayRideBaseShape();
		const SKKBExpresswayMath::FProbe Probe = SKKBExpresswayMath::Probe(Shape, FVector(-20000.0, 0.0, 0.0));
		TestFalse(TEXT("outside the region"), Probe.bInRegion);
		TestEqual(TEXT("state"), SKKBExpresswayMath::NextRide(ESKKBExpresswayRide::GateCooldown, Probe,
			true, false, false), ESKKBExpresswayRide::Free);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
