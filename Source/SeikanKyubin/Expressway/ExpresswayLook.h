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
	 * The warp gate star's inner tip radius divided by its notch radius, measured to SM_NeonStarGateHK's vertices
	 * (nominal). The notch radius is the mesh's clear opening radius (WarpGateMeshOpeningRadiusCm on the actor).
	 */
	constexpr double WarpGateStarTipRatio = 1.57;

	/** Segments around the funnel mesh: 4.5 degree steps put a vertex on every star tip (90 + 72k) and notch (54 + 72k). */
	constexpr int32 FunnelSegments = 80;

	/**
	 * The star's inner outline in the mesh's XZ plane: the radius at MeshAngleRad, measured from mesh +X toward +Z,
	 * for a star whose notches lie NotchRadiusCm from the centre. The tips are at 90 degrees + k * 72 degrees (radius
	 * WarpGateStarTipRatio * NotchRadiusCm) and the notches at 54 degrees + k * 72 degrees; between a tip and a notch the
	 * edge is a straight line, r(t) = T·N·sin36 / (N·sin36·cos t + (T - N·cos36)·sin t) with t the angle to the nearest
	 * tip, 0 to 36 degrees. Any angle works (negative, above 2 pi). A notch radius of 0 or below, or NaN, returns 0.
	 */
	SEIKANKYUBIN_API double WarpGateStarOutlineRadiusCm(double NotchRadiusCm, double MeshAngleRad);

	/**
	 * A point of the tunnel funnel's surface in the warp gate's frame without its scale (the space of
	 * FTransform(WarpGateTransform(...).GetRotation(), the gate's location)): local +Y is outward, so the point lies
	 * AlongFromGateCm inside the tunnel at Y = -AlongFromGateCm, and MeshAngleRad is the mesh angle of the star's
	 * outline. Gate A's and gate B's funnels are the same local surface. The ring at the gate lies on the star's inner
	 * outline as the scaled mesh draws it (SizeScale and the opening decide the scale as in WarpGateTransform; an
	 * invalid opening falls back to 368 cm) and morphs into the tube's circle: the point is Circle + (Star - Circle)·w
	 * with w = u^FlarePower, u = 1 at the gate and 0 at the funnel's mouth, so the mouth is the tube radius's circle and
	 * a flare of 3 is the trombone bell the profile draws. With no funnel the point is the tube's circle.
	 */
	SEIKANKYUBIN_API FVector FunnelLocalPointCm(const SKKBExpresswayMath::FShape& Shape, double OpeningRadiusCm,
		const FVector& SizeScale, double FlarePower, double AlongFromGateCm, double MeshAngleRad);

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
