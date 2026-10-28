#include "Flight/Telemetry/MiniGaugeMath.h"

#include "Flight/Control/FlightMath.h"

namespace MiniGaugeMath
{
	FVector CubeDirection(EThrustCube Cube)
	{
		static const FVector Directions[] = {
			FVector::ForwardVector, FVector::BackwardVector, FVector::RightVector,
			FVector::LeftVector, FVector::UpVector, FVector::DownVector,
		};
		static_assert(UE_ARRAY_COUNT(Directions) == NumCubes, "one direction per EThrustCube");
		return Directions[FMath::Clamp(static_cast<int32>(Cube), 0, NumCubes - 1)];
	}

	float StretchedLength(EThrustCube Cube, const FVector& Vector, float BaseLength, float MaxStretch)
	{
		const double Toward = FMath::Clamp(FVector::DotProduct(CubeDirection(Cube), Vector), 0.0, 1.0);
		return static_cast<float>(BaseLength + MaxStretch * Toward);
	}

	float CubeLength(EThrustCube Cube, const FVector& ThrustInput, const FShipFlightParams& P)
	{
		return StretchedLength(Cube, -ThrustInput, P.MiniCubeSize, P.MiniMaxStretch);
	}

	FTransform CubeTransform(EThrustCube Cube, float LengthM, const FShipFlightParams& P)
	{
		const FVector Dir = CubeDirection(Cube);
		const double Offset = (P.MiniCoreRadius + 0.5 * LengthM) * FlightMath::CmPerMeter;
		return FTransform(FRotationMatrix::MakeFromX(Dir).ToQuat(), Dir * Offset, FVector(LengthM, P.MiniCubeSize, P.MiniCubeSize));
	}

	FQuat Rotation(const FShipFlightParams& P)
	{
		const FRotator& R = P.MiniGaugeRotation;
		return FQuat(FRotator(R.Pitch, 0.0, 0.0)) * FQuat(FRotator(0.0, R.Yaw, 0.0)) * FQuat(FRotator(0.0, 0.0, R.Roll));
	}

	FVector Anchor(float HorizontalFOVDeg, float AspectRatio, const FShipFlightParams& P)
	{
		const double Distance = P.MiniGaugeDistance * FlightMath::CmPerMeter;
		const double HalfWidth = Distance * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp<double>(HorizontalFOVDeg, FlightParamLimits::MinCameraFOV, FlightParamLimits::MaxCameraFOV) * 0.5));
		const double HalfHeight = HalfWidth / FMath::Max<double>(AspectRatio, 0.1);
		return FVector(Distance, -HalfWidth * P.MiniGaugeScreen.X, -HalfHeight * P.MiniGaugeScreen.Y);
	}
}
