#include "CargoMap/SCargoMapEditor.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoSourceList.h"
#include "Cargo/ShipCargoTuning.h"
#include "CargoMap/CargoMapRowCustomization.h"
#include "CargoMap/SCargoMapCanvas.h"
#include "DetailsViewArgs.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "IDetailsView.h"
#include "Internationalization/Text.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Styling/AppStyle.h"
#include "UObject/Package.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float OrbitAndBodyDetailsHeight = 400.f;
	constexpr float IssuesMaxHeight = 90.f;

	const FLinearColor SelectedTextColor(1.f, 0.95f, 0.4f);
	const FLinearColor ShortSupplyColor(1.f, 0.45f, 0.2f);
	const FLinearColor IssueColor(1.f, 0.8f, 0.3f);
	const FLinearColor HeaderColor(0.6f, 0.6f, 0.6f);

	TSharedRef<IDetailsView> CreateDetailsView()
	{
		FDetailsViewArgs Args;
		Args.bAllowSearch = false;
		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		return FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor")).CreateDetailView(Args);
	}

	/** A details view of the asset that shows only the element of its array property. */
	TSharedRef<IDetailsView> CreateRowDetailsView(UObject& Asset, FName ArrayPropertyName, int32 ElementIndex)
	{
		const TSharedRef<IDetailsView> View = CreateDetailsView();
		View->RegisterInstancedCustomPropertyLayout(Asset.GetClass(), FOnGetDetailCustomizationInstance::CreateLambda(
			[ArrayPropertyName, ElementIndex]() -> TSharedRef<IDetailCustomization>
			{
				return MakeShared<FCargoMapRowCustomization>(ArrayPropertyName, ElementIndex);
			}));
		View->SetObject(&Asset);
		return View;
	}

	bool IsStillShown(const FCargoMapModel& Model, const FCargoMapSelection& Selection, const UShipCargoTuning* ShipCargo)
	{
		if (!Selection.PlanetId.IsNone())
		{
			return Model.Planets.ContainsByPredicate([&Selection](const FCargoMapPlanet& Planet) { return Selection.Selects(Planet); });
		}
		const UObject* Asset = Selection.Asset.Get();
		return Asset && (Asset == ShipCargo || Model.Areas.ContainsByPredicate([&Selection](const FCargoMapArea& Area) { return Selection.Selects(Area); }));
	}
}

void SCargoMapEditor::Construct(const FArguments& InArgs)
{
	for (const FAssetData& Asset : ListStellarSystemAssets())
	{
		SystemOptions.Add(MakeShared<FAssetData>(Asset));
	}
	if (!SystemOptions.IsEmpty())
	{
		SelectedSystem = SystemOptions[0];
	}

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(STextBlock).Text(INVTEXT("System"))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SComboBox<TSharedPtr<FAssetData>>)
				.OptionsSource(&SystemOptions)
				.InitiallySelectedItem(SelectedSystem)
				.OnGenerateWidget_Lambda([](TSharedPtr<FAssetData> Option) -> TSharedRef<SWidget>
				{
					return SNew(STextBlock).Text(FText::FromName(Option->AssetName));
				})
				.OnSelectionChanged_Lambda([this](TSharedPtr<FAssetData> Option, ESelectInfo::Type)
				{
					SelectSystem(Option);
				})
				[
					SNew(STextBlock).Text_Lambda([this]()
					{
						return SelectedSystem ? FText::FromName(SelectedSystem->AssetName) : INVTEXT("No system");
					})
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(SeedLabel); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				MakeLayerToggle(INVTEXT("Orbits"), &FCargoMapLayers::bOrbits)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				MakeLayerToggle(INVTEXT("Areas"), &FCargoMapLayers::bAreas)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
			[
				MakeLayerToggle(INVTEXT("Labels"), &FCargoMapLayers::bLabels)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.Text(INVTEXT("Fit"))
				.OnClicked_Lambda([this]()
				{
					Canvas->FitToModel();
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(INVTEXT("Save"))
				.OnClicked_Lambda([this]()
				{
					SaveEditedPackages();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SSplitter)
			+ SSplitter::Slot().Value(0.16f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SAssignNew(OutlineColumn, SVerticalBox)
				]
			]
			+ SSplitter::Slot().Value(0.54f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SAssignNew(Canvas, SCargoMapCanvas)
					.Selection_Lambda([this]() { return Selection; })
					.OnSelectionPicked(FOnCargoMapSelectionPicked::CreateSP(this, &SCargoMapEditor::Select))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 2.f)
				[
					SAssignNew(BalanceRow, SHorizontalBox)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f)
				[
					SNew(SBox).MaxDesiredHeight(IssuesMaxHeight)
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
							SAssignNew(IssuesColumn, SVerticalBox)
						]
					]
				]
			]
			+ SSplitter::Slot().Value(0.3f)
			[
				SAssignNew(DetailsColumn, SVerticalBox)
			]
		]
	];

	RebuildModel();
	RebuildDetails();
	PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SCargoMapEditor::HandleObjectPropertyChanged);
	if (IAssetRegistry* Registry = IAssetRegistry::Get())
	{
		AssetRemovedHandle = Registry->OnAssetRemoved().AddSP(this, &SCargoMapEditor::HandleAssetRemoved);
	}
	ObjectsReplacedHandle = FCoreUObjectDelegates::OnObjectsReplaced.AddSP(this, &SCargoMapEditor::HandleObjectsReplaced);
	if (GEditor)
	{
		GEditor->RegisterForUndo(this);
	}
}

SCargoMapEditor::~SCargoMapEditor()
{
	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
	if (IAssetRegistry* Registry = IAssetRegistry::Get())
	{
		Registry->OnAssetRemoved().Remove(AssetRemovedHandle);
	}
	FCoreUObjectDelegates::OnObjectsReplaced.Remove(ObjectsReplacedHandle);
	if (GEditor)
	{
		GEditor->UnregisterForUndo(this);
	}
}

void SCargoMapEditor::PostUndo(bool bSuccess)
{
	RebuildModel();
}

void SCargoMapEditor::PostRedo(bool bSuccess)
{
	RebuildModel();
}

bool SCargoMapEditor::ShowSystem(FName AssetName)
{
	const TSharedPtr<FAssetData>* Option = SystemOptions.FindByPredicate([AssetName](const TSharedPtr<FAssetData>& Entry) { return Entry->AssetName == AssetName; });
	if (!Option)
	{
		return false;
	}
	SelectSystem(*Option);
	return true;
}

void SCargoMapEditor::Select(const FCargoMapSelection& NewSelection)
{
	Selection = NewSelection;
	RebuildDetails();
}

const FCargoMapModel& SCargoMapEditor::GetModel() const
{
	return Canvas->GetModel();
}

void SCargoMapEditor::SetLayers(const FCargoMapLayers& Layers)
{
	Canvas->Layers = Layers;
}

TSharedRef<SWidget> SCargoMapEditor::MakeLayerToggle(const FText& Label, bool FCargoMapLayers::* Flag)
{
	return SNew(SCheckBox)
		.IsChecked_Lambda([this, Flag]() { return Canvas->Layers.*Flag ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Flag](ECheckBoxState State) { Canvas->Layers.*Flag = State == ECheckBoxState::Checked; })
		[
			SNew(STextBlock).Text(Label)
		];
}

void SCargoMapEditor::AddOutlineHeader(const TCHAR* Title, int32 Count)
{
	const FString Text = Count == INDEX_NONE ? FString(Title) : FString::Printf(TEXT("%s (%d)"), Title, Count);
	OutlineColumn->AddSlot().AutoHeight().Padding(4.f, 6.f, 4.f, 2.f)
	[
		SNew(STextBlock).Text(FText::FromString(Text)).ColorAndOpacity(HeaderColor)
	];
}

void SCargoMapEditor::AddOutlineItem(const FString& Text, const FCargoMapSelection& Item)
{
	OutlineColumn->AddSlot().AutoHeight()
	[
		SNew(SButton)
		.ButtonStyle(FAppStyle::Get(), "SimpleButton")
		.ContentPadding(FMargin(12.f, 2.f, 4.f, 2.f))
		.OnClicked_Lambda([this, Item]()
		{
			Select(Item);
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text(FText::FromString(Text))
			.ColorAndOpacity_Lambda([this, Item]() { return FSlateColor(Selection == Item ? SelectedTextColor : FLinearColor::White); })
		]
	];
}

void SCargoMapEditor::RebuildOutline()
{
	const FCargoMapModel& Model = Canvas->GetModel();
	OutlineColumn->ClearChildren();

	AddOutlineHeader(TEXT("Planets"), Model.Planets.Num());
	for (const FCargoMapPlanet& Planet : Model.Planets)
	{
		const FString Id = Planet.PlanetId.ToString();
		AddOutlineItem(Planet.Label == Id ? Id : FString::Printf(TEXT("%s  %s"), *Id, *Planet.Label), FCargoMapSelection::OfPlanet(Planet.PlanetId));
	}

	AddOutlineHeader(TEXT("Cargo areas"), Model.Areas.Num());
	TArray<UCargoDefinition*> CargoKinds;
	for (const FCargoMapArea& Area : Model.Areas)
	{
		AddOutlineItem(FString::Printf(TEXT("%s  x%d"), *Area.Name, Area.SupplyCount), FCargoMapSelection::OfAsset(Area.Source.Get()));
		if (UCargoDefinition* Cargo = Area.Cargo.Get())
		{
			CargoKinds.AddUnique(Cargo);
		}
	}

	AddOutlineHeader(TEXT("Cargo kinds"), CargoKinds.Num());
	for (UCargoDefinition* Cargo : CargoKinds)
	{
		AddOutlineItem(Cargo->GetName(), FCargoMapSelection::OfAsset(Cargo));
	}

	AddOutlineHeader(TEXT("Ship cargo"));
	if (UShipCargoTuning* Tuning = ShipCargo.Get())
	{
		if (Tuning->HasAnyFlags(RF_ClassDefaultObject))
		{
			AddOutlineHeader(TEXT("Class defaults"));
		}
		else
		{
			AddOutlineItem(Tuning->GetName(), FCargoMapSelection::OfAsset(Tuning));
		}
	}
}

void SCargoMapEditor::RebuildBalanceAndIssues()
{
	BalanceRow->ClearChildren();
	BalanceRow->AddSlot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
	[
		SNew(STextBlock).Text(INVTEXT("Balance (demand / supply)")).ColorAndOpacity(HeaderColor)
	];
	for (const FCargoMapBalance& Balance : BuildCargoMapBalance(Canvas->GetModel()))
	{
		BalanceRow->AddSlot().AutoWidth().Padding(0.f, 0.f, 16.f, 0.f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Balance.ToText()))
			.ColorAndOpacity(Balance.IsShort() ? ShortSupplyColor : Balance.Demand == 0 ? IssueColor : FLinearColor::White)
		];
	}

	IssuesColumn->ClearChildren();
	for (const FString& Issue : Issues)
	{
		IssuesColumn->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(FText::FromString(Issue)).ColorAndOpacity(IssueColor).AutoWrapText(true)
		];
	}
}

void SCargoMapEditor::SelectSystem(TSharedPtr<FAssetData> NewSystem)
{
	if (!NewSystem)
	{
		return;
	}
	SelectedSystem = NewSystem;
	RebuildModel();
	Select(FCargoMapSelection());
	Canvas->FitToModel();
}

void SCargoMapEditor::RebuildModel()
{
	++ModelRevision;
	System = SelectedSystem ? Cast<UStellarSystemDefinition>(SelectedSystem->GetAsset()) : nullptr;
	const UStellarSystemDefinition* SystemAsset = System.Get();
	int32 AttributeAssetCount = 0;
	Attributes = SystemAsset ? FindPlanetAttributesOf(*SystemAsset, &AttributeAssetCount) : nullptr;
	const FCargoMapShipCargo ShipCargoLookup = FindShipCargo();
	ShipCargo = const_cast<UShipCargoTuning*>(ShipCargoLookup.Tuning);
	const FCargoMapSources Sources = SystemAsset ? CollectCargoMapSources(*SystemAsset) : FCargoMapSources();
	SeedLabel = Sources.SeedLabel;

	Canvas->SetModel(SystemAsset ? BuildCargoMapModel(*SystemAsset, Attributes.Get(), Sources.Items, ShipCargo.Get()) : FCargoMapModel());

	TrackedObjects = Canvas->GetModel().ReadObjects;
	for (const UCargoSourceList* List : Sources.Lists)
	{
		TrackedObjects.Add(List);
	}
	for (const UObject* Read : ShipCargoLookup.ReadObjects)
	{
		TrackedObjects.Add(Read);
	}
	for (const UObject* Read : Sources.ReadObjects)
	{
		StellarReadSet::AddIfValid(TrackedObjects, Read);
	}

	TArray<const UObject*> ValidatedAssets{System.Get(), Attributes.Get()};
	ValidatedAssets.Append(Sources.Lists);
	Issues = ListDataValidationIssues(ValidatedAssets);
	Issues.Append(ListCargoMapModelIssues(Canvas->GetModel()));
	if (AttributeAssetCount > 1)
	{
		Issues.Add(FString::Printf(TEXT("%d planet attribute assets point at this system; the map uses %s."), AttributeAssetCount, *Attributes->GetName()));
	}
	Issues.Append(ShipCargoLookup.Issues);
	RebuildOutline();
	RebuildBalanceAndIssues();

	if (!IsStillShown(Canvas->GetModel(), Selection, ShipCargo.Get()))
	{
		Select(FCargoMapSelection());
	}
	else if (!Selection.PlanetId.IsNone() && (FindAttributeRow() != BoundAttributeRow || FindPlanetRow() != BoundPlanetRow))
	{
		RebuildDetails();
	}
}

void SCargoMapEditor::RebuildDetails()
{
	DetailsColumn->ClearChildren();
	if (!Selection.PlanetId.IsNone())
	{
		AddPlanetDetails();
	}
	else if (UObject* Item = Selection.Asset.Get())
	{
		const TSharedRef<IDetailsView> View = RecordEditsOf(CreateDetailsView());
		View->SetObject(Item);
		DetailsColumn->AddSlot().FillHeight(1.f)[View];
	}
	else
	{
		DetailsColumn->AddSlot().AutoHeight().Padding(8.f)[SNew(STextBlock).Text(INVTEXT("Click a planet or a cargo area."))];
	}
}

void SCargoMapEditor::AddPlanetDetails()
{
	DetailsColumn->AddSlot().AutoHeight().Padding(4.f)[SNew(STextBlock).Text(FText::FromName(Selection.PlanetId))];

	BoundAttributeRow = FindAttributeRow();
	BoundPlanetRow = FindPlanetRow();

	if (BoundAttributeRow != INDEX_NONE)
	{
		DetailsColumn->AddSlot().FillHeight(1.f)
			[RecordEditsOf(CreateRowDetailsView(*Attributes.Get(), GET_MEMBER_NAME_CHECKED(UPlanetAttributeDefinition, Planets), BoundAttributeRow))];
	}
	else
	{
		DetailsColumn->AddSlot().AutoHeight().Padding(4.f)[SNew(STextBlock).Text(INVTEXT("This planet has no attribute row."))];
	}

	if (BoundPlanetRow != INDEX_NONE)
	{
		DetailsColumn->AddSlot().AutoHeight()
		[
			SNew(SExpandableArea)
			.AreaTitle(INVTEXT("Orbit and body"))
			.InitiallyCollapsed(true)
			.BodyContent()
			[
				SNew(SBox).HeightOverride(OrbitAndBodyDetailsHeight)
				[
					RecordEditsOf(CreateRowDetailsView(*System.Get(), GET_MEMBER_NAME_CHECKED(UStellarSystemDefinition, Planets), BoundPlanetRow))
				]
			]
		];
	}
}

int32 SCargoMapEditor::FindAttributeRow() const
{
	const UPlanetAttributeDefinition* AttributeAsset = Attributes.Get();
	const FName PlanetId = Selection.PlanetId;
	return AttributeAsset
		? AttributeAsset->Planets.IndexOfByPredicate([PlanetId](const FPlanetAttributes& Row) { return Row.PlanetId == PlanetId; })
		: INDEX_NONE;
}

int32 SCargoMapEditor::FindPlanetRow() const
{
	const UStellarSystemDefinition* SystemAsset = System.Get();
	const FName PlanetId = Selection.PlanetId;
	return SystemAsset
		? SystemAsset->Planets.IndexOfByPredicate([PlanetId](const FPlanetDefinition& Row) { return Row.PlanetId == PlanetId; })
		: INDEX_NONE;
}

bool SCargoMapEditor::IsTrackedChange(const UObject* Object) const
{
	return StellarReadSet::IsAffectedByAny(Object, TrackedObjects);
}

TSharedRef<IDetailsView> SCargoMapEditor::RecordEditsOf(const TSharedRef<IDetailsView> View)
{
	View->OnFinishedChangingProperties().AddSP(this, &SCargoMapEditor::HandleDetailsEdit);
	return View;
}

void SCargoMapEditor::HandleDetailsEdit(const FPropertyChangedEvent& Event)
{
	for (int32 Index = 0; Index < Event.GetNumObjectsBeingEdited(); ++Index)
	{
		if (const UObject* Object = Event.GetObjectBeingEdited(Index))
		{
			EditedPackages.Add(Object->GetPackage());
		}
	}
}

void SCargoMapEditor::SaveEditedPackages()
{
	TArray<UPackage*> Packages;
	for (const TWeakObjectPtr<UPackage>& Edited : EditedPackages)
	{
		if (UPackage* Package = Edited.Get())
		{
			Packages.Add(Package);
		}
	}
	UEditorLoadingAndSavingUtils::SavePackages(Packages, /*bOnlyDirty*/ true);
	EditedPackages.Reset();
}

void SCargoMapEditor::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	if (IsTrackedChange(Object))
	{
		RebuildModel();
	}
}

void SCargoMapEditor::HandleAssetRemoved(const FAssetData& RemovedAsset)
{
	if (IsTrackedChange(RemovedAsset.FastGetAsset(false)))
	{
		RebuildModel();
	}
}

void SCargoMapEditor::HandleObjectsReplaced(const FCoreUObjectDelegates::FReplacementObjectMap& Replaced)
{
	for (const TPair<UObject*, UObject*>& Pair : Replaced)
	{
		if (IsTrackedChange(Pair.Key))
		{
			RebuildModel();
			return;
		}
	}
}
