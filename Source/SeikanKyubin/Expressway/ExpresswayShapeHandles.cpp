#include "Expressway/ExpresswayShapeHandles.h"

namespace SKKBExpresswayShapeHandles
{
	namespace
	{
		double ShapeHandlesNonNegative(const double Value)
		{
			return Value > 0.0 ? Value : 0.0;
		}

		/** The tube's middle: the point both tube handles measure from. */
		FVector ShapeHandlesMiddleCm(const SKKBExpresswayMath::FShape& Shape)
		{
			return Shape.GateACm + (Shape.GateBCm - Shape.GateACm) * 0.5;
		}

		/** With no tube there is no wall to hang the funnel handle on; this keeps it off the gate widget anyway. */
		constexpr double ShapeHandlesFunnelFallbackOffsetCm = 100.0;

		/** How far below the axis the funnel handle hangs: the tube radius, or the small fallback for a zero tube. */
		double ShapeHandlesFunnelOffsetCm(const SKKBExpresswayMath::FShape& Shape)
		{
			const double TubeRadiusCm = ShapeHandlesNonNegative(Shape.TubeRadiusCm);
			return TubeRadiusCm > 0.0 ? TubeRadiusCm : ShapeHandlesFunnelFallbackOffsetCm;
		}
	}

	void HandleFrame(const SKKBExpresswayMath::FShape& Shape, FVector& OutAxis, FVector& OutUp, FVector& OutRight)
	{
		// The same fallback the math's Probe uses when the gates share a point: the shape has no direction then.
		const FVector SegmentCm = Shape.GateBCm - Shape.GateACm;
		const double LengthCm = SegmentCm.Size();
		OutAxis = LengthCm >= 1.0 ? SegmentCm / LengthCm : FVector::ForwardVector;

		// The handles sit in the slide's own frame, so a change to the slide's up moves them too.
		SKKBExpresswayMath::SlideFrame(OutAxis, OutUp, OutRight);
	}

	double ValueM(const SKKBExpresswayMath::FShape& Shape, const EHandle Handle)
	{
		switch (Handle)
		{
		case EHandle::GateRadius:
			return ShapeHandlesNonNegative(Shape.GateRadiusCm) * 0.01;
		case EHandle::GateField:
			return ShapeHandlesNonNegative(Shape.GateFieldRadiusCm) * 0.01;
		case EHandle::Funnel:
			return SKKBExpresswayMath::FunnelCm(Shape) * 0.01;
		case EHandle::TubeRadius:
			return ShapeHandlesNonNegative(Shape.TubeRadiusCm) * 0.01;
		case EHandle::TubeField:
			return ShapeHandlesNonNegative(Shape.TubeFieldRadiusCm) * 0.01;
		}
		return 0.0;
	}

	FVector HandleCentre(const SKKBExpresswayMath::FShape& Shape, const EHandle Handle, const bool bMirrored)
	{
		// The funnel's line starts on the axis at the tube's mouth; the point itself hangs below the gate that owns
		// the funnel.
		if (Handle == EHandle::Funnel)
		{
			FVector Axis;
			FVector Up;
			FVector Right;
			HandleFrame(Shape, Axis, Up, Right);
			const double FunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
			return bMirrored ? Shape.GateBCm - Axis * FunnelCm : Shape.GateACm + Axis * FunnelCm;
		}
		if (bMirrored && Handle == EHandle::GateRadius)
		{
			return Shape.GateBCm;
		}
		switch (Handle)
		{
		case EHandle::TubeRadius:
		case EHandle::TubeField:
			return ShapeHandlesMiddleCm(Shape);
		default:
			return Shape.GateACm;
		}
	}

	FVector HandleLocation(const SKKBExpresswayMath::FShape& Shape, const EHandle Handle)
	{
		FVector Axis;
		FVector Up;
		FVector Right;
		HandleFrame(Shape, Axis, Up, Right);
		const FVector MiddleCm = ShapeHandlesMiddleCm(Shape);

		switch (Handle)
		{
		case EHandle::GateRadius:
			return Shape.GateACm + Up * ShapeHandlesNonNegative(Shape.GateRadiusCm);
		case EHandle::GateField:
			return Shape.GateACm - Axis * ShapeHandlesNonNegative(Shape.GateFieldRadiusCm);
		case EHandle::Funnel:
			return Shape.GateACm - Up * ShapeHandlesFunnelOffsetCm(Shape);
		case EHandle::TubeRadius:
			return MiddleCm + Up * ShapeHandlesNonNegative(Shape.TubeRadiusCm);
		case EHandle::TubeField:
			return MiddleCm + Right * ShapeHandlesNonNegative(Shape.TubeFieldRadiusCm);
		}
		return MiddleCm;
	}

	FVector MirroredHandleLocation(const SKKBExpresswayMath::FShape& Shape, const EHandle Handle)
	{
		FVector Axis;
		FVector Up;
		FVector Right;
		HandleFrame(Shape, Axis, Up, Right);

		switch (Handle)
		{
		case EHandle::GateRadius:
			return Shape.GateBCm + Up * ShapeHandlesNonNegative(Shape.GateRadiusCm);
		case EHandle::Funnel:
			return Shape.GateBCm - Up * ShapeHandlesFunnelOffsetCm(Shape);
		default:
			return HandleLocation(Shape, Handle);
		}
	}

	double ApplyDrag(const SKKBExpresswayMath::FShape& Shape, const EHandle Handle,
		const FVector& NewHandleWorld)
	{
		FVector Axis;
		FVector Up;
		FVector Right;
		HandleFrame(Shape, Axis, Up, Right);

		switch (Handle)
		{
		case EHandle::GateRadius:
			return ShapeHandlesNonNegative(FVector::DotProduct(NewHandleWorld - Shape.GateACm, Up)) * 0.01;
		case EHandle::GateField:
			return ShapeHandlesNonNegative(FVector::DotProduct(NewHandleWorld - Shape.GateACm, -Axis)) * 0.01;
		case EHandle::TubeRadius:
			return ShapeHandlesNonNegative(
				FVector::DotProduct(NewHandleWorld - ShapeHandlesMiddleCm(Shape), Up)) * 0.01;
		case EHandle::TubeField:
			return ShapeHandlesNonNegative(
				FVector::DotProduct(NewHandleWorld - ShapeHandlesMiddleCm(Shape), Right)) * 0.01;
		}
		return 0.0;
	}

	double ApplyMirroredDrag(const SKKBExpresswayMath::FShape& Shape, const EHandle Handle,
		const FVector& NewHandleWorld)
	{
		FVector Axis;
		FVector Up;
		FVector Right;
		HandleFrame(Shape, Axis, Up, Right);

		switch (Handle)
		{
		case EHandle::GateRadius:
			return ShapeHandlesNonNegative(FVector::DotProduct(NewHandleWorld - Shape.GateBCm, Up)) * 0.01;
		default:
			return ApplyDrag(Shape, Handle, NewHandleWorld);
		}
	}

	FFunnelDragResult ApplyFunnelDrag(const SKKBExpresswayMath::FShape& Shape, const FVector& NewHandleWorld,
		const bool bMirrored)
	{
		FVector Axis;
		FVector Up;
		FVector Right;
		HandleFrame(Shape, Axis, Up, Right);

		// Outward means away from the other gate: -Axis at gate A, +Axis at gate B. The handle's Up offset is
		// perpendicular, so the projection is the axial pull alone.
		const FVector HandleGateCm = bMirrored ? Shape.GateBCm : Shape.GateACm;
		const FVector Outward = bMirrored ? Axis : -Axis;
		const double FunnelCm = SKKBExpresswayMath::FunnelCm(Shape);
		double DeltaCm = FVector::DotProduct(NewHandleWorld - HandleGateCm, Outward);

		// The gates cannot come closer than the mouths: inward movement stops at the effective funnel length. When the
		// planner set FunnelLengthM above half the gate distance, that clamp is L/2 and the mouth stop would move both
		// gates to the middle, collapsing the expressway to one point - so also keep the gates apart (they end 2 cm
		// apart with the mouths meeting, and the funnel at its 1 cm floor). A shape under 2 cm keeps its gates as they
		// are rather than being pushed out.
		const double GateDistanceCm = (Shape.GateBCm - Shape.GateACm).Size();
		const double GateStopCm = FMath::Min(0.0, 1.0 - 0.5 * GateDistanceCm);
		DeltaCm = FMath::Max3(DeltaCm, -FunnelCm, GateStopCm);

		FFunnelDragResult Result;
		Result.FunnelLengthM = (FunnelCm + DeltaCm) * 0.01;
		Result.GateACm = Shape.GateACm - Axis * DeltaCm;
		Result.GateBCm = Shape.GateBCm + Axis * DeltaCm;
		return Result;
	}

	const TCHAR* FieldName(const EHandle Handle)
	{
		switch (Handle)
		{
		case EHandle::GateRadius:
			return TEXT("GateRadiusM");
		case EHandle::GateField:
			return TEXT("GateFieldRadiusM");
		case EHandle::Funnel:
			return TEXT("FunnelLengthM");
		case EHandle::TubeRadius:
			return TEXT("TubeRadiusM");
		case EHandle::TubeField:
			return TEXT("TubeFieldRadiusM");
		}
		return TEXT("");
	}
}
