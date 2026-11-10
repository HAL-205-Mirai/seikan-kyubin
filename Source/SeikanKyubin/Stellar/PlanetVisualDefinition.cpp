#include "Stellar/PlanetVisualDefinition.h"

#include "Engine/StaticMesh.h"
#include "Stellar/StellarIds.h"

const FPlanetVisual* UPlanetVisualDefinition::FindVisual(FName VisualId) const
{
	return Visuals.FindByPredicate([VisualId](const FPlanetVisual& Visual) { return Visual.VisualId == VisualId; });
}

TOptional<float> UPlanetVisualDefinition::LoadBodyRadiusCm(FName VisualId) const
{
	const FPlanetVisual* Visual = FindVisual(VisualId);
	const UStaticMesh* Mesh = Visual ? Visual->Mesh.LoadSynchronous() : nullptr;
	return Mesh ? TOptional<float>(static_cast<float>(Mesh->GetBounds().SphereRadius)) : TOptional<float>();
}

TArray<FPropertyTextFName> UPlanetVisualDefinition::GetVisualIdOptions() const
{
	TArray<FPropertyTextFName> Options;
	Options.Reserve(Visuals.Num());
	for (const FPlanetVisual& Visual : Visuals)
	{
		FPropertyTextFName& Option = Options.AddDefaulted_GetRef();
		Option.ValueString = Visual.VisualId;
		Option.DisplayName = FText::FromString(Visual.DisplayName.IsEmpty()
			? Visual.VisualId.ToString()
			: FString::Printf(TEXT("%s (%s)"), *Visual.VisualId.ToString(), *Visual.DisplayName));
	}
	return Options;
}

void UPlanetVisualDefinition::AssignMissingIds()
{
	StellarIds::AssignMissing(Visuals, &FPlanetVisual::VisualId, TEXT("visual"));
}

#if WITH_EDITOR
void UPlanetVisualDefinition::PostEditChangeChainProperty(FPropertyChangedChainEvent& Event)
{
	if (!(Event.ChangeType & EPropertyChangeType::Interactive))
	{
		AssignMissingIds();
	}
	Super::PostEditChangeChainProperty(Event);
}
#endif
