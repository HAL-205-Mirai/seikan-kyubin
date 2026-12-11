#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cargo/CargoSourceList.h"
#include "Cargo/ShipCargoTuning.h"
#include "CargoMap/CargoMapModel.h"
#include "CargoMap/SCargoMapEditor.h"
#include "IDetailsView.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

BEGIN_DEFINE_SPEC(FCargoMapEditorSpec, "SKKB.Editor.CargoMap.Editor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static void FindDetailsViews(const TSharedRef<SWidget>& Widget, TArray<TSharedRef<IDetailsView>>& OutViews)
	{
		if (Widget->GetType() == TEXT("SDetailsView"))
		{
			OutViews.Add(StaticCastSharedRef<IDetailsView>(Widget));
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			FindDetailsViews(Children->GetChildAt(Index), OutViews);
		}
	}

END_DEFINE_SPEC(FCargoMapEditorSpec)

void FCargoMapEditorSpec::Define()
{
	It("saves only the packages its Details edited, not every package it read", [this]
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		UPlanetAttributeDefinition* Attributes = LoadObject<UPlanetAttributeDefinition>(nullptr,
			TEXT("/Game/Stellar/DA_PlanetAttributes_Home.DA_PlanetAttributes_Home"));
		if (!TestNotNull(TEXT("home attributes"), Attributes) || !TestTrue(TEXT("has a row"), Attributes->Planets.Num() > 0))
		{
			return;
		}
		TestEqual(TEXT("nothing edited yet"), Editor->GetEditedPackagesForTest().Num(), 0);

		Editor->Select(FCargoMapSelection::OfPlanet(Attributes->Planets[0].PlanetId));
		TArray<TSharedRef<IDetailsView>> Views;
		FindDetailsViews(Editor, Views);
		const TSharedRef<IDetailsView>* AttributeView = Views.FindByPredicate([Attributes](const TSharedRef<IDetailsView>& View)
		{
			return View->GetSelectedObjects().Contains(Attributes);
		});
		if (!TestNotNull(TEXT("a Details view shows the attributes"), AttributeView))
		{
			return;
		}
		const UObject* Edited[] = { Attributes };
		const FPropertyChangedEvent Event(nullptr, EPropertyChangeType::ValueSet, Edited);
		(*AttributeView)->OnFinishedChangingProperties().Broadcast(Event);

		const TSet<TWeakObjectPtr<UPackage>>& Packages = Editor->GetEditedPackagesForTest();
		TestEqual(TEXT("one package to save"), Packages.Num(), 1);
		TestTrue(TEXT("the attributes' package"), Packages.Contains(Attributes->GetPackage()));
	});

	It("rebuilds the map when the shown system's planet attributes change", [this]
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		UPlanetAttributeDefinition* Attributes = LoadObject<UPlanetAttributeDefinition>(nullptr,
			TEXT("/Game/Stellar/DA_PlanetAttributes_Home.DA_PlanetAttributes_Home"));
		if (!TestNotNull(TEXT("home attributes"), Attributes) || !TestTrue(TEXT("has a row"), Attributes->Planets.Num() > 0))
		{
			return;
		}
		FPlanetAttributes& Row = Attributes->Planets[0];
		const auto HasLabelEnding = [&Editor, &Row](const TCHAR* Ending)
		{
			const FCargoMapPlanet* Planet = Editor->GetModel().Planets.FindByPredicate(
				[&Row](const FCargoMapPlanet& One) { return One.PlanetId == Row.PlanetId; });
			return Planet && Planet->Label.EndsWith(Ending);
		};

		const int32 SavedTarget = Row.SatisfactionTarget;
		Row.SatisfactionTarget = 77;
		Attributes->PostEditChange();
		TestTrue(TEXT("the label shows the new target"), HasLabelEnding(TEXT(" 77")));

		Row.SatisfactionTarget = SavedTarget;
		Attributes->PostEditChange();
	});

	It("rebinds the planet Details when an earlier attribute row is inserted", [this]
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		UPlanetAttributeDefinition* Attributes = LoadObject<UPlanetAttributeDefinition>(nullptr,
			TEXT("/Game/Stellar/DA_PlanetAttributes_Home.DA_PlanetAttributes_Home"));
		if (!TestNotNull(TEXT("home attributes"), Attributes) || !TestTrue(TEXT("has a row"), Attributes->Planets.Num() > 0))
		{
			return;
		}
		Editor->Select(FCargoMapSelection::OfPlanet(Attributes->Planets[0].PlanetId));
		TestEqual(TEXT("the Details are bound to the first attribute row"), Editor->GetBoundAttributeRow(), 0);

		Attributes->Planets.Insert(FPlanetAttributes(), 0);
		Attributes->PostEditChange();
		TestEqual(TEXT("the Details follow the planet to its new attribute row"), Editor->GetBoundAttributeRow(), 1);

		Attributes->Planets.RemoveAt(0);
		Attributes->PostEditChange();
		TestEqual(TEXT("the Details are back on the first attribute row"), Editor->GetBoundAttributeRow(), 0);
	});

	It("rebuilds the map when a cargo source item of the shown system changes", [this]
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the sparse system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Sparse"))))
		{
			return;
		}
		const FCargoMapArea* RingArea = Editor->GetModel().Areas.FindByPredicate(
			[](const FCargoMapArea& Area) { return Area.Source.IsValid() && Area.Source->IsA<URingCargoSource>(); });
		URingCargoSource* Ring = RingArea ? Cast<URingCargoSource>(RingArea->Source.Get()) : nullptr;
		if (!TestNotNull(TEXT("the sparse system has a ring source"), Ring))
		{
			return;
		}
		const auto GetReachCm = [&Editor, Ring]
		{
			const FCargoMapArea* Area = Editor->GetModel().Areas.FindByPredicate(
				[Ring](const FCargoMapArea& One) { return One.Source.Get() == Ring; });
			double ReachCm = 0.0;
			if (Area && Area->Bands.Num() > 0 && Area->Bands[0].InnerCm.Num() > 0)
			{
				const FVector2D CentreCm = 0.5 * (Area->Bands[0].InnerCm[0] + Area->Bands[0].InnerCm[Area->Bands[0].InnerCm.Num() / 2]);
				for (const FVector2D& Point : Area->Bands[0].OuterCm)
				{
					ReachCm = FMath::Max(ReachCm, FVector2D::Distance(CentreCm, Point));
				}
			}
			return ReachCm;
		};

		const float SavedOuterRadiusCm = Ring->OuterRadiusCm;
		Ring->OuterRadiusCm = 54321.f;
		Ring->PostEditChange();
		TestTrue(TEXT("the area reaches the new outer radius"), FMath::IsNearlyEqual(GetReachCm(), 54321.0, 600.0));

		Ring->OuterRadiusCm = SavedOuterRadiusCm;
		Ring->PostEditChange();
		TestTrue(TEXT("the area is back at the saved radius"), FMath::IsNearlyEqual(GetReachCm(), double(SavedOuterRadiusCm), 600.0));
	});

	It("rebuilds the map only for an object it read", [this]
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		const TWeakObjectPtr<const UObject>* ReadVisual = Editor->GetModel().ReadObjects.FindByPredicate(
			[](const TWeakObjectPtr<const UObject>& Read) { return Read.IsValid() && Read->IsA<UPlanetVisualDefinition>(); });
		if (!TestNotNull(TEXT("the model read a planet visual definition"), ReadVisual))
		{
			return;
		}

		const int32 Revision = Editor->GetModelRevision();
		UPlanetVisualDefinition* Unrelated = NewObject<UPlanetVisualDefinition>();
		Unrelated->PostEditChange();
		TestEqual(TEXT("an unrelated visual definition does not rebuild"), Editor->GetModelRevision(), Revision);

		const_cast<UPlanetVisualDefinition*>(Cast<UPlanetVisualDefinition>(ReadVisual->Get()))->PostEditChange();
		TestEqual(TEXT("the visual definition the system uses rebuilds"), Editor->GetModelRevision(), Revision + 1);
	});

	It("rebuilds the map when an object it read is removed", [this]()
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		const TWeakObjectPtr<const UObject>* ReadVisual = Editor->GetModel().ReadObjects.FindByPredicate(
			[](const TWeakObjectPtr<const UObject>& Read) { return Read.IsValid() && Read->IsA<UPlanetVisualDefinition>(); });
		if (!TestNotNull(TEXT("the model read a planet visual definition"), ReadVisual))
		{
			return;
		}

		const int32 Revision = Editor->GetModelRevision();
		UPlanetVisualDefinition* Unrelated = NewObject<UPlanetVisualDefinition>();
		Editor->HandleAssetRemoved(FAssetData(Unrelated));
		Editor->HandleAssetRemoved(FAssetData());
		TestEqual(TEXT("an unrelated or empty asset does not rebuild"), Editor->GetModelRevision(), Revision);

		Editor->HandleAssetRemoved(FAssetData(ReadVisual->Get()));
		TestEqual(TEXT("a removed read object rebuilds"), Editor->GetModelRevision(), Revision + 1);
	});

	It("rebuilds the map once when objects it read are replaced", [this]()
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		const TWeakObjectPtr<const UObject>* ReadVisual = Editor->GetModel().ReadObjects.FindByPredicate(
			[](const TWeakObjectPtr<const UObject>& Read) { return Read.IsValid() && Read->IsA<UPlanetVisualDefinition>(); });
		if (!TestNotNull(TEXT("the model read a planet visual definition"), ReadVisual))
		{
			return;
		}

		const int32 Revision = Editor->GetModelRevision();
		UPlanetVisualDefinition* Unrelated = NewObject<UPlanetVisualDefinition>();
		FCoreUObjectDelegates::FReplacementObjectMap Replaced;
		Replaced.Add(Unrelated, Unrelated);
		Editor->HandleObjectsReplaced(Replaced);
		TestEqual(TEXT("an unrelated replacement does not rebuild"), Editor->GetModelRevision(), Revision);

		UObject* Read = const_cast<UObject*>(ReadVisual->Get());
		Replaced.Add(Read, Read);
		Editor->HandleObjectsReplaced(Replaced);
		TestEqual(TEXT("a replaced read object rebuilds once"), Editor->GetModelRevision(), Revision + 1);
	});

	It("shows the ship cargo tuning and rebuilds the ranges when it changes", [this]()
	{
		const TSharedRef<SCargoMapEditor> Editor = SNew(SCargoMapEditor);
		if (!TestTrue(TEXT("shows the home system"), Editor->ShowSystem(TEXT("DA_StellarSystem_Home"))))
		{
			return;
		}
		UShipCargoTuning* Asset = LoadObject<UShipCargoTuning>(nullptr, TEXT("/Game/Cargo/DA_ShipCargoTuning.DA_ShipCargoTuning"));
		if (!TestNotNull(TEXT("the ship cargo tuning"), Asset))
		{
			return;
		}
		TestNearlyEqual(TEXT("the model shows the saved shoot range"), Editor->GetModel().ShootRangeCm, double(Asset->ShootRangeM) * 100.0, 0.01);

		const float SavedShootRangeM = Asset->ShootRangeM;
		Asset->ShootRangeM = 123.f;
		Asset->PostEditChange();
		TestNearlyEqual(TEXT("the model shows the new shoot range"), Editor->GetModel().ShootRangeCm, 12300.0, 0.01);

		Asset->ShootRangeM = SavedShootRangeM;
		Asset->PostEditChange();
	});
}

#endif
