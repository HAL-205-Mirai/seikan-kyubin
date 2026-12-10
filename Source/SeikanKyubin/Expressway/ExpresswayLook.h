#pragma once

#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"

/**
 * The pure look math of an expressway: where the warp gates sit and how strongly the tunnel reads as "inside" at a
 * point. It reads the shape the ride reads (SKKBExpresswayMath), so the look follows a moved, rotated or re-dragged
 * expressway with no numbers of its own.
 */
namespace SKKBExpresswayLook
{
	/**
	 * The fallback opening radius when a caller passes none: the old 14-gon ring's (warp-gate-ring.glb), measured to
	 * the vertices. The default gate is now SM_NeonStarGateHK, whose opening is the actor's WarpGateMeshOpeningRadiusCm.
	 */
	constexpr double WarpGateInnerRadiusCm = 368.0;

	/** Clamp the flare exponent to at least 1; NaN also reads as 1. */
	SEIKANKYUBIN_API double LookFlarePower(double FlarePower);

	/**
	 * The transform that puts a warp gate on a gate of the shape: gate 0 is A, any other index is B. The gate's
	 * location is the gate's, local +Y is outward (A: from B toward A; B: from A toward B, so each gate faces away
	 * from the tunnel) and local +Z is the SlideFrame Up of that outward direction (world +Z without its outward
	 * part, world +X when the axis is vertical). The scale is GateRadiusCm / OpeningRadiusCm (invalid openings fall
	 * back to 368 cm) times SizeScale on each mesh axis (X width, Y thickness, Z height; a component that is 0, below
	 * 0 or NaN reads as 1), and 0 when the gate radius is 0 or below. With the gates under 1 cm apart the axis falls
	 * back to +X, like the math's, so A's front is -X and B's is +X.
	 */
	SEIKANKYUBIN_API FTransform WarpGateTransform(const SKKBExpresswayMath::FShape& Shape, int32 GateIndex,
		double OpeningRadiusCm = WarpGateInnerRadiusCm, const FVector& SizeScale = FVector::OneVector);

	/**
	 * The look's corridor radius at AlongCm: the gameplay's ProfileRadiusCm with each funnel drawn as a power flare
	 * instead of a straight taper. With u = 1 at a gate and 0 at that funnel's mouth, the drawn radius is
	 * Rt + (Rg - Rt)·u^FlarePower, mirrored at gate B: 1 is the straight taper (the ride's corridor edge), 3 the
	 * default trombone bell (flat where it meets the tube, flaring harder toward the gate), and a bigger exponent
	 * flares harder still. At the gate, at the mouth and on the straight tube it equals ProfileRadiusCm; the gameplay
	 * math keeps the straight taper. A flare below 1 reads as 1. 0 outside [0, L] like the math's.
	 */
	SEIKANKYUBIN_API double LookProfileRadiusCm(const SKKBExpresswayMath::FShape& Shape, double AlongCm,
		double FlarePower);

	/**
	 * The slope of the drawn profile at AlongCm, d(radius)/d(along): the derivative of LookProfileRadiusCm. It is 0 on
	 * the straight tube and wherever there is no funnel, 0 at the mouth for a flare above 1 (the bell meets the tube
	 * flat) and -(Rg - Rt)·n / funnel at the gate, where the bell flares hardest; negative on gate A's funnel and
	 * positive on gate B's. Flare 1 keeps the straight taper's slope everywhere. 0 outside [0, L] like the radius. A
	 * flare below 1 reads as 1. The funnel mesh's normals read it, so a changed flare moves the radii and the normals
	 * together.
	 */
	SEIKANKYUBIN_API double LookProfileSlope(const SKKBExpresswayMath::FShape& Shape, double AlongCm,
		double FlarePower);

	/**
	 * How strongly a point reads as inside the tunnel, 0 to 1. It is 0 with no drawable length (under 1 cm between
	 * the gates, as the drawing's threshold), outside the corridor's two gate planes, or outside the drawn profile at
	 * that point (LookProfileRadiusCm with FlarePower: the power flare the camera layer fades against). Inside, it is
	 * the product of three smoothsteps: the distance to the wall over WallFadeCm, the distance past gate A over
	 * GateFadeCm, and the distance before gate B over the same. A fade of 0 or below makes its factor a step (1
	 * inside). The two lengths are separate because the wall fade must stay well under the tube radius while the gate
	 * fade spans a few frames at 372 m/s.
	 */
	SEIKANKYUBIN_API double TunnelInsideAmount(const SKKBExpresswayMath::FShape& Shape, const FVector& PointCm,
		double GateFadeCm, double WallFadeCm, double FlarePower);
}
