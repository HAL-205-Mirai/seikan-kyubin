#include "Stellar/PlanetAttributeDefinition.h"

#include "Misc/DataValidation.h"
#include "Stellar/StellarSystemDefinition.h"

FString PlanetAttributeDebug::Label(EPlanetColour Colour, int32 Satisfaction, int32 Target)
{
	const TCHAR* Letter = TEXT("?");
	switch (Colour)
	{
	case EPlanetColour::Red: Letter = TEXT("R"); break;
	case EPlanetColour::Green: Letter = TEXT("G"); break;
	case EPlanetColour::Blue: Letter = TEXT("B"); break;
	default: break;
	}
	return FString::Printf(TEXT("%s %d/%d"), Letter, Satisfaction, Target);
}

bool PlanetAttributeDebug::IsWithinTextRange(const FVector& ViewerLocation, const FVector& PlanetCentre, double BodyRadiusCm, double RangeM)
{
	return FVector::Dist(ViewerLocation, PlanetCentre) - BodyRadiusCm <= RangeM * 100.0;
}

const FPlanetAttributes* UPlanetAttributeDefinition::FindAttributes(FName PlanetId) const
{
	return Planets.FindByPredicate([PlanetId](const FPlanetAttributes& Row) { return Row.PlanetId == PlanetId; });
}

TArray<FName> UPlanetAttributeDefinition::GetPlanetIdOptions() const
{
	TArray<FName> Options;
	if (System)
	{
		for (const FPlanetDefinition& Planet : System->Planets)
		{
			Options.Add(Planet.PlanetId);
		}
	}
	return Options;
}

#if WITH_EDITOR
EDataValidationResult UPlanetAttributeDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (!System)
	{
		Context.AddError(FText::FromString(TEXT("System is not set.")));
		return EDataValidationResult::Invalid;
	}
	const TArray<FName> KnownIds = GetPlanetIdOptions();
	TSet<FName> SeenIds;
	for (int32 Index = 0; Index < Planets.Num(); ++Index)
	{
		const FName PlanetId = Planets[Index].PlanetId;
		if (!KnownIds.Contains(PlanetId))
		{
			Context.AddError(FText::FromString(
				FString::Printf(TEXT("Planets[%d] has PlanetId '%s', which is not a planet of its System."), Index, *PlanetId.ToString())));
			Result = EDataValidationResult::Invalid;
		}
		else if (SeenIds.Contains(PlanetId))
		{
			Context.AddError(FText::FromString(
				FString::Printf(TEXT("Planets[%d] repeats PlanetId '%s'."), Index, *PlanetId.ToString())));
			Result = EDataValidationResult::Invalid;
		}
		SeenIds.Add(PlanetId);
		if (Planets[Index].Colour == EPlanetColour::None)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Planets[%d] has no colour."), Index)));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (const FName KnownId : KnownIds)
	{
		if (!SeenIds.Contains(KnownId))
		{
			Context.AddWarning(FText::FromString(FString::Printf(TEXT("Planet '%s' of the System has no row."), *KnownId.ToString())));
		}
	}
	return Result;
}
#endif
