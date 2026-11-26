#pragma once

#include "CoreMinimal.h"
#include "FogAreaMath.generated.h"

UENUM(BlueprintType)
enum class EFogAreaShape : uint8
{
	Box,
	/** An ellipsoid: each axis has its own radius. */
	Sphere,
	/** A ring lying in the area's XY plane. */
	Donut,
};

/**
 * The region a fog area fills, in the area's own axes; lengths are cm.
 * Shaders/FogArea.ush mirrors SignedDistance: change both sides together.
 */
namespace FogAreaMath
{
	struct FShape
	{
		EFogAreaShape Kind = EFogAreaShape::Box;
		/** Box: half-size along each axis. Sphere: radius along each axis. */
		FVector ExtentCm = FVector(60000.0, 20000.0, 15000.0);
		/** Donut: from the centre to the middle of the tube, and the tube's radius. */
		double RingRadiusCm = 40000.0;
		double TubeRadiusCm = 12000.0;
	};

	/** Distance from a point to the shape's surface: negative inside. For the ellipsoid it is a close estimate. */
	SEIKANKYUBIN_API double SignedDistance(const FShape& Shape, const FVector& Local);

	/**
	 * Ray-march steps for an area whose surface is OutsideCm from the ship (0 or less inside): NearSteps at the
	 * surface, falling evenly to FarSteps at FarFromCm and staying there. Never more than NearSteps; FarFromCm 0
	 * keeps NearSteps everywhere.
	 */
	SEIKANKYUBIN_API double StepsAtDistance(double NearSteps, double FarSteps, double OutsideCm, double FarFromCm);

	/** Half-size of the smallest axis-aligned box that holds the shape. */
	SEIKANKYUBIN_API FVector BoundsHalfExtent(const FShape& Shape);

	/**
	 * An expressway's drawn tunnel the clouds keep clear of, in world cm: SKKBExpresswayLook::LookProfileRadiusCm's
	 * shape, a tube that flares to each gate as u^FlarePower over FunnelCm (u = 1 at the gate).
	 */
	struct FCorridor
	{
		FVector StartCm = FVector::ZeroVector;
		FVector EndCm = FVector::ZeroVector;
		double TubeRadiusCm = 0.0;
		double GateRadiusCm = 0.0;
		/** At most half the corridor; 0 keeps the tube radius to the gates. */
		double FunnelCm = 0.0;
		/** 1 or more. */
		double FlarePower = 1.0;
	};

	/**
	 * Distance from a point to the corridor's wall: negative inside. Past a gate it is the distance to the gate's
	 * opening. Shaders/FogArea.ush mirrors it: change both sides together.
	 */
	SEIKANKYUBIN_API double CorridorWallDistance(const FCorridor& Corridor, const FVector& PointCm);

	/** The corridors whose wall comes within ReachCm of the bounds of an area at OriginCm turned by Rotation, nearest the centre first. */
	SEIKANKYUBIN_API TArray<FCorridor> CorridorsThroughArea(const FShape& Shape, const FVector& OriginCm, const FQuat& Rotation,
		TArrayView<const FCorridor> Corridors, double ReachCm);

	/**
	 * Whether the bounding boxes of two areas, each at its origin turned by its rotation, overlap; touching counts.
	 * For the ellipsoid and the donut the box is larger than the shape, so the answer can be yes where the clouds do not meet.
	 */
	SEIKANKYUBIN_API bool BoundsOverlap(const FShape& ShapeA, const FVector& OriginA, const FQuat& RotationA,
		const FShape& ShapeB, const FVector& OriginB, const FQuat& RotationB);
}
