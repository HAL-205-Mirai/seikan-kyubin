#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/UObjectGlobals.h"
#include "StellarSystemSubsystem.generated.h"

struct FAssetData;

/** Rebuilds the editor world's systems that read an object when it is edited. */
UCLASS()
class SEIKANKYUBIN_API UStellarSystemSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	/** A read asset was removed or replaced: rebuild the systems that read it so none keeps a stale value. */
	void HandleAssetRemoved(const FAssetData& RemovedAsset);
	void HandleObjectsReplaced(const FCoreUObjectDelegates::FReplacementObjectMap& Replaced);
#endif

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
#if WITH_EDITOR
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	void RebuildSystemsDependingOn(const UObject* Object);
	FDelegateHandle PropertyChangedHandle;
	FDelegateHandle AssetRemovedHandle;
	FDelegateHandle ObjectsReplacedHandle;
#endif
};
