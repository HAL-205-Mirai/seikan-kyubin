#pragma once

#include "CoreMinimal.h"
#include "WorldBoundaryMath.generated.h"

UENUM(BlueprintType)
enum class EWorldBoundaryShape : uint8
{
	Sphere,
	Box,
	Spheroid
};

namespace WorldBoundaryMath
{
struct FBoundary
{
	EWorldBoundaryShape Shape = EWorldBoundaryShape::Sphere;
	FVector Centre = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	double Extent = 26000.0;
	// Spheroid only: the half height along the local Z axis; Extent is the equator's radius.
	double Height = 26000.0;
};

// A spheroid squashed along its local Z by Extent / Height is a sphere of radius Extent; a sphere passes unchanged.
// ponytail: the ship's radius is squashed too, so its clearance at the poles shrinks by Height / Extent.
inline FVector ToSphereSpace(const FBoundary& Boundary, const FVector& Vector)
{
	if (Boundary.Shape != EWorldBoundaryShape::Spheroid) return Vector;
	FVector Local = Boundary.Rotation.UnrotateVector(Vector);
	Local.Z *= Boundary.Extent / Boundary.Height;
	return Local;
}

inline double DistanceToBoundaryCm(const FBoundary& Boundary, const FVector& Location)
{
	const FVector Offset = Location - Boundary.Centre;
	if (Boundary.Shape == EWorldBoundaryShape::Box)
	{
		const FVector Local = Boundary.Rotation.UnrotateVector(Offset);
		return Boundary.Extent - FMath::Max3(FMath::Abs(Local.X), FMath::Abs(Local.Y), FMath::Abs(Local.Z));
	}
	return Boundary.Extent - ToSphereSpace(Boundary, Offset).Size();
}

inline FVector FromSphereSpace(const FBoundary& Boundary, FVector Vector)
{
	if (Boundary.Shape != EWorldBoundaryShape::Spheroid) return Vector;
	Vector.Z *= Boundary.Height / Boundary.Extent;
	return Boundary.Rotation.RotateVector(Vector);
}

struct FContactState
{
	bool bArmed = false;

	void Reset() { bArmed = false; }

	// Centre is sampled before projection; a reset suppresses contact until the sphere separates by 2 cm.
	bool Sample(const FBoundary& Boundary, double Radius, const FVector& Centre, FVector& SurfacePoint)
	{
		const double Limit = Boundary.Extent - Radius;
		FVector Offset = Centre - Boundary.Centre;
		double Distance;
		FVector Normal;
		if (Boundary.Shape != EWorldBoundaryShape::Box)
		{
			Offset = ToSphereSpace(Boundary, Offset);
			Distance = Offset.Size();
			Normal = Offset.GetSafeNormal();
		}
		else
		{
			Offset = Boundary.Rotation.UnrotateVector(Offset);
			int32 Axis = 0;
			if (FMath::Abs(Offset.Y) > FMath::Abs(Offset.X)) Axis = 1;
			if (FMath::Abs(Offset.Z) > FMath::Abs(Offset[Axis])) Axis = 2;
			Distance = FMath::Abs(Offset[Axis]);
			Normal = FVector::ZeroVector;
			Normal[Axis] = Offset[Axis] < 0.0 ? -1.0 : 1.0;
		}
		if (Distance < Limit - 2.0)
		{
			bArmed = true;
			return false;
		}
		if (Distance < Limit || !bArmed) return false;
		bArmed = false;
		if (Boundary.Shape != EWorldBoundaryShape::Box)
		{
			SurfacePoint = Boundary.Centre + FromSphereSpace(Boundary, Normal * Boundary.Extent);
		}
		else
		{
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				Offset[Axis] = Normal[Axis] != 0.0 ? Normal[Axis] * Boundary.Extent
					: FMath::Clamp(Offset[Axis], -Boundary.Extent, Boundary.Extent);
			}
			SurfacePoint = Boundary.Centre + Boundary.Rotation.RotateVector(Offset);
		}
		return true;
	}
};

// Centre is the world-space centre of the actual collision sphere, not the actor origin.
inline bool Constrain(const FBoundary& Boundary, double Radius, FVector& Centre, FVector& Velocity)
{
	if (Boundary.Centre.ContainsNaN() || Centre.ContainsNaN() || Velocity.ContainsNaN()
		|| (Boundary.Shape != EWorldBoundaryShape::Sphere && (Boundary.Rotation.ContainsNaN() || !Boundary.Rotation.IsNormalized()))
		|| (Boundary.Shape == EWorldBoundaryShape::Spheroid && (!FMath::IsFinite(Boundary.Height) || Radius >= Boundary.Height))
		|| !FMath::IsFinite(Boundary.Extent) || !FMath::IsFinite(Radius)
		|| Radius < 0.0 || Radius >= Boundary.Extent)
	{
		return false;
	}

	const double Limit = Boundary.Extent - Radius;
	if (Boundary.Shape != EWorldBoundaryShape::Box)
	{
		const FVector Offset = ToSphereSpace(Boundary, Centre - Boundary.Centre);
		const double Distance = Offset.Size();
		if (Distance >= Limit)
		{
			const FVector Normal = Distance > 0.0 ? Offset / Distance : FVector::ForwardVector;
			Centre = Boundary.Centre + FromSphereSpace(Boundary, Normal * Limit);
			FVector SurfaceNormal = Normal;
			if (Boundary.Shape == EWorldBoundaryShape::Spheroid)
			{
				// A normal scales inversely to the squash; removing the sphere-space normal instead would speed up the slide.
				SurfaceNormal.Z *= Boundary.Extent / Boundary.Height;
				SurfaceNormal = Boundary.Rotation.RotateVector(SurfaceNormal).GetSafeNormal();
			}
			Velocity -= SurfaceNormal * FMath::Max(0.0, FVector::DotProduct(Velocity, SurfaceNormal));
		}
	}
	else
	{
		FVector LocalCentre = Boundary.Rotation.UnrotateVector(Centre - Boundary.Centre);
		if (FMath::Abs(LocalCentre.X) < Limit && FMath::Abs(LocalCentre.Y) < Limit && FMath::Abs(LocalCentre.Z) < Limit)
		{
			return true;
		}
		FVector LocalVelocity = Boundary.Rotation.UnrotateVector(Velocity);
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (LocalCentre[Axis] >= Limit)
			{
				LocalCentre[Axis] = Limit;
				LocalVelocity[Axis] = FMath::Min(LocalVelocity[Axis], 0.0);
			}
			else if (LocalCentre[Axis] <= -Limit)
			{
				LocalCentre[Axis] = -Limit;
				LocalVelocity[Axis] = FMath::Max(LocalVelocity[Axis], 0.0);
			}
		}
		Centre = Boundary.Centre + Boundary.Rotation.RotateVector(LocalCentre);
		Velocity = Boundary.Rotation.RotateVector(LocalVelocity);
	}
	return true;
}

inline bool ConstrainBody(const FBoundary& Boundary, double Radius, const FVector& SphereOffset,
	const FVector& CentreOfMass, const FQuat& Rotation, const FVector& AngularVelocity,
	FVector& Position, FVector& LinearVelocity)
{
	const FVector Offset = Rotation.RotateVector(SphereOffset);
	FVector Centre = Position + Offset;
	const FVector OriginalCentre = Centre;
	const FVector RotationalVelocity = FVector::CrossProduct(AngularVelocity, Offset - Rotation.RotateVector(CentreOfMass));
	FVector Velocity = LinearVelocity + RotationalVelocity;
	if (!Constrain(Boundary, Radius, Centre, Velocity)) return false;
	Position += Centre - OriginalCentre;
	LinearVelocity = Velocity - RotationalVelocity;
	return true;
}
}
