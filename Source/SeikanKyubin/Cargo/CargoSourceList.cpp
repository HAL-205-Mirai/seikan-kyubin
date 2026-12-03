#include "Cargo/CargoSourceList.h"

#include "Components/LineBatchComponent.h"
#include "Math/RandomStream.h"
#include "Misc/DataValidation.h"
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
}

FVector UCargoSource::GetAnyPerpendicular(const FVector& Axis)
{
	const FVector Helper = FMath::Abs(Axis.Z) < 0.99 ? FVector::UpVector : FVector::ForwardVector;
	return FVector::CrossProduct(Axis, Helper).GetSafeNormal();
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
	// An orbit keeps its radius, so one whose radius is outside every swept interval never meets that planet.
	const auto IsFree = [&](const FVector& Offset)
	{
		const FVector Point = Context.CentreCm + Offset;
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

		FRandomStream LookStream(static_cast<int32>(HashCombine(CargoHash, GetTypeHash(1))));
		FFieldCargo& One = Generated.AddDefaulted_GetRef();
		One.Orbit = Orbit;
		One.Scale = FMath::Lerp(ScaleRange.Min, ScaleRange.Max, LookStream.FRand());
		One.Spin = RollSpin(LookStream);
	}
	return Generated;
}

void UScatterCargoSource::DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const
{
	using namespace CargoSourcePrivate;

	Lines.DrawSphere(Context.CentreCm, MinRadiusCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
	Lines.DrawSphere(Context.CentreCm, MaxRadiusCm, RangeSegments, RangeColour, 0.f, SDPG_World, 0.f);
}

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
		if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(FFloatInterval, Min))
		{
			SpeedRangeCmS.Min = FMath::Min(SpeedRangeCmS.Min, SpeedRangeCmS.Max);
		}
		else
		{
			SpeedRangeCmS.Max = FMath::Max(SpeedRangeCmS.Max, SpeedRangeCmS.Min);
		}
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
	}
	return Result;
}
#endif
