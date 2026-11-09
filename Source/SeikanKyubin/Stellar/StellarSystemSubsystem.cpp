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
	return WorldType == EWorldType::Editor || WorldType == EWorldType::PIE || WorldType == EWorldType::Game;
}

void UStellarSystemSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if WITH_EDITOR
	if (GetWorld()->WorldType == EWorldType::Editor)
	{
		PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(
			this, &UStellarSystemSubsystem::HandleObjectPropertyChanged);
	}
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

void UStellarSystemSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsGameWorld())
	{
		for (TActorIterator<AStellarSystemActor> It(&InWorld); It; ++It)
		{
			It->RebuildBodies();
		}
	}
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
