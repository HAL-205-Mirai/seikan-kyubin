#include "Stellar/StellarSystemSubsystem.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Stellar/StellarSystemActor.h"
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
	if (IAssetRegistry* Registry = IAssetRegistry::Get())
	{
		AssetRemovedHandle = Registry->OnAssetRemoved().AddUObject(this, &UStellarSystemSubsystem::HandleAssetRemoved);
	}
	ObjectsReplacedHandle = FCoreUObjectDelegates::OnObjectsReplaced.AddUObject(
		this, &UStellarSystemSubsystem::HandleObjectsReplaced);
#endif
}

void UStellarSystemSubsystem::Deinitialize()
{
#if WITH_EDITOR
	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
	PropertyChangedHandle.Reset();
	if (IAssetRegistry* Registry = IAssetRegistry::Get())
	{
		Registry->OnAssetRemoved().Remove(AssetRemovedHandle);
	}
	FCoreUObjectDelegates::OnObjectsReplaced.Remove(ObjectsReplacedHandle);
	AssetRemovedHandle.Reset();
	ObjectsReplacedHandle.Reset();
#endif
	Super::Deinitialize();
}

#if WITH_EDITOR
void UStellarSystemSubsystem::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	if (Event.ChangeType & EPropertyChangeType::Interactive) return;
	RebuildSystemsDependingOn(Object);
}

void UStellarSystemSubsystem::HandleAssetRemoved(const FAssetData& RemovedAsset)
{
	RebuildSystemsDependingOn(RemovedAsset.FastGetAsset(false));
}

void UStellarSystemSubsystem::HandleObjectsReplaced(const FCoreUObjectDelegates::FReplacementObjectMap& Replaced)
{
	for (const TPair<UObject*, UObject*>& Pair : Replaced)
	{
		RebuildSystemsDependingOn(Pair.Key);
	}
}

void UStellarSystemSubsystem::RebuildSystemsDependingOn(const UObject* Object)
{
	if (!Object || GetWorld()->bIsTearingDown) return;
	for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
	{
		if (It->DependsOn(Object))
		{
			It->RebuildBodies();
		}
	}
}
#endif
