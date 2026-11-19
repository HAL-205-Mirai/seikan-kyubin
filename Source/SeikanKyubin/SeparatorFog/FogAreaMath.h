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

	/** Half-size of the smallest axis-aligned box that holds the shape. */
	SEIKANKYUBIN_API FVector BoundsHalfExtent(const FShape& Shape);

	/** A straight capsule the clouds keep clear of, in world cm. */
	struct FCorridor
	{
		FVector StartCm = FVector::ZeroVector;
		FVector EndCm = FVector::ZeroVector;
		double RadiusCm = 0.0;
	};

	/** The corridors that come within their radius plus ReachCm of the bounds of an area at OriginCm turned by Rotation, nearest the centre first. */
	SEIKANKYUBIN_API TArray<FCorridor> CorridorsThroughArea(const FShape& Shape, const FVector& OriginCm, const FQuat& Rotation,
		TArrayView<const FCorridor> Corridors, double ReachCm);

	/**
	 * Whether the bounding boxes of two areas, each at its origin turned by its rotation, overlap; touching counts.
	 * For the ellipsoid and the donut the box is larger than the shape, so the answer can be yes where the clouds do not meet.
	 */
	SEIKANKYUBIN_API bool BoundsOverlap(const FShape& ShapeA, const FVector& OriginA, const FQuat& RotationA,
		const FShape& ShapeB, const FVector& OriginB, const FQuat& RotationB);
}
