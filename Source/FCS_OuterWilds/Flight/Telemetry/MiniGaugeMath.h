#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/ShipFlightParams.h"
#include "Misc/EnumRange.h"

/** The six thrust gauge cubes, one per control-frame direction; the value indexes every per-cube array. */
enum class EThrustCube : uint8
{
	Forward,
	Back,
	Right,
	Left,
	Up,
	Down,
	Count
};
ENUM_RANGE_BY_COUNT(EThrustCube, EThrustCube::Count)

/** The miniature six-cube thrust gauge fixed in the lower-left of the camera view (Outer Wilds mode). */
namespace MiniGaugeMath
{
	inline constexpr int32 NumCubes = static_cast<int32>(EThrustCube::Count);

	/** Unit direction of a gauge cube in the control frame. */
	FCS_OUTERWILDS_API FVector CubeDirection(EThrustCube Cube);

	/** BaseLength plus MaxStretch times the fraction of Vector pointing the cube's way (same unit as the inputs). */
	FCS_OUTERWILDS_API float StretchedLength(EThrustCube Cube, const FVector& Vector, float BaseLength, float MaxStretch);

	/** Cube length in m. The gauge shows exhaust: thrust toward a side stretches the opposite cube. */
	FCS_OUTERWILDS_API float CubeLength(EThrustCube Cube, const FVector& ThrustInput, const FShipFlightParams& P);

	/** Gauge-relative transform (cm) of a cube: inner face at MiniCoreRadius, growing outward. Gauge axes are the control frame. */
	FCS_OUTERWILDS_API FTransform CubeTransform(EThrustCube Cube, float LengthM, const FShipFlightParams& P);

	/**
	 * Camera-relative gauge rotation: yaw about the gauge's up axis first, then pitch about the camera's
	 * right axis, so the up cube stays vertical on screen while forward/back become visible.
	 */
	FCS_OUTERWILDS_API FQuat Rotation(const FShipFlightParams& P);

	/** Camera-relative gauge centre (cm; X forward, Y right, Z up) in the lower-left of a view with this FOV and aspect. */
	FCS_OUTERWILDS_API FVector Anchor(float HorizontalFOVDeg, float AspectRatio, const FShipFlightParams& P);
}
