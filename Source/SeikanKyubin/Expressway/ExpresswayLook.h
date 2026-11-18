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
	 * The warp gate ring's opening radius in warp-gate-ring.glb, measured to the vertices (nominal). The ring is a
	 * 14-gon, so its inner edges come in to 358.77 cm (368 * cos(pi/14)): a 30 m gate's narrowest clearance is
	 * 29.25 m. Accepted: the ring has no collision and ships pass through its body (design 5.1).
	 */
	constexpr double WarpGateInnerRadiusCm = 368.0;

	/**
	 * The transform that puts a warp gate on a gate of the shape: gate 0 is A, any other index is B. The gate's
	 * location is the gate's, local +Y is outward (A: from B toward A; B: from A toward B, so each gate faces away
	 * from the tunnel) and local +Z is the SlideFrame Up of that outward direction (world +Z without its outward
	 * part, world +X when the axis is vertical). The scale is uniform, GateRadiusCm / WarpGateInnerRadiusCm, and 0
	 * when the gate radius is 0 or below. With the gates under 1 cm apart the axis falls back to +X, like the math's,
	 * so A's front is -X and B's is +X.
	 */
	SEIKANKYUBIN_API FTransform WarpGateTransform(const SKKBExpresswayMath::FShape& Shape, int32 GateIndex);

	/**
	 * How strongly a point reads as inside the tunnel, 0 to 1. It is 0 with no drawable length (under 1 cm between
	 * the gates, as the drawing's threshold), outside the corridor's two gate planes, or outside the profile at that
	 * point. Inside, it is the product of three smoothsteps: the distance to the wall over WallFadeCm, the distance
	 * past gate A over GateFadeCm, and the distance before gate B over the same. A fade of 0 or below makes its
	 * factor a step (1 inside). The two lengths are separate because the wall fade must stay well under the tube
	 * radius while the gate fade spans a few frames at 372 m/s.
	 */
	SEIKANKYUBIN_API double TunnelInsideAmount(const SKKBExpresswayMath::FShape& Shape, const FVector& PointCm,
		double GateFadeCm, double WallFadeCm);
}
