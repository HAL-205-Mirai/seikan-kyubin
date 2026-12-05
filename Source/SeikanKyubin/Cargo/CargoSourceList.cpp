#include "Cargo/CargoSourceList.h"

#include "Cargo/CargoSourceActor.h"
#include "Components/LineBatchComponent.h"
#include "Math/RandomStream.h"
#include "Misc/DataValidation.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

DEFINE_LOG_CATEGORY_STATIC(LogCargoSource, Log, All);

namespace CargoSourcePrivate
{
	const FLinearColor RangeColour(0.2f, 0.8f, 1.f);
	constexpr int32 RangeSegments = 24;

	/** Uniform in the shell's volume, not its radius, so the cargo do not crowd its inner side. */
	double GetShellRadius(FRandomStream& Stream, const double MinCm, const double MaxCm)
	{
		const double MinCubed = MinCm * MinCm * MinCm;
		const double MaxCubed = MaxCm * MaxCm * MaxCm;
		return FMath::Pow(FMath::Lerp(MinCubed, MaxCubed, double(Stream.FRand())), 1.0 / 3.0);
	}

#if WITH_EDITOR
	/** Keeps Min at or below Max, moving the end the user did not edit. */
	void KeepIntervalOrdered(FFloatInterval& Range, const FPropertyChangedEvent& PropertyChangedEvent)
	{
		if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(FFloatInterval, Min))
		{
			Range.Min = FMath::Min(Range.Min, Range.Max);
		}
		else
		{
			Range.Max = FMath::Max(Range.Max, Range.Min);
		}
	}
#endif
}

FVector UCargoSource::GetAnyPerpendicular(const FVector& Axis)
{
	const FVector Helper = FMath::Abs(Axis.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
	return FVector::CrossProduct(Axis, Helper).GetSafeNormal();
}

AActor* UCargoSource::FindCentreActor(const AStellarSystemActor& SystemActor) const
{
	return const_cast<AStellarSystemActor*>(&SystemActor);
}

FCargoSpin UCargoSource::RollSpin(FRandomStream& Stream) const
{
	const auto RollSigned = [&Stream](const FFloatInterval& Range)
	{
		const float Speed = FMath::Lerp(Range.Min, Range.Max, Stream.FRand());
		return Stream.FRand() < 0.5f ? -Speed : Speed;
	};

	FCargoSpin Spin;
	Spin.StartRotation = FQuat(Stream.VRand(), Stream.FRandRange(0.0, UE_TWO_PI));
	Spin.SpinAxis = Stream.VRand();
	Spin.SpinDegS = RollSigned(SpinDegSRange);
	Spin.WobbleAxis = Stream.VRand();
	Spin.WobbleDegS = RollSigned(WobbleDegSRange);
	return Spin;
}

TArray<FFieldCargo> UScatterCargoSource::Generate(const FCargoSourceContext& Context) const
{
	using namespace CargoSourcePrivate;

	TArray<TInterval<double>> GrownSweptRadii = Context.SweptRadii;
	for (TInterval<double>& Swept : GrownSweptRadii)
	{
		Swept.Expand(ClearanceCm);
	}
	// A flattened orbit still crosses the centre actor's flat plane at its full radius, where the planets' paths lie,
	// so one whose radius is outside every swept interval does not meet a planet on a flat path.
	const auto IsFree = [&](const FVector& Offset)
	{
		const FVector Point = Context.CentreCm + Flatten(Offset, Context);
		const double RadiusCm = Offset.Size();
		return !Context.Obstacles.ContainsByPredicate([&](const FSphere& Obstacle)
		{
			return FVector::Dist(Point, Obstacle.Center) < Obstacle.W + ClearanceCm;
		}) && !GrownSweptRadii.ContainsByPredicate(
			[RadiusCm](const TInterval<double>& Swept) { return Swept.Contains(RadiusCm); });
	};
	TArray<FFieldCargo> Generated;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const uint32 CargoHash = HashCombine(GetTypeHash(Context.Seed), GetTypeHash(Index));
		FRandomStream Stream(static_cast<int32>(CargoHash));
		FVector Offset;
		int32 Tries = 0;
		do
		{
			Offset = Stream.VRand() * GetShellRadius(Stream, MinRadiusCm, MaxRadiusCm);
			++Tries;
		}
		while (!IsFree(Offset) && Tries < MaxPlacementTries);
		if (!IsFree(Offset))
		{
			UE_LOG(LogCargoSource, Warning, TEXT("%s: no free start point for cargo %d; left out."), *GetName(), Index);
			continue;
		}

		FCargoOrbit Orbit;
		Orbit.CentreActor = Context.CentreActor;
		Orbit.CentreCm = Context.CentreCm;
		Orbit.StartAxis = Offset.GetSafeNormal();
		const FQuat Tilt(Orbit.StartAxis, Stream.FRandRange(0.0, UE_TWO_PI));
		Orbit.TangentAxis = Tilt.RotateVector(GetAnyPerpendicular(Orbit.StartAxis));
		Orbit.RadiusCm = Offset.Size();
		const double Speed = Stream.FRandRange(SpeedRangeCmS.Min, SpeedRangeCmS.Max);
		const double Turn = Stream.FRand() < 0.5f ? -1.0 : 1.0;
		Orbit.AngularSpeedRadS = Orbit.RadiusCm > UE_KINDA_SMALL_NUMBER ? Turn * Speed / Orbit.RadiusCm : 0.0;
		Orbit.StartAxis = Flatten(Orbit.StartAxis, Context);
		Orbit.TangentAxis = Flatten(Orbit.TangentAxis, Context);

		FRandomStream LookStream(static_cast<int32>(HashCombine(CargoHash, GetTypeHash(1))));
		FFieldCargo& One = Generated.AddDefaulted_GetRef();
		One.Orbit = Orbit;
		One.Scale = FMath::Lerp(ScaleRange.Min, ScaleRange.Max, LookStream.FRand());
		One.Spin = RollSpin(LookStream);
	}
	return Generated;
}

TSubclassOf<ACargoSourceActor> UScatterCargoSource::GetActorClass() const
{
	return ACargoScatterActor::StaticClass();
}

TSubclassOf<ACargoSourceActor> URingCargoSource::GetActorClass() const
{
	return ACargoRingActor::StaticClass();
}

TSubclassOf<ACargoSourceActor> UThrustCargoSource::GetActorClass() const
{
	return ACargoThrustActor::StaticClass();
}

FVector UScatterCargoSource::Flatten(const FVector& Offset, const FCargoSourceContext& Context) const
{
	const AActor* CentreActor = Context.CentreActor.Get();
	const FVector Up = CentreActor ? CentreActor->GetActorUpVector() : FVector::UpVector;
	const double HeightShare = MaxRadiusCm > UE_KINDA_SMALL_NUMBER ? MaxHeightCm / MaxRadiusCm : 1.0;
	return Offset + Up * ((HeightShare - 1.0) * Offset.Dot(Up));
}

void UScatterCargoSource::DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const
{
	using namespace CargoSourcePrivate;

	const AActor* CentreActor = Context.CentreActor.Get();
	const FQuat Rotation = CentreActor ? CentreActor->GetActorQuat() : FQuat::Identity;
	const FVector Forward = Rotation.GetForwardVector();
	const FVector Right = Rotation.GetRightVector();
	const FVector Up = Flatten(Rotation.GetUpVector(), Context);
	for (const float RadiusCm : {MinRadiusCm, MaxRadiusCm})
	{
		Lines.DrawCircle(Context.CentreCm, Forward, Right, RangeColour, RadiusCm, RangeSegments, SDPG_World);
		Lines.DrawCircle(Context.CentreCm, Forward, Up, RangeColour, RadiusCm, RangeSegments, SDPG_World);
		Lines.DrawCircle(Context.CentreCm, Right, Up, RangeColour, RadiusCm, RangeSegments, SDPG_World);
	}
}

TArray<FName> UBodyCargoSource::GetBodyIdOptions() const
{
	TArray<FName> Options;
	if (System)
	{
		for (const FStarDefinition& Star : System->Stars)
		{
			Options.Add(Star.StarId);
		}
		for (const FPlanetDefinition& Planet : System->Planets)
		{
			Options.Add(Planet.PlanetId);
		}
	}
	return Options;
}

AActor* UBodyCargoSource::FindCentreActor(const AStellarSystemActor& SystemActor) const
{
	if (AStar* Star = SystemActor.FindStar(BodyId))
	{
		return Star;
	}
	return SystemActor.FindPlanet(BodyId);
}

TArray<FFieldCargo> URingCargoSource::Generate(const FCargoSourceContext& Context) const
{
	const FVector RingNormal = GetRingNormal(Context);
	const FVector StartReference = GetAnyPerpendicular(RingNormal);
	const double InnerSquared = FMath::Square(double(InnerRadiusCm));
	const double OuterSquared = FMath::Square(double(OuterRadiusCm));

	TArray<FFieldCargo> Generated;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const uint32 CargoHash = HashCombine(GetTypeHash(Context.Seed), GetTypeHash(Index));
		FRandomStream Stream(static_cast<int32>(CargoHash));

		FCargoOrbit Orbit;
		Orbit.CentreActor = Context.CentreActor;
		Orbit.CentreCm = Context.CentreCm;
		// Uniform in the ring's area, not its radius, so the cargo do not crowd its inner edge.
		Orbit.RadiusCm = FMath::Sqrt(FMath::Lerp(InnerSquared, OuterSquared, double(Stream.FRand())));
		Orbit.StartAxis = FQuat(RingNormal, Stream.FRandRange(0.0, UE_TWO_PI)).RotateVector(StartReference);
		Orbit.TangentAxis = FVector::CrossProduct(RingNormal, Orbit.StartAxis);
		Orbit.HeightOffsetCm = Stream.FRandRange(HeightRangeCm.Min, HeightRangeCm.Max);
		const double Speed = Stream.FRandRange(SpeedRangeCmS.Min, SpeedRangeCmS.Max);
		Orbit.AngularSpeedRadS = Orbit.RadiusCm > UE_KINDA_SMALL_NUMBER ? Speed / Orbit.RadiusCm : 0.0;

		FRandomStream LookStream(static_cast<int32>(HashCombine(CargoHash, GetTypeHash(1))));
		FFieldCargo& One = Generated.AddDefaulted_GetRef();
		One.Orbit = Orbit;
		One.Scale = FMath::Lerp(ScaleRange.Min, ScaleRange.Max, LookStream.FRand());
		One.Spin = RollSpin(LookStream);
	}
	return Generated;
}

void URingCargoSource::DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const
{
	using namespace CargoSourcePrivate;

	const FVector RingNormal = GetRingNormal(Context);
	const FVector AlongPlane = GetAnyPerpendicular(RingNormal);
	const FVector AcrossPlane = FVector::CrossProduct(RingNormal, AlongPlane);
	for (const float HeightCm : {HeightRangeCm.Min, HeightRangeCm.Max})
	{
		const FVector CircleCentre = Context.CentreCm + RingNormal * HeightCm;
		Lines.DrawCircle(CircleCentre, AlongPlane, AcrossPlane, RangeColour, InnerRadiusCm, RangeSegments, SDPG_World);
		Lines.DrawCircle(CircleCentre, AlongPlane, AcrossPlane, RangeColour, OuterRadiusCm, RangeSegments, SDPG_World);
	}
}

FVector URingCargoSource::GetRingNormal(const FCargoSourceContext& Context) const
{
	const AActor* CentreActor = Context.CentreActor.Get();
	return GetRingNormal(CentreActor ? CentreActor->GetActorQuat() : FQuat::Identity);
}

FVector URingCargoSource::GetRingNormal(const FQuat& BodyRotation) const
{
	return (BodyRotation * PlaneRotation.Quaternion()).RotateVector(FVector::UpVector);
}

FCargoBeltSegment UBeltCargoSource::GetSegment(const int32 BeltSeed, const int32 SegmentIndex) const
{
	const double SegmentSpanDeg = 360.0 / SegmentCount;
	const double ArcDeg = FMath::Min(double(SegmentArcDeg), SegmentSpanDeg);
	FRandomStream SegmentStream(static_cast<int32>(
		HashCombine(HashCombine(GetTypeHash(BeltSeed), GetTypeHash(SegmentIndex)), GetTypeHash(3))));
	FCargoBeltSegment Segment;
	Segment.StartDeg = SegmentIndex * SegmentSpanDeg + SegmentRandomness * SegmentStream.FRand() * (SegmentSpanDeg - ArcDeg);
	Segment.ArcDeg = ArcDeg * (1.0 - SegmentRandomness * SegmentStream.FRand() * 0.5);
	return Segment;
}

TArray<FFieldCargo> UBeltCargoSource::Generate(const FCargoSourceContext& Context) const
{
	const FVector RingNormal = GetRingNormal(Context);
	const FVector StartReference = GetAnyPerpendicular(RingNormal);
	const double InnerSquared = FMath::Square(double(InnerRadiusCm));
	const double OuterSquared = FMath::Square(double(OuterRadiusCm));
	const int32 ClusterCount = SegmentCount * ClustersPerSegment;

	const int32 BeltSeed = Context.Seed + SeedOffset;

	// One angular speed for every cargo, so the clumps and the gaps keep their shape as the belt turns.
	FRandomStream BeltStream(BeltSeed);
	const double BeltSpeed = BeltStream.FRandRange(SpeedRangeCmS.Min, SpeedRangeCmS.Max);
	const double MidRadiusCm = 0.5 * (InnerRadiusCm + OuterRadiusCm);
	const double BeltAngularSpeedRadS = MidRadiusCm > UE_KINDA_SMALL_NUMBER ? BeltSpeed / MidRadiusCm : 0.0;

	TArray<FFieldCargo> Generated;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const uint32 CargoHash = HashCombine(GetTypeHash(BeltSeed), GetTypeHash(Index));
		FRandomStream Stream(static_cast<int32>(CargoHash));

		const int32 ClusterIndex = Index % ClusterCount;
		const int32 SegmentIndex = ClusterIndex / ClustersPerSegment;
		const FCargoBeltSegment Segment = GetSegment(BeltSeed, SegmentIndex);
		FRandomStream ClusterStream(static_cast<int32>(
			HashCombine(HashCombine(GetTypeHash(BeltSeed), GetTypeHash(ClusterIndex)), GetTypeHash(2))));
		const double ClusterAngleRad = FMath::DegreesToRadians(Segment.StartDeg + ClusterStream.FRand() * Segment.ArcDeg);
		const double ClusterCentreRadiusCm = FMath::Sqrt(FMath::Lerp(InnerSquared, OuterSquared, double(ClusterStream.FRand())));
		const double ClusterCentreHeightCm = ClusterStream.FRandRange(HeightRangeCm.Min, HeightRangeCm.Max);

		// X is radial, Y runs along the arc and Z is up.
		const FVector InClump = Stream.VRand() * (ClusterRadiusCm * FMath::Pow(double(Stream.FRand()), 1.0 / 3.0));

		FCargoOrbit Orbit;
		Orbit.CentreActor = Context.CentreActor;
		Orbit.CentreCm = Context.CentreCm;
		Orbit.RadiusCm = ClusterCentreRadiusCm + InClump.X;
		const double AngleRad = ClusterAngleRad + (ClusterCentreRadiusCm > UE_KINDA_SMALL_NUMBER ? InClump.Y / ClusterCentreRadiusCm : 0.0);
		Orbit.StartAxis = FQuat(RingNormal, AngleRad).RotateVector(StartReference);
		Orbit.TangentAxis = FVector::CrossProduct(RingNormal, Orbit.StartAxis);
		Orbit.HeightOffsetCm = ClusterCentreHeightCm + InClump.Z;
		Orbit.AngularSpeedRadS = BeltAngularSpeedRadS;

		FRandomStream LookStream(static_cast<int32>(HashCombine(CargoHash, GetTypeHash(1))));
		FFieldCargo& One = Generated.AddDefaulted_GetRef();
		One.Orbit = Orbit;
		One.Scale = FMath::Lerp(ScaleRange.Min, ScaleRange.Max, LookStream.FRand());
		One.Spin = RollSpin(LookStream);
	}
	return Generated;
}

UThrustCargoSource::UThrustCargoSource()
{
	Jet.MaxCount = 40;
	Jet.EmitIntervalS = 0.09f;
	Jet.ConeHalfAngleDeg = 12.f;
	Jet.SpeedRangeCmS = FFloatInterval(2200.f, 3000.f);
	Jet.LifetimeSRange = FFloatInterval(4.f, 5.f);
	Jet.ScaleInS = 0.3f;
	Jet.ScaleOutS = 1.f;

	Explosion.MaxCount = 50;
	Explosion.EmitIntervalS = 3.f;
	Explosion.BurstCount = 25;
	Explosion.ConeHalfAngleDeg = 180.f;
	Explosion.SpeedRangeCmS = FFloatInterval(2500.f, 4000.f);
	Explosion.SpeedMultiplierEnd = 0.f;
	Explosion.LifetimeSRange = FFloatInterval(5.f, 6.f);
	Explosion.ScaleInS = 0.2f;
	Explosion.ScaleOutS = 1.5f;
}

float UThrustCargoSource::EvaluateEase(const ECargoEase Ease, const float Alpha)
{
	constexpr float Exponent = 2.f;
	switch (Ease)
	{
	case ECargoEase::EaseIn:
		return FMath::InterpEaseIn(0.f, 1.f, Alpha, Exponent);
	case ECargoEase::EaseOut:
		return FMath::InterpEaseOut(0.f, 1.f, Alpha, Exponent);
	case ECargoEase::EaseInOut:
		return FMath::InterpEaseInOut(0.f, 1.f, Alpha, Exponent);
	case ECargoEase::Linear:
	default:
		return Alpha;
	}
}

FVector UThrustCargoSource::RollConeDirection(FRandomStream& Stream, const FVector& ConeAxis, const float HalfAngleDeg)
{
	// Uniform on the spherical cap: the cosine of the angle from the axis is uniform.
	const double CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(double(HalfAngleDeg)));
	const double CosAngle = FMath::Lerp(CosHalfAngle, 1.0, double(Stream.FRand()));
	const double SinAngle = FMath::Sqrt(FMath::Max(1.0 - CosAngle * CosAngle, 0.0));
	const double Turn = Stream.FRandRange(0.0, UE_TWO_PI);
	const FVector LocalDirection(SinAngle * FMath::Cos(Turn), SinAngle * FMath::Sin(Turn), CosAngle);
	return FQuat::FindBetweenNormals(FVector::UpVector, ConeAxis) * LocalDirection;
}

FVector UThrustCargoSource::GetJetAxis(const FCargoSourceContext& Context) const
{
	const APlanet* Planet = Cast<APlanet>(Context.CentreActor.Get());
	const AActor* SystemActor = Context.SystemActor.Get();
	const FVector FromSystemCentre = Context.GetCentreNow() - (SystemActor ? SystemActor->GetActorLocation() : FVector::ZeroVector);
	if (!Planet || !Planet->Orbit)
	{
		return GetJetAxis(0.0, FVector::UpVector, FVector::ZeroVector, FromSystemCentre);
	}
	return GetJetAxis(Planet->OrbitalSpeedDegS * Planet->TimeScale, Planet->Orbit->GetActorUpVector(),
		Planet->GetActorLocation() - Planet->Orbit->GetActorLocation(), FromSystemCentre);
}

FVector UThrustCargoSource::GetJetAxis(const double OrbitDegS, const FVector& OrbitUp, const FVector& FromOrbitCentre, const FVector& FromSystemCentre)
{
	if (OrbitDegS != 0.0)
	{
		// ponytail: the tangent of a circle; on an ellipse it is off by the orbit's flattening. Use the orbit's own tangent if that shows.
		FVector Travel = FVector::CrossProduct(OrbitUp, FromOrbitCentre) * FMath::Sign(OrbitDegS);
		if (Travel.Normalize())
		{
			return -Travel;
		}
	}
	return FromSystemCentre.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
}

double FCargoThrustEmitter::GetStepDistanceCm(const double BaseSpeedCmS, const double AgeS, const double LifetimeS, const double DeltaS) const
{
	const float LifeFraction = FMath::Clamp(static_cast<float>((AgeS + DeltaS * 0.5) / LifetimeS), 0.f, 1.f);
	const float Multiplier = FMath::Lerp(SpeedMultiplierStart, SpeedMultiplierEnd, UThrustCargoSource::EvaluateEase(SpeedEase, LifeFraction));
	return BaseSpeedCmS * Multiplier * DeltaS;
}

double FCargoThrustEmitter::GetReachCm() const
{
	constexpr int32 Steps = 40;
	const double SpeedCmS = (SpeedRangeCmS.Min + SpeedRangeCmS.Max) * 0.5;
	const double LifetimeS = FMath::Max((LifetimeSRange.Min + LifetimeSRange.Max) * 0.5, UE_KINDA_SMALL_NUMBER);
	const double StepS = LifetimeS / Steps;
	double ReachCm = 0.0;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		ReachCm += GetStepDistanceCm(SpeedCmS, Step * StepS, LifetimeS, StepS);
	}
	return ReachCm;
}

float FCargoThrustEmitter::GetScaleAlpha(const double AgeS, const double LifetimeS) const
{
	const float Growing = ScaleInS > 0.f ? FMath::SmoothStep(0.f, ScaleInS, static_cast<float>(AgeS)) : 1.f;
	const float Shrinking = ScaleOutS > 0.f ? FMath::SmoothStep(0.f, ScaleOutS, static_cast<float>(LifetimeS - AgeS)) : 1.f;
	return FMath::Min(Growing, Shrinking);
}

void UThrustCargoSource::DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const
{
	using namespace CargoSourcePrivate;

	constexpr int32 RimLines = 12;

	const FVector Centre = Context.GetCentreNow();
	const FVector ConeAxis = GetJetAxis(Context);
	const FVector AcrossAxis = GetAnyPerpendicular(ConeAxis);
	for (const FCargoThrustEmitter* Emitter : {&Jet, &Explosion})
	{
		const double ReachCm = Emitter->GetReachCm();
		if (Emitter->ConeHalfAngleDeg > 90.f)
		{
			Lines.DrawSphere(Centre, ReachCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
			continue;
		}
		const FVector RimDirection = FQuat(AcrossAxis, FMath::DegreesToRadians(double(Emitter->ConeHalfAngleDeg))).RotateVector(ConeAxis);
		for (int32 Line = 0; Line < RimLines; ++Line)
		{
			const FVector Direction = FQuat(ConeAxis, UE_TWO_PI * Line / RimLines).RotateVector(RimDirection);
			Lines.DrawLine(Centre, Centre + Direction * ReachCm, RangeColour, SDPG_World, 0.f);
		}
	}
}

#if WITH_EDITOR
void URingCargoSource::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	const FName Changed = PropertyChangedEvent.GetMemberPropertyName();
	if (Changed == GET_MEMBER_NAME_CHECKED(URingCargoSource, InnerRadiusCm))
	{
		InnerRadiusCm = FMath::Min(InnerRadiusCm, OuterRadiusCm);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(URingCargoSource, OuterRadiusCm))
	{
		OuterRadiusCm = FMath::Max(OuterRadiusCm, InnerRadiusCm);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(URingCargoSource, SpeedRangeCmS))
	{
		CargoSourcePrivate::KeepIntervalOrdered(SpeedRangeCmS, PropertyChangedEvent);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(URingCargoSource, HeightRangeCm))
	{
		CargoSourcePrivate::KeepIntervalOrdered(HeightRangeCm, PropertyChangedEvent);
	}
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

#if WITH_EDITOR
void UThrustCargoSource::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	for (FCargoThrustEmitter* Emitter : {&Jet, &Explosion})
	{
		CargoSourcePrivate::KeepIntervalOrdered(Emitter->SpeedRangeCmS, PropertyChangedEvent);
		CargoSourcePrivate::KeepIntervalOrdered(Emitter->LifetimeSRange, PropertyChangedEvent);
	}
	Super::PostEditChangeProperty(PropertyChangedEvent);
}
#endif

#if WITH_EDITOR
void UScatterCargoSource::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	const FName Changed = PropertyChangedEvent.GetMemberPropertyName();
	if (Changed == GET_MEMBER_NAME_CHECKED(UScatterCargoSource, MinRadiusCm))
	{
		MinRadiusCm = FMath::Min(MinRadiusCm, MaxRadiusCm);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(UScatterCargoSource, MaxRadiusCm))
	{
		MaxRadiusCm = FMath::Max(MaxRadiusCm, MinRadiusCm);
	}
	else if (Changed == GET_MEMBER_NAME_CHECKED(UScatterCargoSource, SpeedRangeCmS))
	{
		CargoSourcePrivate::KeepIntervalOrdered(SpeedRangeCmS, PropertyChangedEvent);
	}
	Super::PostEditChangeProperty(PropertyChangedEvent);
}

EDataValidationResult UCargoSourceList::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	for (int32 Index = 0; Index < Sources.Num(); ++Index)
	{
		if (!Sources[Index])
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Sources[%d] is empty."), Index)));
			Result = EDataValidationResult::Invalid;
		}
		else if (!Sources[Index]->System)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Sources[%d] has no System."), Index)));
			Result = EDataValidationResult::Invalid;
		}
		else if (const UBodyCargoSource* BodySource = Cast<UBodyCargoSource>(Sources[Index]);
			BodySource && !BodySource->GetBodyIdOptions().Contains(BodySource->BodyId))
		{
			Context.AddError(FText::FromString(
				FString::Printf(TEXT("Sources[%d] has BodyId '%s', which is not a star or planet of its System."), Index, *BodySource->BodyId.ToString())));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif
