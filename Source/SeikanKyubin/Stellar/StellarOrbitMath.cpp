#include "Stellar/StellarOrbitMath.h"

#include "Stellar/StellarSystemDefinition.h"

FVector StellarOrbitMath::CenteredMeshOffset(const FVector& BoundsOrigin, float Scale)
{
	return -BoundsOrigin * Scale;
}

float StellarOrbitMath::SemiMinorAxisOf(const FOrbitDefinition& Orbit)
{
	return Orbit.Shape == EStellarOrbitShape::Circle ? Orbit.SemiMajorAxis : Orbit.SemiMinorAxis;
}

FTransform StellarOrbitMath::OrbitLocalTransform(const FOrbitDefinition& Orbit)
{
	return FTransform(Orbit.PlaneOrientation, Orbit.CenterOffset);
}

FVector StellarOrbitMath::LocalPointAtPhase(double SemiMajorAxis, double SemiMinorAxis, double PhaseDeg)
{
	const double PhaseRad = FMath::DegreesToRadians(PhaseDeg);
	return FVector(SemiMajorAxis * FMath::Cos(PhaseRad), SemiMinorAxis * FMath::Sin(PhaseRad), 0.0);
}

double StellarOrbitMath::PhaseAt(double InitialPhaseDeg, double SpeedDegS, double ElapsedS)
{
	const double PhaseDeg = FMath::Fmod(InitialPhaseDeg + SpeedDegS * ElapsedS, 360.0);
	return PhaseDeg < 0.0 ? PhaseDeg + 360.0 : PhaseDeg;
}

FQuat StellarOrbitMath::SpinAt(const FVector& SpinAxis, double SpinSpeedDegS, double ElapsedS)
{
	const double AngleDeg = FMath::Fmod(SpinSpeedDegS * ElapsedS, 360.0);
	return FQuat(SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), FMath::DegreesToRadians(AngleDeg));
}

FQuat StellarOrbitMath::SwayAt(const FVector& SpinAxis, double AmplitudeDeg, double PeriodS, double ElapsedS)
{
	if (PeriodS <= 0.0) return FQuat::Identity;
	const double AngleDeg = AmplitudeDeg * FMath::Sin(UE_DOUBLE_TWO_PI * FMath::Fmod(ElapsedS, PeriodS) / PeriodS);
	return FQuat(SpinAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), FMath::DegreesToRadians(AngleDeg));
}

FVector StellarOrbitMath::RevolveAroundUp(const FVector& LocalLocation, double SpeedDegS, double ElapsedS)
{
	return FQuat(FVector::UpVector, FMath::DegreesToRadians(PhaseAt(0.0, SpeedDegS, ElapsedS))).RotateVector(LocalLocation);
}

TOptional<double> StellarOrbitMath::PeriodSeconds(double SpeedDegS, double TimeScale)
{
	const double EffectiveSpeedDegS = FMath::Abs(SpeedDegS * TimeScale);
	return EffectiveSpeedDegS < KINDA_SMALL_NUMBER ? TOptional<double>() : TOptional<double>(360.0 / EffectiveSpeedDegS);
}

FString StellarOrbitMath::FormatPeriod(TOptional<double> Seconds)
{
	return Seconds ? FString::Printf(TEXT("%.1f s"), *Seconds) : FString(TEXT("Stopped"));
}
