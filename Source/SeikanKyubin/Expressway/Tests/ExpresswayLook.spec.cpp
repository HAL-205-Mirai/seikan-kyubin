#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/ExpresswayLook.h"
#include "Expressway/ExpresswayMath.h"
#include "Misc/AutomationTest.h"

namespace
{
	/** The shape the look tests start from: A at the origin, B 2 km along +X, a 30 m gate and tube, no funnel. */
	SKKBExpresswayMath::FShape ExpresswayLookBaseShape()
	{
		SKKBExpresswayMath::FShape Shape;
		Shape.GateACm = FVector(0.0, 0.0, 0.0);
		Shape.GateBCm = FVector(200000.0, 0.0, 0.0);
		Shape.GateRadiusCm = 3000.0;
		Shape.GateFieldRadiusCm = 8000.0;
		Shape.FunnelLengthCm = 0.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.TubeFieldRadiusCm = 8000.0;
		return Shape;
	}
}

BEGIN_DEFINE_SPEC(FExpresswayLookSpec, "SKKB.Expressway.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FExpresswayLookSpec)

void FExpresswayLookSpec::Define()
{
	It("places gate A's front along -axis", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		const FTransform LookGate = SKKBExpresswayLook::WarpGateTransform(Shape, 0);
		TestEqual(TEXT("location"), LookGate.GetLocation(), Shape.GateACm, 1.0e-9);
		TestEqual(TEXT("+Y faces out of the tunnel"), LookGate.GetUnitAxis(EAxis::Y), FVector(-1.0, 0.0, 0.0), 1.0e-9);
		TestEqual(TEXT("+Z is world up"), LookGate.GetUnitAxis(EAxis::Z), FVector(0.0, 0.0, 1.0), 1.0e-9);
		TestEqual(TEXT("scale"), LookGate.GetScale3D(), FVector(3000.0 / 368.0), 1.0e-3);
	});

	It("places gate B's front along +axis", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		const FTransform LookGate = SKKBExpresswayLook::WarpGateTransform(Shape, 1);
		TestEqual(TEXT("location"), LookGate.GetLocation(), Shape.GateBCm, 1.0e-9);
		TestEqual(TEXT("+Y faces out of the tunnel"), LookGate.GetUnitAxis(EAxis::Y), FVector(1.0, 0.0, 0.0), 1.0e-9);
		TestEqual(TEXT("+Z is world up"), LookGate.GetUnitAxis(EAxis::Z), FVector(0.0, 0.0, 1.0), 1.0e-9);
		TestEqual(TEXT("scale"), LookGate.GetScale3D(), FVector(3000.0 / 368.0), 1.0e-3);
	});

	It("falls back to -X at A and +X at B when both gates are at one point", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateBCm = Shape.GateACm;
		const FTransform LookGateA = SKKBExpresswayLook::WarpGateTransform(Shape, 0);
		const FTransform LookGateB = SKKBExpresswayLook::WarpGateTransform(Shape, 1);
		TestEqual(TEXT("A's front is -X"), LookGateA.GetUnitAxis(EAxis::Y), FVector(-1.0, 0.0, 0.0), 1.0e-9);
		TestEqual(TEXT("B's front is +X"), LookGateB.GetUnitAxis(EAxis::Y), FVector(1.0, 0.0, 0.0), 1.0e-9);
		TestFalse(TEXT("A's frame is finite"), LookGateA.ContainsNaN());
		TestFalse(TEXT("B's frame is finite"), LookGateB.ContainsNaN());
	});

	It("keeps a finite frame on a vertical axis", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateBCm = FVector(0.0, 0.0, 200000.0);
		const FTransform LookGate = SKKBExpresswayLook::WarpGateTransform(Shape, 1);
		TestEqual(TEXT("+Y faces out of the tunnel"), LookGate.GetUnitAxis(EAxis::Y), FVector(0.0, 0.0, 1.0), 1.0e-9);
		// A vertical outward leaves nothing of world +Z: SlideFrame's fallback is world +X.
		TestEqual(TEXT("+Z falls back to world +X"), LookGate.GetUnitAxis(EAxis::Z), FVector(1.0, 0.0, 0.0), 1.0e-9);
		TestFalse(TEXT("the frame is finite"), LookGate.ContainsNaN());
	});

	It("keeps gate A's frame on a vertical axis", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateBCm = FVector(0.0, 0.0, 200000.0);
		const FTransform LookGate = SKKBExpresswayLook::WarpGateTransform(Shape, 0);
		TestEqual(TEXT("+Y faces out of the tunnel"), LookGate.GetUnitAxis(EAxis::Y), FVector(0.0, 0.0, -1.0), 1.0e-9);
		TestEqual(TEXT("+Z falls back to world +X"), LookGate.GetUnitAxis(EAxis::Z), FVector(1.0, 0.0, 0.0), 1.0e-9);
		TestFalse(TEXT("the frame is finite"), LookGate.ContainsNaN());
	});

	It("scales to zero at a zero gate radius", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 0.0;
		for (int32 LookGateIndex = 0; LookGateIndex < 2; ++LookGateIndex)
		{
			const FTransform LookGate = SKKBExpresswayLook::WarpGateTransform(Shape, LookGateIndex);
			TestEqual(*FString::Printf(TEXT("gate %d scale"), LookGateIndex), LookGate.GetScale3D(),
				FVector::ZeroVector, 1.0e-9);
			TestFalse(*FString::Printf(TEXT("gate %d finite"), LookGateIndex), LookGate.ContainsNaN());
		}
		// A negative radius has no opening either.
		Shape.GateRadiusCm = -3000.0;
		TestEqual(TEXT("negative radius scale"), SKKBExpresswayLook::WarpGateTransform(Shape, 0).GetScale3D(),
			FVector::ZeroVector, 1.0e-9);
	});

	It("reads 1 on the axis mid-tube and 0 outside the profile", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		TestEqual(TEXT("mid-tube"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 0.0, 0.0),
			8000.0, 1000.0), 1.0, 1.0e-9);
		TestEqual(TEXT("past the wall"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 3001.0, 0.0),
			8000.0, 1000.0), 0.0);
		TestEqual(TEXT("before gate A"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(-10.0, 0.0, 0.0),
			8000.0, 1000.0), 0.0);
		TestEqual(TEXT("past gate B"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(200010.0, 0.0, 0.0),
			8000.0, 1000.0), 0.0);
	});

	It("fades over GateFadeCm at a gate", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// 4000 / 8000 is half the gate fade; the wall factor is 3000 / 1000 clamped to one.
		TestEqual(TEXT("half the gate fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(4000.0, 0.0, 0.0),
			8000.0, 1000.0), 0.5, 1.0e-9);
	});

	It("fades over WallFadeCm at the wall", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// 500 cm short of the 3000 cm profile is half the 1000 cm wall fade.
		TestEqual(TEXT("half the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 2500.0, 0.0),
			8000.0, 1000.0), 0.5, 1.0e-9);
	});

	It("steps at a zero fade", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// At s = 0 both gate fades are at their step edge; a zero fade must not divide 0 by 0.
		TestEqual(TEXT("at gate A"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector::ZeroVector, 0.0, 0.0), 1.0);
		TestEqual(TEXT("a centimetre past gate A"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(1.0, 0.0, 0.0),
			0.0, 0.0), 1.0);
		TestEqual(TEXT("a centimetre short of the wall"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 2999.0, 0.0), 0.0, 0.0), 1.0);
	});

	It("follows the smoothstep between a fade's ends", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// A linear fade would read 0.25 and 0.75 at these points: the smoothstep's eased ends read 0.15625 and
		// 0.84375. The gate and wall fades are sampled away from their midpoints so the curve itself is pinned.
		TestEqual(TEXT("a quarter of the gate fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(2000.0, 0.0, 0.0), 8000.0, 1000.0), 0.15625, 1.0e-9);
		TestEqual(TEXT("three quarters of the gate fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(6000.0, 0.0, 0.0), 8000.0, 1000.0), 0.84375, 1.0e-9);
		TestEqual(TEXT("a quarter of the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(100000.0, 2750.0, 0.0), 8000.0, 1000.0), 0.15625, 1.0e-9);
		TestEqual(TEXT("three quarters of the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(100000.0, 2250.0, 0.0), 8000.0, 1000.0), 0.84375, 1.0e-9);
	});

	It("fades at gate B and multiplies the factors", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		TestEqual(TEXT("half the gate fade at B"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(196000.0, 0.0, 0.0), 8000.0, 1000.0), 0.5, 1.0e-9);
		TestEqual(TEXT("half the gate fade and half the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(4000.0, 2500.0, 0.0), 8000.0, 1000.0), 0.25, 1.0e-9);
	});

	It("reads 0 with no drawable length", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateBCm = Shape.GateACm;
		TestEqual(TEXT("both gates at one point"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector::ZeroVector, 0.0, 0.0), 0.0);
		Shape.GateBCm = FVector(0.5, 0.0, 0.0);
		TestEqual(TEXT("half a centimetre apart"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector::ZeroVector, 0.0, 0.0), 0.0);
	});

	It("keeps the funnels when the funnel clamps to half", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.FunnelLengthCm = 150000.0;
		// A wider gate than the tube, so the taper (not just the tube) decides the profile.
		Shape.GateRadiusCm = 6000.0;
		TestEqual(TEXT("the funnel clamps to half the length"), SKKBExpresswayMath::FunnelCm(Shape), 100000.0);
		TestEqual(TEXT("mid-tube"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 0.0, 0.0),
			8000.0, 1000.0), 1.0, 1.0e-9);
		// The clamp puts the funnel's mouth on the midpoint, where the profile is the tube's 3000: 2500 cm is
		// 500 cm short of it, half a wall fade inside.
		TestEqual(TEXT("half the wall fade at the funnel's mouth"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 2500.0, 0.0), 8000.0, 1000.0), 0.5, 1.0e-9);
		// Half way up the taper the profile is the mean of 6000 and 3000, 4500 cm: 4000 cm is half a wall fade in.
		TestEqual(TEXT("half the wall fade in the taper"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(50000.0, 4000.0, 0.0), 8000.0, 1000.0), 0.5, 1.0e-9);
	});
}

#endif
