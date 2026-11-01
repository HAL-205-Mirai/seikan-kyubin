#include "World/SolarSystemLayout.h"

namespace SolarSystemLayoutPrivate
{
	// Seed 12345 is defined on Mulberry32. FRandomStream does not reproduce that table.
	struct FMulberry32
	{
		uint32 State;

		explicit FMulberry32(uint32 Seed) : State(Seed) {}

		double Next01()
		{
			State += 0x6D2B79F5u;
			uint32 Z = State;
			Z = (Z ^ (Z >> 15)) * (Z | 1u);
			Z ^= Z + ((Z ^ (Z >> 7)) * (Z | 61u));
			return static_cast<double>(Z ^ (Z >> 14)) / 4294967296.0;
		}
	};

	constexpr uint32 AngleStreamSalt = 0xA17Eu;

	// The spec gives planet 1 a 5.3333u radius, which is 533.3333uu: the 400uu radius plus the
	// 133.333uu half-storey of the tallest city tower.
	constexpr float PlanetBCollisionRadius = static_cast<float>(1600.0 / 3.0);

	// Two in-plane axes of the orbit. Reference avoids the degenerate cross product near a
	// normal that is parallel to it.
	void OrbitBasis(const FVector& OrbitNormal, FVector& OutAxisU, FVector& OutAxisV)
	{
		const FVector Normal = OrbitNormal.GetSafeNormal();
		const FVector Reference = FMath::Abs(Normal.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
		OutAxisU = FVector::CrossProduct(Reference, Normal).GetSafeNormal();
		OutAxisV = FVector::CrossProduct(Normal, OutAxisU);
	}

	// A zero normal has no plane: every ring segment would collapse into one point and every
	// planet on the orbit would stack at the centre.
	FVector PlaneNormalOrUp(const FVector& OrbitNormal)
	{
		return OrbitNormal.Size() < UE_KINDA_SMALL_NUMBER ? FVector::UpVector : OrbitNormal;
	}
}

FVector SolarSystemLayout::OrbitPointAtAngle(
	const FVector& Center, double OrbitRadius, const FVector& OrbitNormal, double AngleDegrees)
{
	// Both directions share the +Z fallback, so a zero normal still gives a point on that plane.
	const FVector Normal = SolarSystemLayoutPrivate::PlaneNormalOrUp(OrbitNormal);

	FVector AxisU;
	FVector AxisV;
	SolarSystemLayoutPrivate::OrbitBasis(Normal, AxisU, AxisV);

	const double Angle = FMath::DegreesToRadians(AngleDegrees);
	return Center + OrbitRadius * (FMath::Cos(Angle) * AxisU + FMath::Sin(Angle) * AxisV);
}

float SolarSystemLayout::OrbitAngleAtPoint(
	const FVector& Center, const FVector& OrbitNormal, const FVector& WorldPoint)
{
	const FVector Normal = SolarSystemLayoutPrivate::PlaneNormalOrUp(OrbitNormal);

	FVector AxisU;
	FVector AxisV;
	SolarSystemLayoutPrivate::OrbitBasis(Normal, AxisU, AxisV);

	const FVector Delta = WorldPoint - Center;
	return static_cast<float>(FMath::RadiansToDegrees(
		FMath::Atan2(FVector::DotProduct(Delta, AxisV), FVector::DotProduct(Delta, AxisU))));
}

TArray<FPlanetLayout> SolarSystemLayout::GenerateSolarSystemLayout(
	const FSolarSystemGeneratorDefaults& GeneratorDefaults, uint32 Seed)
{
	using namespace SolarSystemLayoutPrivate;

	const int32 PlanetCount = GeneratorDefaults.OrbitRadii.Num();
	if (PlanetCount <= 0)
	{
		return {};
	}

	FMulberry32 LayoutStream(Seed);
	FMulberry32 AngleStream(Seed ^ AngleStreamSalt);

	const double OuterRadius = GeneratorDefaults.OrbitRadii.Last();

	TArray<FPlanetLayout> Planets;
	Planets.Reserve(PlanetCount);

	for (int32 Index = 0; Index < PlanetCount; ++Index)
	{
		const double LayoutValue = LayoutStream.Next01();
		const double NodeValue = AngleStream.Next01();
		const double SignValue = AngleStream.Next01();

		const double OrbitRadius = GeneratorDefaults.OrbitRadii[Index];
		// A zero outer radius has no radial ratio, so the tilt stays flat instead of turning into NaN.
		const double Radial = OuterRadius > 0.0 ? OrbitRadius / OuterRadius : 0.0;
		const double Tilt = FMath::DegreesToRadians(static_cast<double>(GeneratorDefaults.TiltMaxDegrees)) * Radial * Radial * LayoutValue;
		const double Node = 2.0 * UE_DOUBLE_PI * NodeValue;
		const double Sign = SignValue < 0.5 ? -1.0 : 1.0;
		const double CosTilt = FMath::Cos(Tilt);
		const double SinTilt = FMath::Sin(Tilt);
		const double CosNode = FMath::Cos(Node);
		const double SinNode = FMath::Sin(Node);

		FPlanetLayout Planet;
		Planet.Id = FString::Printf(TEXT("planet-%d"), Index);
		Planet.OrbitRadius = static_cast<float>(OrbitRadius);
		Planet.VisualRadius = GeneratorDefaults.VisualRadius;
		Planet.CollisionRadius = Index == 1 ? PlanetBCollisionRadius : GeneratorDefaults.VisualRadius;
		Planet.Color = GeneratorDefaults.Palette.IsValidIndex(Index) ? GeneratorDefaults.Palette[Index] : FLinearColor::White;
		// UE axes directly. Not a prototype-space vector mapped afterwards.
		Planet.OrbitNormal = FVector(SinTilt * CosNode, SinTilt * SinNode, CosTilt);
		// The prototype direction, converted to the orbit angle the actor side also takes: the table
		// and the actors then use one orbit implementation instead of two.
		const FVector PrototypePoint = Sign * OrbitRadius * FVector(-CosTilt * CosNode, -CosTilt * SinNode, SinTilt);
		FVector AxisU;
		FVector AxisV;
		OrbitBasis(Planet.OrbitNormal, AxisU, AxisV);
		Planet.OrbitAngleDegrees = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(
			FVector::DotProduct(PrototypePoint, AxisV), FVector::DotProduct(PrototypePoint, AxisU))));
		Planet.Position = OrbitPointAtAngle(FVector::ZeroVector, OrbitRadius, Planet.OrbitNormal, Planet.OrbitAngleDegrees);
		Planets.Add(Planet);
	}

	return Planets;
}
