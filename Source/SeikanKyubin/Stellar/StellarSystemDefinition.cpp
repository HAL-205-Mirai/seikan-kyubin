#include "Stellar/StellarSystemDefinition.h"

#include "Stellar/StellarIds.h"
#include "UObject/UnrealType.h"

void UStellarSystemDefinition::AssignMissingIds()
{
	StellarIds::AssignMissing(Stars, &FStarDefinition::StarId, TEXT("star"));
	StellarIds::AssignMissing(Orbits, &FOrbitDefinition::OrbitId, TEXT("orbit"));
	StellarIds::AssignMissing(Planets, &FPlanetDefinition::PlanetId, TEXT("planet"));

	if (!Orbits.IsEmpty())
	{
		for (FPlanetDefinition& Planet : Planets)
		{
			if (Planet.OrbitId.IsNone())
			{
				Planet.OrbitId = Orbits[0].OrbitId;
			}
		}
	}
}

TArray<FPropertyTextFName> UStellarSystemDefinition::GetOrbitIdOptions() const
{
	TArray<FPropertyTextFName> Options;
	Options.Reserve(Orbits.Num());
	for (const FOrbitDefinition& Orbit : Orbits)
	{
		FPropertyTextFName& Option = Options.AddDefaulted_GetRef();
		Option.ValueString = Orbit.OrbitId;
		const FString Label = Orbit.Shape == EStellarOrbitShape::Ellipse
			? FString::Printf(TEXT("%s (Ellipse %g \u00d7 %g)"), *Orbit.OrbitId.ToString(), Orbit.SemiMajorAxis, Orbit.SemiMinorAxis)
			: FString::Printf(TEXT("%s (Circle %g)"), *Orbit.OrbitId.ToString(), Orbit.SemiMajorAxis);
		Option.DisplayName = FText::FromString(Label);
	}
	return Options;
}

#if WITH_EDITOR
void UStellarSystemDefinition::PostEditChangeChainProperty(FPropertyChangedChainEvent& Event)
{
	if (!(Event.ChangeType & EPropertyChangeType::Interactive))
	{
		AssignMissingIds();
	}
	Super::PostEditChangeChainProperty(Event);
}
#endif
