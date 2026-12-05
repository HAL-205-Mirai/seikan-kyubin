#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"
#include "CargoMap/CargoMapModel.h"
#include "CargoMap/SCargoMapCanvas.h"
#include "EditorUndoClient.h"
#include "Stellar/StellarReadSet.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"

class SHorizontalBox;
class SVerticalBox;
class UPlanetAttributeDefinition;
class UShipCargoTuning;
class UStellarSystemDefinition;
struct FPropertyChangedEvent;

/** The Cargo Map tab: a toolbar above the map canvas and, to its right, the Details of the selected planet or area. */
class SCargoMapEditor : public SCompoundWidget, public FEditorUndoClient
{
public:
	SLATE_BEGIN_ARGS(SCargoMapEditor) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SCargoMapEditor() override;

	// FEditorUndoClient
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override;

	/** Shows the stellar system asset of that name and clears the selection; false when there is none. */
	bool ShowSystem(FName AssetName);

	/** Highlights an item on the map and shows its Details. */
	void Select(const FCargoMapSelection& NewSelection);

	const FCargoMapModel& GetModel() const;

	/** Counts the model rebuilds. */
	int32 GetModelRevision() const { return ModelRevision; }

	void SetLayers(const FCargoMapLayers& Layers);

	/** The array rows the planet Details were built for: the attribute row and the system row; INDEX_NONE when absent. */
	int32 GetBoundAttributeRow() const { return BoundAttributeRow; }
	int32 GetBoundPlanetRow() const { return BoundPlanetRow; }

#if WITH_EDITOR
	/** The map rebuilds when an object it read is removed or replaced. */
	void HandleAssetRemoved(const FAssetData& RemovedAsset);
	void HandleObjectsReplaced(const FCoreUObjectDelegates::FReplacementObjectMap& Replaced);
#endif

private:
	int32 FindAttributeRow() const;
	int32 FindPlanetRow() const;
	void SelectSystem(TSharedPtr<FAssetData> NewSystem);
	void RebuildModel();
	void RebuildOutline();
	void AddOutlineHeader(const TCHAR* Title, int32 Count = INDEX_NONE);
	void AddOutlineItem(const FString& Text, const FCargoMapSelection& Item);
	void RebuildBalanceAndIssues();
	TSharedRef<SWidget> MakeLayerToggle(const FText& Label, bool FCargoMapLayers::* Flag);
	void RebuildDetails();
	void AddPlanetDetails();
	bool IsTrackedChange(const UObject* Object) const;
	void SaveTrackedPackages() const;
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);

	TArray<TSharedPtr<FAssetData>> SystemOptions;
	TSharedPtr<FAssetData> SelectedSystem;
	TSharedPtr<SCargoMapCanvas> Canvas;
	TSharedPtr<SVerticalBox> DetailsColumn;
	TSharedPtr<SVerticalBox> OutlineColumn;
	TSharedPtr<SHorizontalBox> BalanceRow;
	TSharedPtr<SVerticalBox> IssuesColumn;
	TArray<FString> Issues;
	FDelegateHandle PropertyChangedHandle;
#if WITH_EDITOR
	FDelegateHandle AssetRemovedHandle;
	FDelegateHandle ObjectsReplacedHandle;
#endif

	TWeakObjectPtr<UStellarSystemDefinition> System;
	TWeakObjectPtr<UPlanetAttributeDefinition> Attributes;
	TWeakObjectPtr<UShipCargoTuning> ShipCargo;
	/** Everything the model and the lists and the ship cargo lookup read: a change to one rebuilds the model. */
	StellarReadSet::FReadObjects TrackedObjects;
	FString SeedLabel;
	int32 ModelRevision = 0;
	FCargoMapSelection Selection;
	int32 BoundAttributeRow = INDEX_NONE;
	int32 BoundPlanetRow = INDEX_NONE;
};
