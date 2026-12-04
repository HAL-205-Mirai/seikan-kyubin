#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/ExpresswayShapeHandles.h"
#include "Expressway/SKKBExpressway.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

namespace
{
	/**
	 * The shape the handle tests drag: 2000 m along +X, a 30 m gate and tube, 80 m fields, and a 400 m funnel at
	 * each end (inside the 1000 m clamp, so the handles sit where the value is). World centimetres.
	 */
	SKKBExpresswayMath::FShape ShapeHandlesBaseShape()
	{
		SKKBExpresswayMath::FShape Shape;
		Shape.GateACm = FVector(0.0, 0.0, 0.0);
		Shape.GateBCm = FVector(200000.0, 0.0, 0.0);
		Shape.GateRadiusCm = 3000.0;
		Shape.GateFieldRadiusCm = 8000.0;
		Shape.FunnelLengthCm = 40000.0;
		Shape.TubeRadiusCm = 3000.0;
		Shape.TubeFieldRadiusCm = 8000.0;
		return Shape;
	}

	/** The five handles in the order the actor lists its shape fields. */
	const SKKBExpresswayShapeHandles::EHandle ShapeHandlesAll[] =
	{
		SKKBExpresswayShapeHandles::EHandle::GateRadius,
		SKKBExpresswayShapeHandles::EHandle::GateField,
		SKKBExpresswayShapeHandles::EHandle::Funnel,
		SKKBExpresswayShapeHandles::EHandle::TubeRadius,
		SKKBExpresswayShapeHandles::EHandle::TubeField,
	};
}

BEGIN_DEFINE_SPEC(FExpresswayShapeHandlesSpec, "SKKB.Expressway.ShapeHandles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FExpresswayShapeHandlesSpec)

void FExpresswayShapeHandlesSpec::Define()
{
	It("puts every handle where the shape says it is", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();

		// Up is +Z and Right is Up x Axis = +Y on a +X axis.
		TestEqual(TEXT("gate radius"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius),
			FVector(0.0, 0.0, 3000.0));
		TestEqual(TEXT("gate field, on the far side from gate B"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateField),
			FVector(-8000.0, 0.0, 0.0));
		TestEqual(TEXT("funnel, below the axis at gate A"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(0.0, 0.0, -3000.0));
		TestEqual(TEXT("tube radius, at the tube's middle"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeRadius),
			FVector(100000.0, 0.0, 3000.0));
		TestEqual(TEXT("tube field, beside the tube's middle"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField),
			FVector(100000.0, 8000.0, 0.0));
	});

	It("mirrors the symmetric handles onto gate B", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();

		TestEqual(TEXT("gate B's ring"),
			SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius),
			FVector(200000.0, 0.0, 3000.0));
		TestEqual(TEXT("the funnel point below gate B"),
			SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(200000.0, 0.0, -3000.0));

		// Dragging the mirrored gate-radius handle outward grows the same symmetric value.
		TestEqual(TEXT("gate radius from gate B"),
			SKKBExpresswayShapeHandles::ApplyMirroredDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius,
				FVector(200000.0, 0.0, 4000.0)),
			40.0, 1.0e-9);
		TestEqual(TEXT("gate radius dragged below gate B clamps to zero"),
			SKKBExpresswayShapeHandles::ApplyMirroredDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius,
				FVector(200000.0, 0.0, -1000.0)),
			0.0, 1.0e-9);
	});

	It("reads each handle's value in metres", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();

		TestEqual(TEXT("gate radius"), SKKBExpresswayShapeHandles::ValueM(Shape,
			SKKBExpresswayShapeHandles::EHandle::GateRadius), 30.0, 1.0e-9);
		TestEqual(TEXT("gate field"), SKKBExpresswayShapeHandles::ValueM(Shape,
			SKKBExpresswayShapeHandles::EHandle::GateField), 80.0, 1.0e-9);
		TestEqual(TEXT("funnel"), SKKBExpresswayShapeHandles::ValueM(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel), 400.0, 1.0e-9);
		TestEqual(TEXT("tube radius"), SKKBExpresswayShapeHandles::ValueM(Shape,
			SKKBExpresswayShapeHandles::EHandle::TubeRadius), 30.0, 1.0e-9);
		TestEqual(TEXT("tube field"), SKKBExpresswayShapeHandles::ValueM(Shape,
			SKKBExpresswayShapeHandles::EHandle::TubeField), 80.0, 1.0e-9);

		// The same clamps ApplyDrag writes: negative radii read as 0 and the funnel as at most L/2.
		SKKBExpresswayMath::FShape ClampedShape = Shape;
		ClampedShape.GateRadiusCm = -100.0;
		ClampedShape.GateFieldRadiusCm = -100.0;
		ClampedShape.TubeRadiusCm = -100.0;
		ClampedShape.TubeFieldRadiusCm = -100.0;
		ClampedShape.FunnelLengthCm = 150000.0;
		for (const SKKBExpresswayShapeHandles::EHandle Handle : ShapeHandlesAll)
		{
			TestFalse(*FString::Printf(TEXT("handle %d reads as a non-negative value"),
				static_cast<int32>(Handle)), SKKBExpresswayShapeHandles::ValueM(ClampedShape, Handle) < 0.0);
		}
		TestEqual(TEXT("a negative gate radius reads as 0"), SKKBExpresswayShapeHandles::ValueM(ClampedShape,
			SKKBExpresswayShapeHandles::EHandle::GateRadius), 0.0, 1.0e-9);
		TestEqual(TEXT("a funnel past half reads as L/2"), SKKBExpresswayShapeHandles::ValueM(ClampedShape,
			SKKBExpresswayShapeHandles::EHandle::Funnel), 1000.0, 1.0e-9);

		// The HUD's reading is the value a drag at the drawn point would write.
		TestEqual(TEXT("the reading matches ApplyDrag at the drawn point"), SKKBExpresswayShapeHandles::ValueM(
			Shape, SKKBExpresswayShapeHandles::EHandle::GateField),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateField,
				SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateField)),
			1.0e-9);
	});

	It("keeps the funnel point below its gate, away from the gate widget", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		Shape.FunnelLengthCm = 0.0;

		const FVector Funnel = SKKBExpresswayShapeHandles::HandleLocation(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel);
		TestEqual(TEXT("below gate A by the tube radius"), Funnel, FVector(0.0, 0.0, -3000.0));
		TestFalse(TEXT("not at gate A, where the actor's own gizmo is"), Funnel.Equals(Shape.GateACm));

		// A zero tube radius has no wall to hang on, so a small fixed offset keeps the point off the gate too.
		Shape.TubeRadiusCm = 0.0;
		TestEqual(TEXT("100 cm below gate A with a zero tube radius"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(0.0, 0.0, -100.0));
		TestEqual(TEXT("100 cm below gate B for the mirrored point"),
			SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(200000.0, 0.0, -100.0));

		// A small radius is used as it is; the fallback is only for zero.
		Shape.TubeRadiusCm = 50.0;
		TestEqual(TEXT("a 50 cm tube radius hangs the point 50 cm below"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(0.0, 0.0, -50.0));
	});

	It("pulls both gates outward when the funnel handle is pulled out", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		const FVector Handle = SKKBExpresswayShapeHandles::HandleLocation(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel);
		TestEqual(TEXT("the handle starts below gate A"), Handle, FVector(0.0, 0.0, -3000.0));

		// Outward at gate A is -Axis: the point moves 10 m away from the tube.
		const SKKBExpresswayShapeHandles::FFunnelDragResult Result =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle - FVector(1000.0, 0.0, 0.0), false);
		TestEqual(TEXT("the funnel grows by 10 m"), Result.FunnelLengthM, 410.0, 1.0e-9);
		TestEqual(TEXT("gate A moves 10 m away from gate B"), Result.GateACm, FVector(-1000.0, 0.0, 0.0));
		TestEqual(TEXT("gate B moves 10 m away from gate A"), Result.GateBCm, FVector(201000.0, 0.0, 0.0));

		// The tube and its mouths do not move, and the tube keeps its length.
		TestEqual(TEXT("the first mouth stays"),
			Result.GateACm + FVector(1.0, 0.0, 0.0) * (Result.FunnelLengthM * 100.0),
			FVector(40000.0, 0.0, 0.0));
		TestEqual(TEXT("the second mouth stays"),
			Result.GateBCm - FVector(1.0, 0.0, 0.0) * (Result.FunnelLengthM * 100.0),
			FVector(160000.0, 0.0, 0.0));
		TestEqual(TEXT("the tube keeps its length"),
			FVector::Dist(Result.GateACm, Result.GateBCm) - 2.0 * Result.FunnelLengthM * 100.0,
			120000.0, 1.0e-6);

		// The old [0, L/2] clamp is gone: a long pull keeps f inside the new half distance.
		const SKKBExpresswayShapeHandles::FFunnelDragResult Far =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle - FVector(150000.0, 0.0, 0.0), false);
		TestEqual(TEXT("a 1500 m pull is not clamped to the old half length"), Far.FunnelLengthM, 1900.0, 1.0e-9);
	});

	It("stops pulling inward when the gates reach the tube's mouths", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		const FVector Handle = SKKBExpresswayShapeHandles::HandleLocation(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel);

		const SKKBExpresswayShapeHandles::FFunnelDragResult Result =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle + FVector(500000.0, 0.0, 0.0), false);
		TestEqual(TEXT("the funnel reaches zero"), Result.FunnelLengthM, 0.0, 1.0e-9);
		TestEqual(TEXT("gate A sits on the first mouth"), Result.GateACm, FVector(40000.0, 0.0, 0.0));
		TestEqual(TEXT("gate B sits on the second mouth"), Result.GateBCm, FVector(160000.0, 0.0, 0.0));

		// Pulling in by 10 m moves both gates 10 m in and keeps the mouths where they are.
		const SKKBExpresswayShapeHandles::FFunnelDragResult Near =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle + FVector(1000.0, 0.0, 0.0), false);
		TestEqual(TEXT("the funnel shrinks by 10 m"), Near.FunnelLengthM, 390.0, 1.0e-9);
		TestEqual(TEXT("gate A moves 10 m in"), Near.GateACm, FVector(1000.0, 0.0, 0.0));
		TestEqual(TEXT("gate B moves 10 m in"), Near.GateBCm, FVector(199000.0, 0.0, 0.0));
	});

	It("clamps the funnel pull before the gates meet", [this]()
	{
		// The planner set FunnelLengthM above half the gate distance, so FunnelCm is the L/2 clamp: 1000 m on a
		// 2000 m expressway. The old inward stop (-FunnelCm, the mouths') then moved both gates to the middle and
		// left the expressway a single point; the drag must stop with the gates still apart.
		SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		Shape.FunnelLengthCm = 200000.0;
		TestEqual(TEXT("the funnel reads as half the gate distance"),
			SKKBExpresswayMath::FunnelCm(Shape), 100000.0, 1.0e-9);

		const FVector Handle = SKKBExpresswayShapeHandles::HandleLocation(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel);
		const SKKBExpresswayShapeHandles::FFunnelDragResult Result =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle + FVector(500000.0, 0.0, 0.0), false);
		TestTrue(TEXT("the gates do not meet"), FVector::Dist(Result.GateACm, Result.GateBCm) > 0.0);
		TestEqual(TEXT("the gates end 2 cm apart"), FVector::Dist(Result.GateACm, Result.GateBCm), 2.0, 1.0e-9);
		TestEqual(TEXT("the funnel ends at the 1 cm stop"), Result.FunnelLengthM, 0.01, 1.0e-9);
		TestEqual(TEXT("the mouths meet in the middle"),
			Result.GateACm + FVector(Result.FunnelLengthM * 100.0, 0.0, 0.0), FVector(100000.0, 0.0, 0.0), 1.0e-9f);
		TestEqual(TEXT("the second mouth meets the first"),
			Result.GateBCm - FVector(Result.FunnelLengthM * 100.0, 0.0, 0.0), FVector(100000.0, 0.0, 0.0), 1.0e-9f);

		// The mirrored gap handle at gate B stops at the same separation.
		const SKKBExpresswayShapeHandles::FFunnelDragResult Mirrored =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape,
				SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape,
					SKKBExpresswayShapeHandles::EHandle::Funnel) - FVector(500000.0, 0.0, 0.0),
				true);
		TestEqual(TEXT("the mirrored pull ends the same"), Mirrored.FunnelLengthM, 0.01, 1.0e-9);
		TestEqual(TEXT("the mirrored gates keep the same separation"),
			FVector::Dist(Mirrored.GateACm, Mirrored.GateBCm), 2.0, 1.0e-9);
	});

	It("mirrors the funnel pull at gate B", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		const FVector Handle = SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel);
		TestEqual(TEXT("the mirrored handle starts below gate B"), Handle, FVector(200000.0, 0.0, -3000.0));

		// Outward at gate B is +Axis.
		const SKKBExpresswayShapeHandles::FFunnelDragResult Result =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle + FVector(1000.0, 0.0, 0.0), true);
		TestEqual(TEXT("the funnel grows by 10 m"), Result.FunnelLengthM, 410.0, 1.0e-9);
		TestEqual(TEXT("gate A moves 10 m away"), Result.GateACm, FVector(-1000.0, 0.0, 0.0));
		TestEqual(TEXT("gate B moves 10 m away"), Result.GateBCm, FVector(201000.0, 0.0, 0.0));

		const SKKBExpresswayShapeHandles::FFunnelDragResult Inward =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle - FVector(500000.0, 0.0, 0.0), true);
		TestEqual(TEXT("pulling in past the mouths clamps to zero"), Inward.FunnelLengthM, 0.0, 1.0e-9);
		TestEqual(TEXT("gate A sits on the first mouth"), Inward.GateACm, FVector(40000.0, 0.0, 0.0));
		TestEqual(TEXT("gate B sits on the second mouth"), Inward.GateBCm, FVector(160000.0, 0.0, 0.0));
	});

	It("drags the funnel when the actor origin is not gate A", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		Shape.GateACm = FVector(10000.0, 20000.0, 30000.0);
		Shape.GateBCm = FVector(210000.0, 20000.0, 30000.0);

		const FVector Handle = SKKBExpresswayShapeHandles::HandleLocation(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel);
		TestEqual(TEXT("the handle hangs below the offset gate A"), Handle, FVector(10000.0, 20000.0, 27000.0));

		const SKKBExpresswayShapeHandles::FFunnelDragResult Result =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape, Handle - FVector(1000.0, 0.0, 0.0), false);
		TestEqual(TEXT("the funnel grows by 10 m"), Result.FunnelLengthM, 410.0, 1.0e-9);
		TestEqual(TEXT("gate A moves from its own position, not the origin"),
			Result.GateACm, FVector(9000.0, 20000.0, 30000.0));
		TestEqual(TEXT("gate B moves from its own position, not the origin"),
			Result.GateBCm, FVector(211000.0, 20000.0, 30000.0));
		TestEqual(TEXT("the first mouth stays on the tube"),
			Result.GateACm + FVector(41000.0, 0.0, 0.0), FVector(50000.0, 20000.0, 30000.0));
	});

	It("measures each handle from its centre", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		const FVector Middle(100000.0, 0.0, 0.0);
		const FVector GateB(200000.0, 0.0, 0.0);
		const FVector FirstMouth(40000.0, 0.0, 0.0);
		const FVector SecondMouth(160000.0, 0.0, 0.0);

		TestEqual(TEXT("gate radius from gate A"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::GateRadius, false), FVector::ZeroVector);
		TestEqual(TEXT("gate field from gate A"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::GateField, false), FVector::ZeroVector);
		TestEqual(TEXT("funnel from the first mouth, on the axis"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel, false), FirstMouth);
		TestEqual(TEXT("tube radius from the middle"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::TubeRadius, false), Middle);
		TestEqual(TEXT("tube field from the middle"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::TubeField, false), Middle);

		TestEqual(TEXT("mirrored gate radius from gate B"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::GateRadius, true), GateB);
		TestEqual(TEXT("mirrored funnel from the second mouth, on the axis"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::Funnel, true), SecondMouth);
		TestEqual(TEXT("a tube handle has no mirrored centre"), SKKBExpresswayShapeHandles::HandleCentre(Shape,
			SKKBExpresswayShapeHandles::EHandle::TubeRadius, true), Middle);
	});

	It("names a float field on the expressway for every handle", [this]()
	{
		for (const SKKBExpresswayShapeHandles::EHandle Handle : ShapeHandlesAll)
		{
			const FName ShapeFieldName(SKKBExpresswayShapeHandles::FieldName(Handle));
			const FFloatProperty* const ShapeProperty =
				FindFProperty<FFloatProperty>(ASKKBExpressway::StaticClass(), ShapeFieldName);
			TestNotNull(*FString::Printf(
				TEXT("%s resolves to an FFloatProperty on ASKKBExpressway"), *ShapeFieldName.ToString()), ShapeProperty);
		}
	});

	It("moves a handle dragged ten metres outward by ten metres", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		const FVector TenMetresOut(1000.0, 0.0, 0.0);

		TestEqual(TEXT("gate radius"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius,
				SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius)
					+ FVector(0.0, 0.0, TenMetresOut.X)),
			40.0, 1.0e-9);
		TestEqual(TEXT("gate field, away from gate B"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateField,
				SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateField)
					- TenMetresOut),
			90.0, 1.0e-9);
		TestEqual(TEXT("tube radius"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::TubeRadius,
				SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeRadius)
					+ FVector(0.0, 0.0, TenMetresOut.X)),
			40.0, 1.0e-9);
		TestEqual(TEXT("tube field, out from the axis"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField,
				SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField)
					+ FVector(0.0, TenMetresOut.X, 0.0)),
			90.0, 1.0e-9);
	});

	It("clamps a radius dragged past its centre to zero", [this]()
	{
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();

		TestEqual(TEXT("gate radius"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius,
				FVector(0.0, 0.0, -1000.0)),
			0.0, 1.0e-9);
		TestEqual(TEXT("gate field, pushed through the gate"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateField,
				FVector(1000.0, 0.0, 0.0)),
			0.0, 1.0e-9);
		TestEqual(TEXT("tube radius"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::TubeRadius,
				FVector(100000.0, 0.0, -1000.0)),
			0.0, 1.0e-9);
		TestEqual(TEXT("tube field"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField,
				FVector(100000.0, -1000.0, 0.0)),
			0.0, 1.0e-9);
	});

	It("lets a field shrink below its gate or tube radius", [this]()
	{
		// The shells and the pull follow the math (Review Focus 5): a field smaller than the radius is a valid shape,
		// so the handle does not clamp it up to the radius.
		const SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		TestEqual(TEXT("gate field below the 30 m gate radius"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::GateField,
				FVector(-1000.0, 0.0, 0.0)),
			10.0, 1.0e-9);
		TestEqual(TEXT("tube field below the 30 m tube radius"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField,
				FVector(100000.0, 1000.0, 0.0)),
			10.0, 1.0e-9);
	});

	It("stays finite on a vertical axis", [this]()
	{
		SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		Shape.GateACm = FVector(0.0, 0.0, 0.0);
		Shape.GateBCm = FVector(0.0, 0.0, 200000.0);

		// Up falls back to +X on a vertical axis; Right is then +X x +Z = -Y.
		TestEqual(TEXT("gate radius"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius),
			FVector(3000.0, 0.0, 0.0));
		TestEqual(TEXT("gate field"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateField),
			FVector(0.0, 0.0, -8000.0));
		TestEqual(TEXT("funnel, below the axis at gate A"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(-3000.0, 0.0, 0.0));
		TestEqual(TEXT("mirrored funnel, below the axis at gate B"),
			SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(-3000.0, 0.0, 200000.0));
		TestEqual(TEXT("tube radius"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeRadius),
			FVector(3000.0, 0.0, 100000.0));
		TestEqual(TEXT("tube field"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField),
			FVector(0.0, -8000.0, 100000.0));

		const SKKBExpresswayShapeHandles::EHandle RadiusHandles[] =
		{
			SKKBExpresswayShapeHandles::EHandle::GateRadius,
			SKKBExpresswayShapeHandles::EHandle::GateField,
			SKKBExpresswayShapeHandles::EHandle::TubeRadius,
			SKKBExpresswayShapeHandles::EHandle::TubeField,
		};
		for (const SKKBExpresswayShapeHandles::EHandle Handle : RadiusHandles)
		{
			const FVector Location = SKKBExpresswayShapeHandles::HandleLocation(Shape, Handle);
			TestFalse(*FString::Printf(TEXT("handle %d is finite"), static_cast<int32>(Handle)),
				Location.ContainsNaN());
			TestFalse(*FString::Printf(TEXT("drag %d is finite"), static_cast<int32>(Handle)),
				FMath::IsNaN(SKKBExpresswayShapeHandles::ApplyDrag(Shape, Handle, Location + FVector(1000.0, 0.0, 0.0))));
		}

		// The vertical funnel pull: outward at gate A is -Z.
		const SKKBExpresswayShapeHandles::FFunnelDragResult FunnelDrag =
			SKKBExpresswayShapeHandles::ApplyFunnelDrag(Shape,
				SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel)
					+ FVector(0.0, 0.0, -1000.0), false);
		TestFalse(TEXT("the funnel pull stays finite"), FMath::IsNaN(FunnelDrag.FunnelLengthM)
			|| FunnelDrag.GateACm.ContainsNaN() || FunnelDrag.GateBCm.ContainsNaN());
		TestEqual(TEXT("the vertical pull grows the funnel by 10 m"), FunnelDrag.FunnelLengthM, 410.0, 1.0e-9);
		TestEqual(TEXT("gate A moves down the axis"), FunnelDrag.GateACm, FVector(0.0, 0.0, -1000.0));
		TestEqual(TEXT("gate B moves up the axis"), FunnelDrag.GateBCm, FVector(0.0, 0.0, 201000.0));
	});

	It("turns with the actor's yaw", [this]()
	{
		// The same shape yawed 90 degrees: gate B is down +Y, so the axis is +Y, Up stays +Z and Right is -X.
		SKKBExpresswayMath::FShape Shape = ShapeHandlesBaseShape();
		Shape.GateACm = FVector(0.0, 0.0, 0.0);
		Shape.GateBCm = FVector(0.0, 200000.0, 0.0);

		TestEqual(TEXT("gate radius"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateRadius),
			FVector(0.0, 0.0, 3000.0));
		TestEqual(TEXT("gate field"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::GateField),
			FVector(0.0, -8000.0, 0.0));
		TestEqual(TEXT("funnel, below the axis at gate A"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(0.0, 0.0, -3000.0));
		TestEqual(TEXT("mirrored funnel, below the axis at gate B"),
			SKKBExpresswayShapeHandles::MirroredHandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel),
			FVector(0.0, 200000.0, -3000.0));
		TestEqual(TEXT("tube radius"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeRadius),
			FVector(0.0, 100000.0, 3000.0));
		TestEqual(TEXT("tube field"),
			SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField),
			FVector(-8000.0, 100000.0, 0.0));

		TestEqual(TEXT("dragging the tube field outward along -X"),
			SKKBExpresswayShapeHandles::ApplyDrag(Shape, SKKBExpresswayShapeHandles::EHandle::TubeField,
				FVector(-9000.0, 100000.0, 0.0)),
			90.0, 1.0e-9);

		// The funnel pull follows the yaw too: outward at gate A is -Y on a +Y axis.
		const SKKBExpresswayShapeHandles::FFunnelDragResult FunnelDrag = SKKBExpresswayShapeHandles::ApplyFunnelDrag(
			Shape, SKKBExpresswayShapeHandles::HandleLocation(Shape, SKKBExpresswayShapeHandles::EHandle::Funnel)
				+ FVector(0.0, -10000.0, 0.0), false);
		TestEqual(TEXT("dragging the funnel away from gate B"), FunnelDrag.FunnelLengthM, 500.0, 1.0e-9);
		TestEqual(TEXT("gate A follows the yaw"), FunnelDrag.GateACm, FVector(0.0, -10000.0, 0.0));
		TestEqual(TEXT("gate B follows the yaw"), FunnelDrag.GateBCm, FVector(0.0, 210000.0, 0.0));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
