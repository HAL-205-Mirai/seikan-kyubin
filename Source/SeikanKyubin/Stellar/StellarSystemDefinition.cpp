#include "Stellar/StellarSystemDefinition.h"

#include "Stellar/StellarIds.h"
#include "UObject/UnrealType.h"

namespace StellarSystemDefinitionPrivate
{
	template <typename DefinitionType>
	void AssignIds(TArray<DefinitionType>& Definitions, FName DefinitionType::* IdMember, const TCHAR* Prefix)
	{
		TSet<FName> ReservedIds;
		for (const DefinitionType& Definition : Definitions)
		{
			ReservedIds.Add(Definition.*IdMember);
		}

		// Reserve later entries too, so filling a gap never renames an existing identity.
		TSet<FName> SeenIds;
		for (DefinitionType& Definition : Definitions)
		{
			FName& Id = Definition.*IdMember;
			if (Id.IsNone() || SeenIds.Contains(Id))
			{
				Id = StellarIds::NextFreeId(Prefix, ReservedIds);
				ReservedIds.Add(Id);
			}
			SeenIds.Add(Id);
		}
	}
}

void UStellarSystemDefinition::AssignMissingIds()
{
	StellarSystemDefinitionPrivate::AssignIds(Stars, &FStarDefinition::StarId, TEXT("star"));
	StellarSystemDefinitionPrivate::AssignIds(Orbits, &FOrbitDefinition::OrbitId, TEXT("orbit"));
	StellarSystemDefinitionPrivate::AssignIds(Planets, &FPlanetDefinition::PlanetId, TEXT("planet"));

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
