#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/ExpresswayLook.h"
#include "Expressway/ExpresswayMath.h"
#include "Misc/AutomationTest.h"
#include <limits>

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

	/** The SM_NeonStarGateHK clear opening radius the actor defaults to, cm. */
	constexpr double ExpresswayLookOpeningCm = 371.41;

	/** A shape on no world axis: the gates differ in X, Y and Z; 50 m gate radius, 30 m tube, 130 m funnel. */
	SKKBExpresswayMath::FShape ExpresswayLookSlantedShape()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateACm = FVector(1000.0, 2000.0, 300.0);
		Shape.GateBCm = FVector(301000.0, 152000.0, 80300.0);
		Shape.GateRadiusCm = 5000.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.FunnelLengthCm = 13000.0;
		return Shape;
	}

	/** The actor's default ring size scale: width, thickness, height. */
	FVector ExpresswayLookSizeScale()
	{
		return FVector(0.83, 0.83, 0.82);
	}

	/** A point of the unscaled mesh's XZ plane at an angle from +X toward +Z, in degrees. */
	FVector ExpresswayLookMeshPoint(const double RadiusCm, const double AngleDegrees)
	{
		const double AngleRad = FMath::DegreesToRadians(AngleDegrees);
		return FVector(RadiusCm * FMath::Cos(AngleRad), 0.0, RadiusCm * FMath::Sin(AngleRad));
	}

	/** How far the star outline at AngleDegrees lies off the straight line from one tip to one notch, cm. */
	double ExpresswayLookDistanceToEdgeCm(const double NotchRadiusCm, const double TipDegrees,
		const double NotchDegrees, const double AngleDegrees)
	{
		const FVector Tip = ExpresswayLookMeshPoint(SKKBExpresswayLook::WarpGateStarTipRatio * NotchRadiusCm, TipDegrees);
		const FVector Notch = ExpresswayLookMeshPoint(NotchRadiusCm, NotchDegrees);
		const FVector Point = ExpresswayLookMeshPoint(SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(
			NotchRadiusCm, FMath::DegreesToRadians(AngleDegrees)), AngleDegrees);
		const FVector2D Edge(Notch.X - Tip.X, Notch.Z - Tip.Z);
		const FVector2D FromTip(Point.X - Tip.X, Point.Z - Tip.Z);
		return FMath::Abs(FVector2D::CrossProduct(FromTip, Edge)) / Edge.Size();
	}
}

BEGIN_DEFINE_SPEC(FExpresswayLookSpec, "SKKB.Expressway.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FExpresswayLookSpec)

void FExpresswayLookSpec::Define()
{
	It("clamps the flare exponent", [this]()
	{
		TestEqual(TEXT("below one"), SKKBExpresswayLook::LookFlarePower(0.5), 1.0);
		TestEqual(TEXT("at one"), SKKBExpresswayLook::LookFlarePower(1.0), 1.0);
		TestEqual(TEXT("NaN"), SKKBExpresswayLook::LookFlarePower(std::numeric_limits<double>::quiet_NaN()), 1.0);
		TestEqual(TEXT("normal value"), SKKBExpresswayLook::LookFlarePower(3.0), 3.0);
		const double Inf = std::numeric_limits<double>::infinity();
		TestTrue(TEXT("positive infinity"), SKKBExpresswayLook::LookFlarePower(Inf) == Inf);
	});

	It("scales a replacement opening and falls back for invalid openings", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 5000.0;
		TestEqual(TEXT("500 cm opening"), SKKBExpresswayLook::WarpGateTransform(Shape, 0, 500.0).GetScale3D(), FVector(10.0), 1.0e-6);
		for (double Opening : { 0.0, -1.0, std::numeric_limits<double>::quiet_NaN() })
		{
			TestEqual(TEXT("invalid opening falls back"), SKKBExpresswayLook::WarpGateTransform(Shape, 0, Opening).GetScale3D(), FVector(5000.0 / 368.0), 1.0e-6);
		}
	});

	It("scales each mesh axis by the size scale and reads an invalid component as 1", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 5000.0;
		TestEqual(TEXT("width, thickness, height"),
			SKKBExpresswayLook::WarpGateTransform(Shape, 0, 500.0, FVector(0.5, 2.0, 3.0)).GetScale3D(),
			FVector(5.0, 20.0, 30.0), 1.0e-6);
		const FVector Invalid(0.0, -1.0, std::numeric_limits<double>::quiet_NaN());
		TestEqual(TEXT("invalid components read as 1"),
			SKKBExpresswayLook::WarpGateTransform(Shape, 0, 500.0, Invalid).GetScale3D(), FVector(10.0), 1.0e-6);
	});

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
			8000.0, 1000.0, 3.0), 1.0, 1.0e-9);
		TestEqual(TEXT("past the wall"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 3001.0, 0.0),
			8000.0, 1000.0, 3.0), 0.0);
		TestEqual(TEXT("before gate A"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(-10.0, 0.0, 0.0),
			8000.0, 1000.0, 3.0), 0.0);
		TestEqual(TEXT("past gate B"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(200010.0, 0.0, 0.0),
			8000.0, 1000.0, 3.0), 0.0);
	});

	It("fades over GateFadeCm at a gate", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// 4000 / 8000 is half the gate fade; the wall factor is 3000 / 1000 clamped to one.
		TestEqual(TEXT("half the gate fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(4000.0, 0.0, 0.0),
			8000.0, 1000.0, 3.0), 0.5, 1.0e-9);
	});

	It("fades over WallFadeCm at the wall", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// 500 cm short of the 3000 cm profile is half the 1000 cm wall fade.
		TestEqual(TEXT("half the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 2500.0, 0.0),
			8000.0, 1000.0, 3.0), 0.5, 1.0e-9);
	});

	It("steps at a zero fade", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// At s = 0 both gate fades are at their step edge; a zero fade must not divide 0 by 0.
		TestEqual(TEXT("at gate A"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector::ZeroVector, 0.0, 0.0, 3.0),
			1.0);
		TestEqual(TEXT("a centimetre past gate A"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(1.0, 0.0, 0.0),
			0.0, 0.0, 3.0), 1.0);
		TestEqual(TEXT("a centimetre short of the wall"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 2999.0, 0.0), 0.0, 0.0, 3.0), 1.0);
	});

	It("follows the smoothstep between a fade's ends", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		// A linear fade would read 0.25 and 0.75 at these points: the smoothstep's eased ends read 0.15625 and
		// 0.84375. The gate and wall fades are sampled away from their midpoints so the curve itself is pinned.
		TestEqual(TEXT("a quarter of the gate fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(2000.0, 0.0, 0.0), 8000.0, 1000.0, 3.0), 0.15625, 1.0e-9);
		TestEqual(TEXT("three quarters of the gate fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(6000.0, 0.0, 0.0), 8000.0, 1000.0, 3.0), 0.84375, 1.0e-9);
		TestEqual(TEXT("a quarter of the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(100000.0, 2750.0, 0.0), 8000.0, 1000.0, 3.0), 0.15625, 1.0e-9);
		TestEqual(TEXT("three quarters of the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(100000.0, 2250.0, 0.0), 8000.0, 1000.0, 3.0), 0.84375, 1.0e-9);
	});

	It("fades at gate B and multiplies the factors", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		TestEqual(TEXT("half the gate fade at B"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(196000.0, 0.0, 0.0), 8000.0, 1000.0, 3.0), 0.5, 1.0e-9);
		TestEqual(TEXT("half the gate fade and half the wall fade"), SKKBExpresswayLook::TunnelInsideAmount(Shape,
			FVector(4000.0, 2500.0, 0.0), 8000.0, 1000.0, 3.0), 0.25, 1.0e-9);
	});

	It("reads 0 with no drawable length", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateBCm = Shape.GateACm;
		TestEqual(TEXT("both gates at one point"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector::ZeroVector, 0.0, 0.0, 3.0), 0.0);
		Shape.GateBCm = FVector(0.5, 0.0, 0.0);
		TestEqual(TEXT("half a centimetre apart"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector::ZeroVector, 0.0, 0.0, 3.0), 0.0);
	});

	It("keeps the funnels when the funnel clamps to half", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.FunnelLengthCm = 150000.0;
		// A wider gate than the tube, so the taper (not just the tube) decides the profile.
		Shape.GateRadiusCm = 6000.0;
		TestEqual(TEXT("the funnel clamps to half the length"), SKKBExpresswayMath::FunnelCm(Shape), 100000.0);
		TestEqual(TEXT("mid-tube"), SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 0.0, 0.0),
			8000.0, 1000.0, 3.0), 1.0, 1.0e-9);
		// The clamp puts the funnel's mouth on the midpoint, where the profile is the tube's 3000: 2500 cm is
		// 500 cm short of it, half a wall fade inside.
		TestEqual(TEXT("half the wall fade at the funnel's mouth"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(100000.0, 2500.0, 0.0), 8000.0, 1000.0, 3.0), 0.5,
			1.0e-9);
		// Half way up the clamped funnel (u = 1/2) the look profile with flare 3 is 3000 + 3000/8 = 3375 cm:
		// 2875 cm is 500 cm short of it, half a wall fade inside.
		TestEqual(TEXT("half the wall fade in the taper"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(50000.0, 2875.0, 0.0), 8000.0, 1000.0, 3.0), 0.5,
			1.0e-9);
	});

	It("keeps the look profile where the ride's profile is", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 4000.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.FunnelLengthCm = 10000.0;
		// Every flare meets the gate, the mouth and the straight tube where the gameplay math reads.
		for (const double FlarePower : { 1.0, 3.0, 5.0 })
		{
			for (const double AlongCm : { 0.0, 10000.0, 100000.0, 190000.0, 200000.0 })
			{
				TestEqual(*FString::Printf(TEXT("flare %.0f agrees with the math at %.0f"), FlarePower, AlongCm),
					SKKBExpresswayLook::LookProfileRadiusCm(Shape, AlongCm, FlarePower),
					SKKBExpresswayMath::ProfileRadiusCm(Shape, AlongCm), 1.0e-9);
			}
			TestEqual(*FString::Printf(TEXT("flare %.0f before gate A"), FlarePower),
				SKKBExpresswayLook::LookProfileRadiusCm(Shape, -1.0, FlarePower), 0.0);
			TestEqual(*FString::Printf(TEXT("flare %.0f past gate B"), FlarePower),
				SKKBExpresswayLook::LookProfileRadiusCm(Shape, 200001.0, FlarePower), 0.0);
		}
		// A flare of 1 is the straight taper everywhere, not just at the ends.
		for (const double AlongCm : { 2500.0, 5000.0, 7500.0, 192500.0, 195000.0, 197500.0 })
		{
			TestEqual(*FString::Printf(TEXT("flare 1 at %.0f"), AlongCm),
				SKKBExpresswayLook::LookProfileRadiusCm(Shape, AlongCm, 1.0),
				SKKBExpresswayMath::ProfileRadiusCm(Shape, AlongCm), 1.0e-9);
		}
	});

	It("draws the funnel as a power flare mirrored at gate B", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 4000.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.FunnelLengthCm = 10000.0;
		// R_t + (R_g - R_t)·u^n with u = 1 at the gate and 0 at the mouth. At u = 3/4, 1/2, 1/4 with the default
		// flare 3 the radius is 3421.875, 3125 and 3015.625 cm (the straight taper is 3750, 3500 and 3250).
		TestEqual(TEXT("flare 3, a quarter up funnel A"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 2500.0, 3.0),
			3421.875, 1.0e-6);
		TestEqual(TEXT("flare 3, half way up funnel A"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 5000.0, 3.0),
			3125.0, 1.0e-6);
		TestEqual(TEXT("flare 3, three quarters up funnel A"),
			SKKBExpresswayLook::LookProfileRadiusCm(Shape, 7500.0, 3.0), 3015.625, 1.0e-6);
		TestEqual(TEXT("flare 3, a quarter down funnel B"),
			SKKBExpresswayLook::LookProfileRadiusCm(Shape, 197500.0, 3.0), 3421.875, 1.0e-6);
		TestEqual(TEXT("flare 3, half way down funnel B"),
			SKKBExpresswayLook::LookProfileRadiusCm(Shape, 195000.0, 3.0), 3125.0, 1.0e-6);
		TestEqual(TEXT("flare 3, three quarters down funnel B"),
			SKKBExpresswayLook::LookProfileRadiusCm(Shape, 192500.0, 3.0), 3015.625, 1.0e-6);
		// The gate and the mouth are the same radii whatever the flare.
		for (const double FlarePower : { 1.0, 3.0, 5.0 })
		{
			TestEqual(*FString::Printf(TEXT("flare %.0f at gate A"), FlarePower),
				SKKBExpresswayLook::LookProfileRadiusCm(Shape, 0.0, FlarePower), 4000.0, 1.0e-9);
			TestEqual(*FString::Printf(TEXT("flare %.0f at the mouth"), FlarePower),
				SKKBExpresswayLook::LookProfileRadiusCm(Shape, 10000.0, FlarePower), 3000.0, 1.0e-9);
		}
		// Flare 1 is the straight taper; flare 5 drops faster still; a flare below 1 reads as 1.
		TestEqual(TEXT("flare 1 at a quarter up"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 2500.0, 1.0),
			3750.0, 1.0e-6);
		TestEqual(TEXT("flare 1 half way up"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 5000.0, 1.0), 3500.0,
			1.0e-6);
		TestEqual(TEXT("flare 1 three quarters up"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 7500.0, 1.0),
			3250.0, 1.0e-6);
		TestEqual(TEXT("flare 5 half way up"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 5000.0, 5.0), 3031.25,
			1.0e-6);
		TestEqual(TEXT("a flare below 1 reads as 1"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 5000.0, 0.25),
			3500.0, 1.0e-6);
		// Above flare 1 the drawn wall stays inside the ride's straight edge between the ends.
		TestTrue(TEXT("the flare 3 wall is inside the straight edge"),
			SKKBExpresswayLook::LookProfileRadiusCm(Shape, 2500.0, 3.0) < SKKBExpresswayMath::ProfileRadiusCm(Shape, 2500.0));
	});

	It("reads the tube with no funnel and follows the funnel clamp", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 4000.0;
		Shape.TubeRadiusCm = 3000.0;
		for (const double AlongCm : { 0.0, 100000.0, 200000.0 })
		{
			TestEqual(*FString::Printf(TEXT("no funnel at %.0f"), AlongCm),
				SKKBExpresswayLook::LookProfileRadiusCm(Shape, AlongCm, 3.0), 3000.0, 1.0e-9);
		}

		// A 1500 m funnel clamps to half the 2000 m gates; the flare follows the clamp, not the typed length.
		Shape.FunnelLengthCm = 150000.0;
		Shape.GateRadiusCm = 6000.0;
		TestEqual(TEXT("the funnel clamp"), SKKBExpresswayMath::FunnelCm(Shape), 100000.0);
		// u = 3/4 and 1/2 of the 1000 m clamped funnel with flare 3: 3000 + 3000·u³.
		TestEqual(TEXT("a quarter up the clamped funnel"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 25000.0, 3.0),
			4265.625, 1.0e-6);
		TestEqual(TEXT("half way up the clamped funnel"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 50000.0, 3.0),
			3375.0, 1.0e-6);
		TestEqual(TEXT("flare 1 half way up the clamped funnel"),
			SKKBExpresswayLook::LookProfileRadiusCm(Shape, 50000.0, 1.0), 4500.0, 1.0e-6);
		TestEqual(TEXT("at the clamped mouth"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 100000.0, 3.0), 3000.0,
			1.0e-9);
	});

	It("reads the drawn flare in the tunnel's inside amount", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 4000.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.FunnelLengthCm = 10000.0;
		// At u = 3/4 the flare-3 wall is at 3421.875 cm where the ride's edge is 3750: a point 3600 cm off the axis
		// is inside the ride's corridor and outside the drawn wall, so the amount follows the drawing.
		TestEqual(TEXT("outside the drawn wall, inside the ride's"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(2500.0, 3600.0, 0.0), 0.0, 0.0, 3.0), 0.0);
		// The same point with flare 1 is inside the straight edge: the flare itself decides.
		TestEqual(TEXT("the same point with flare 1"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(2500.0, 3600.0, 0.0), 0.0, 0.0, 1.0), 1.0);
		// Inside the flare-3 wall the amount is on.
		TestEqual(TEXT("inside the drawn wall"),
			SKKBExpresswayLook::TunnelInsideAmount(Shape, FVector(2500.0, 3400.0, 0.0), 0.0, 0.0, 3.0), 1.0);
	});

	It("keeps a non-integer flare finite at the funnel ends", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ExpresswayLookBaseShape();
		Shape.GateRadiusCm = 4000.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.FunnelLengthCm = 10000.0;
		// Flare 2.5 at both ends and just past the mouths: u is clamped to [0, 1] before the power, so a rounded
		// negative u can never reach Pow and turn the radius into NaN.
		for (const double AlongCm : { 0.0, 10000.0, 10001.0, 189999.0, 190000.0, 190001.0, 200000.0 })
		{
			TestFalse(*FString::Printf(TEXT("the radius at %.0f is not NaN"), AlongCm),
				FMath::IsNaN(SKKBExpresswayLook::LookProfileRadiusCm(Shape, AlongCm, 2.5)));
		}
		TestEqual(TEXT("the gate radius at flare 2.5"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 0.0, 2.5),
			4000.0, 1.0e-9);
		TestEqual(TEXT("the mouth radius at flare 2.5"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 10000.0, 2.5),
			3000.0, 1.0e-9);
		TestEqual(TEXT("just past the A mouth"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 10001.0, 2.5), 3000.0,
			1.0e-9);
		TestEqual(TEXT("the B mouth radius at flare 2.5"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 190000.0, 2.5),
			3000.0, 1.0e-9);
		TestEqual(TEXT("gate B's radius at flare 2.5"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 200000.0, 2.5),
			4000.0, 1.0e-9);
		TestEqual(TEXT("outside past gate B"), SKKBExpresswayLook::LookProfileRadiusCm(Shape, 200001.0, 2.5), 0.0);
	});

	It("draws the star outline with tips, notches and straight edges", [this]()
	{
		const double Notch = ExpresswayLookOpeningCm;
		const double Tip = SKKBExpresswayLook::WarpGateStarTipRatio * Notch;
		for (int32 Point = 0; Point < 5; ++Point)
		{
			TestEqual(*FString::Printf(TEXT("tip %d"), Point), SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch,
				FMath::DegreesToRadians(90.0 + 72.0 * Point)), Tip, 1.0e-6);
			TestEqual(*FString::Printf(TEXT("notch %d"), Point), SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch,
				FMath::DegreesToRadians(54.0 + 72.0 * Point)), Notch, 1.0e-6);
		}
		// Half way along the angle between a tip and a notch the outline is on the line joining them, on both sides.
		TestEqual(TEXT("top tip to the right notch"), ExpresswayLookDistanceToEdgeCm(Notch, 90.0, 54.0, 72.0), 0.0, 1.0e-6);
		TestEqual(TEXT("top tip to the left notch"), ExpresswayLookDistanceToEdgeCm(Notch, 90.0, 126.0, 108.0), 0.0, 1.0e-6);
		TestEqual(TEXT("second tip to its notch"), ExpresswayLookDistanceToEdgeCm(Notch, 162.0, 126.0, 144.0), 0.0, 1.0e-6);
		// The outline is not a circle: between the tip and the notch it lies inside the tip's radius.
		TestTrue(TEXT("a mid-edge point is inside the tip radius"),
			SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, FMath::DegreesToRadians(72.0)) < Tip);
	});

	It("repeats the star outline for any angle and reads an invalid notch as 0", [this]()
	{
		const double Notch = ExpresswayLookOpeningCm;
		for (const double AngleRad : { 0.3, 1.1, 2.9, 5.0 })
		{
			const double Expected = SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, AngleRad);
			TestEqual(TEXT("one turn down"), SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, AngleRad - UE_DOUBLE_TWO_PI),
				Expected, 1.0e-6);
			TestEqual(TEXT("two turns up"), SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, AngleRad + 2.0 * UE_DOUBLE_TWO_PI),
				Expected, 1.0e-6);
			TestEqual(TEXT("three turns down"), SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, AngleRad - 3.0 * UE_DOUBLE_TWO_PI),
				Expected, 1.0e-6);
		}
		TestEqual(TEXT("a negative angle reads as the same angle a turn up"),
			SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, -0.7),
			SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, UE_DOUBLE_TWO_PI - 0.7), 1.0e-6);
		TestEqual(TEXT("one fifth of a turn"), SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, 0.3),
			SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(Notch, 0.3 + UE_DOUBLE_TWO_PI / 5.0), 1.0e-6);
		for (const double InvalidNotch : { 0.0, -1.0, -371.41, std::numeric_limits<double>::quiet_NaN() })
		{
			TestEqual(TEXT("an invalid notch radius has no outline"),
				SKKBExpresswayLook::WarpGateStarOutlineRadiusCm(InvalidNotch, 1.0), 0.0);
		}
	});

	It("puts the funnel's gate ring on the star as the scaled gate mesh draws it", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookSlantedShape();
		const double Notch = ExpresswayLookOpeningCm;
		const double Tip = SKKBExpresswayLook::WarpGateStarTipRatio * Notch;
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			const FTransform Gate = SKKBExpresswayLook::WarpGateTransform(Shape, GateIndex, Notch, ExpresswayLookSizeScale());
			const FTransform Frame(Gate.GetRotation(), Gate.GetLocation());
			// Two tips and two notches: the non-uniform size scale moves each differently.
			const struct { const TCHAR* Name; double RadiusCm; double AngleDegrees; } Points[] =
			{
				{ TEXT("the top tip"), Tip, 90.0 },
				{ TEXT("the right notch"), Notch, 54.0 },
				{ TEXT("the second tip"), Tip, 162.0 },
				{ TEXT("the second notch"), Notch, 126.0 },
			};
			for (const auto& Point : Points)
			{
				const FVector Ring = Frame.TransformPosition(SKKBExpresswayLook::FunnelLocalPointCm(Shape, Notch,
					ExpresswayLookSizeScale(), 3.0, 0.0, FMath::DegreesToRadians(Point.AngleDegrees)));
				TestEqual(*FString::Printf(TEXT("gate %d: %s is on the drawn star, cm"), GateIndex, Point.Name), Ring,
					Gate.TransformPosition(ExpresswayLookMeshPoint(Point.RadiusCm, Point.AngleDegrees)), 0.1);
			}
		}
	});

	It("points the funnel's ring tip along the gate's up", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookSlantedShape();
		for (int32 GateIndex = 0; GateIndex < 2; ++GateIndex)
		{
			const FTransform Gate = SKKBExpresswayLook::WarpGateTransform(Shape, GateIndex, ExpresswayLookOpeningCm,
				ExpresswayLookSizeScale());
			const FTransform Frame(Gate.GetRotation(), Gate.GetLocation());
			const FVector Tip = Frame.TransformPosition(SKKBExpresswayLook::FunnelLocalPointCm(Shape,
				ExpresswayLookOpeningCm, ExpresswayLookSizeScale(), 3.0, 0.0, FMath::DegreesToRadians(90.0)));
			TestEqual(*FString::Printf(TEXT("gate %d: the tip direction is the up axis"), GateIndex),
				(Tip - Gate.GetLocation()).GetSafeNormal(), Gate.GetUnitAxis(EAxis::Z), 1.0e-6);
		}
	});

	It("ends the funnel in the tube's circle at its mouth", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookSlantedShape();
		const double FunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
		TestEqual(TEXT("the funnel is not clamped"), FunnelCm, 13000.0, 1.0e-6);
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const double AngleRad = UE_DOUBLE_TWO_PI * Step / 8.0 + 0.2;
			const FVector Mouth = SKKBExpresswayLook::FunnelLocalPointCm(Shape, ExpresswayLookOpeningCm,
				ExpresswayLookSizeScale(), 3.0, FunnelCm, AngleRad);
			TestEqual(*FString::Printf(TEXT("mouth point %d: the tube radius, cm"), Step),
				FVector2D(Mouth.X, Mouth.Z).Size(), 3000.0, 0.1);
			TestEqual(*FString::Printf(TEXT("mouth point %d: the funnel's length inside, cm"), Step), Mouth.Y,
				-FunnelCm, 0.1);
		}
	});

	It("blends the star into the circle along the flare", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ExpresswayLookSlantedShape();
		const double FunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
		const FVector Scale = SKKBExpresswayLook::WarpGateTransform(Shape, 0, ExpresswayLookOpeningCm,
			ExpresswayLookSizeScale()).GetScale3D();
		const double Notch = ExpresswayLookOpeningCm;
		const double Tip = SKKBExpresswayLook::WarpGateStarTipRatio * Notch;
		// Half way along, with flare 3: u = 1/2 and the weight of the star is u^3 = 1/8.
		const struct { const TCHAR* Name; double StarRadiusCm; double AngleDegrees; } Points[] =
		{
			{ TEXT("a tip"), Tip, 90.0 },
			{ TEXT("a notch"), Notch, 54.0 },
		};
		for (const auto& Point : Points)
		{
			const FVector Unit = ExpresswayLookMeshPoint(1.0, Point.AngleDegrees);
			const FVector Star(Scale.X * Point.StarRadiusCm * Unit.X, 0.0, Scale.Z * Point.StarRadiusCm * Unit.Z);
			const FVector Circle = Unit * Shape.TubeRadiusCm;
			FVector Expected = Circle + (Star - Circle) * 0.125;
			Expected.Y = -FunnelCm * 0.5;
			TestEqual(*FString::Printf(TEXT("%s half way along the flare, cm"), Point.Name),
				SKKBExpresswayLook::FunnelLocalPointCm(Shape, Notch, ExpresswayLookSizeScale(), 3.0, FunnelCm * 0.5,
					FMath::DegreesToRadians(Point.AngleDegrees)), Expected, 0.1);
		}
	});

	It("keeps the star tip ratio near the measured 1.57", [this]()
	{
		TestEqual(TEXT("the tip ratio"), SKKBExpresswayLook::WarpGateStarTipRatio, 1.57, 1.57 * 0.02);
	});
}

#endif
