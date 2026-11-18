#pragma once

#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"

/**
 * The expressway's five shape drag handles as pure geometry and drag rules, in world centimetres. The editor's
 * component visualizer draws and drags them (FSKKBExpresswayShapeVisualizer); nothing in play calls this, and the
 * tests read it without an editor.
 *
 * The frame is the slide's (SKKBExpresswayMath::StrafeTargetMs): Axis points from gate A to gate B, Up is world +Z
 * with its part along the axis removed (world +X on a vertical axis), and Right is Up x Axis.
 */
namespace SKKBExpresswayShapeHandles
{
	/** The five values a handle drags. */
	enum class EHandle : uint8
	{
		GateRadius,
		GateField,
		Funnel,
		TubeRadius,
		TubeField,
	};

	/**
	 * The shape's handle frame, world: Axis is the unit gate A -> gate B direction (world +X when the gates share a
	 * point); Up and Right are SKKBExpresswayMath::SlideFrame's (the slide's own frame). They are unit and
	 * perpendicular.
	 */
	SEIKANKYUBIN_API void HandleFrame(const SKKBExpresswayMath::FShape& Shape, FVector& OutAxis, FVector& OutUp,
		FVector& OutRight);

	/**
	 * The value in metres the handle edits, read the way the HUD shows it: a radius is at least 0 and the funnel is
	 * the effective, clamped FunnelCm. A mirrored handle reads the same value.
	 */
	SEIKANKYUBIN_API double ValueM(const SKKBExpresswayMath::FShape& Shape, EHandle Handle);

	/**
	 * The world point a handle is measured from, and where its line starts: gate A, the tube's middle, or gate B for
	 * a mirrored handle. The funnel measures from the axis point where the tube starts (or ends, for the mirrored
	 * handle). The other handles read their usual centre.
	 */
	SEIKANKYUBIN_API FVector HandleCentre(const SKKBExpresswayMath::FShape& Shape, EHandle Handle, bool bMirrored);

	/**
	 * Where the handle is drawn, world cm. Radii are read as non-negative (the math clamps them too):
	 *   GateRadius  gate A + Up * GateRadiusCm
	 *   GateField   gate A - Axis * GateFieldRadiusCm (the far side from gate B)
	 *   Funnel      gate A - Up * TubeRadiusCm (below the axis at the gate end of the funnel, so it never sits inside
	 *               the gate's widget; 100 cm below when the tube radius is 0). It follows its gate.
	 *   TubeRadius  the tube's middle + Up * TubeRadiusCm
	 *   TubeField   the tube's middle + Right * TubeFieldRadiusCm
	 */
	SEIKANKYUBIN_API FVector HandleLocation(const SKKBExpresswayMath::FShape& Shape, EHandle Handle);

	/**
	 * The mirrored handle's position, world cm. The funnel and the gate radius are symmetric, so they also have a
	 * handle at gate B: the funnel one below the axis at gate B, and the gate radius one on gate B's ring. The other
	 * three values have no second handle and read as HandleLocation.
	 */
	SEIKANKYUBIN_API FVector MirroredHandleLocation(const SKKBExpresswayMath::FShape& Shape, EHandle Handle);

	/**
	 * The new value in metres a radius drag to NewHandleWorld asks for, clamped to 0 or above: the drag's projection
	 * onto the handle's own direction from its centre (gate A, or the tube's middle). A field may end up smaller than
	 * its gate or tube radius: the shells and the pull follow the math (Review Focus 5). The funnel is not a single
	 * value drag; use ApplyFunnelDrag.
	 */
	SEIKANKYUBIN_API double ApplyDrag(const SKKBExpresswayMath::FShape& Shape, EHandle Handle,
		const FVector& NewHandleWorld);

	/**
	 * The new value in metres for the mirrored radius handle at gate B, clamped the same way and measured along Up
	 * from gate B. The other radius handles read as ApplyDrag; the funnel has ApplyFunnelDrag.
	 */
	SEIKANKYUBIN_API double ApplyMirroredDrag(const SKKBExpresswayMath::FShape& Shape, EHandle Handle,
		const FVector& NewHandleWorld);

	/** The expressway's gates and funnel after a funnel (gap) handle drag: the gates in world cm, the funnel in m. */
	struct SEIKANKYUBIN_API FFunnelDragResult
	{
		double FunnelLengthM = 0.0;
		FVector GateACm = FVector::ZeroVector;
		FVector GateBCm = FVector::ZeroVector;
	};

	/**
	 * The shape after pulling the funnel handle to NewHandleWorld. The tube and its mouths stay where they are; both
	 * gates move outward along the axis by the same amount and the funnel grows by exactly that amount, so the two
	 * gaps stay equal and the tube's length does not change. Pulling inward stops when the gates sit on the mouths
	 * (the funnel reaches 0); when the funnel was clamped at half the gate distance the same stop would bring both
	 * gates to one point, so there it stops with the gates 2 cm apart and the mouths meeting at the 1 cm funnel
	 * floor. There is no upper clamp (the funnel stays at most half the new gate distance). bMirrored measures the
	 * pull from gate B, whose outward direction is +Axis; the gate A handle's is -Axis.
	 */
	SEIKANKYUBIN_API FFunnelDragResult ApplyFunnelDrag(const SKKBExpresswayMath::FShape& Shape,
		const FVector& NewHandleWorld, bool bMirrored);

	/** The ASKKBExpressway field a handle writes, e.g. TEXT("GateRadiusM"). */
	SEIKANKYUBIN_API const TCHAR* FieldName(EHandle Handle);
}
