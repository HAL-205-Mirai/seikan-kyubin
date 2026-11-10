#include "Stellar/StellarSystemSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

bool UStellarSystemSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Editor;
}

void UStellarSystemSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_EDITOR
	PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(
		this, &UStellarSystemSubsystem::HandleObjectPropertyChanged);
#endif
}

void UStellarSystemSubsystem::Deinitialize()
{
#if WITH_EDITOR
	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
	PropertyChangedHandle.Reset();
#endif
	Super::Deinitialize();
}

#if WITH_EDITOR
void UStellarSystemSubsystem::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	if (GetWorld()->bIsTearingDown || (Event.ChangeType & EPropertyChangeType::Interactive)) return;
	const UStellarSystemDefinition* Definition = Cast<UStellarSystemDefinition>(Object);
	const bool bVisualChanged = Object && Object->IsA<UPlanetVisualDefinition>();
	if (!Definition && !bVisualChanged) return;
	for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
	{
		if (bVisualChanged || It->Definition == Definition)
		{
			It->RebuildBodies();
		}
	}
}
#endif
