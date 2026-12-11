#include "CargoMap/CargoMapModel.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoSourceList.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoSourceSpawner.h"
#include "Cargo/ShipCargoTuning.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/DataValidation.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarReadSet.h"
#include "Stellar/StellarSystemDefinition.h"

namespace
{
	constexpr int32 OrbitSegmentCount = 72;
	constexpr double ArcStepDeg = 5.0;

	FVector2D DropZ(const FVector& Point)
	{
		return FVector2D(Point.X, Point.Y);
	}

	FVector OrbitPointAtPhase(const FOrbitDefinition& Orbit, double PhaseDeg)
	{
		const FVector Local = StellarOrbitMath::LocalPointAtPhase(Orbit.SemiMajorAxis, StellarOrbitMath::SemiMinorAxisOf(Orbit), PhaseDeg);
		return StellarOrbitMath::OrbitLocalTransform(Orbit).TransformPosition(Local);
	}

	const FOrbitDefinition* FindOrbitOf(const UStellarSystemDefinition& System, const FPlanetDefinition& Planet)
	{
		return System.Orbits.FindByPredicate([&Planet](const FOrbitDefinition& Entry) { return Entry.OrbitId == Planet.OrbitId; });
	}

	FCargoMapOrbit BuildOrbit(const FOrbitDefinition& Orbit)
	{
		FCargoMapOrbit Result;
		for (int32 Segment = 0; Segment <= OrbitSegmentCount; ++Segment)
		{
			Result.PointsCm.Add(DropZ(OrbitPointAtPhase(Orbit, 360.0 * (Segment % OrbitSegmentCount) / OrbitSegmentCount)));
		}
		return Result;
	}

	const TCHAR* ColourLetter(EPlanetColour Colour)
	{
		switch (Colour)
		{
		case EPlanetColour::Red: return TEXT("R");
		case EPlanetColour::Green: return TEXT("G");
		case EPlanetColour::Blue: return TEXT("B");
		default: return TEXT("?");
		}
	}

	FString PlanetLabel(const FPlanetDefinition& Planet, const FPlanetAttributes* Row)
	{
		if (!Row)
		{
			return Planet.PlanetId.ToString();
		}
		return FString::Printf(TEXT("%s %d"), ColourLetter(Row->Colour), Row->SatisfactionTarget);
	}

	/** A star or planet that a source sits on, in system space. Planet and Orbit are null for a star. */
	struct FBodyPlacement
	{
		FVector Centre = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
		const FPlanetDefinition* Planet = nullptr;
		const FOrbitDefinition* Orbit = nullptr;
	};

	TOptional<FBodyPlacement> FindBody(const UStellarSystemDefinition& System, FName BodyId)
	{
		if (const FStarDefinition* Star = System.Stars.FindByPredicate([BodyId](const FStarDefinition& Entry) { return Entry.StarId == BodyId; }))
		{
			return FBodyPlacement{Star->InitialTransform.GetLocation(), Star->InitialTransform.GetRotation()};
		}
		const FPlanetDefinition* Planet = System.Planets.FindByPredicate([BodyId](const FPlanetDefinition& Entry) { return Entry.PlanetId == BodyId; });
		const FOrbitDefinition* Orbit = Planet ? FindOrbitOf(System, *Planet) : nullptr;
		if (!Orbit)
		{
			return {};
		}
		return FBodyPlacement{OrbitPointAtPhase(*Orbit, Planet->InitialPhaseDeg), StellarOrbitMath::OrbitLocalTransform(*Orbit).GetRotation(), Planet, Orbit};
	}

	FVector2D RingPoint(const FVector2D& CentreCm, const FVector& Normal, double AngleDeg, double RadiusCm)
	{
		const FQuat Turn(Normal, FMath::DegreesToRadians(AngleDeg));
		return CentreCm + DropZ(Turn.RotateVector(UCargoSource::GetAnyPerpendicular(Normal)) * RadiusCm);
	}

	/** The part of the ring between InnerRadiusCm and OuterRadiusCm from StartDeg for ArcDeg; a closed band drops its repeated end point. */
	FCargoMapBand MakeArcBand(const FVector2D& CentreCm, const FVector& Normal, double StartDeg, double ArcDeg,
		double InnerRadiusCm, double OuterRadiusCm, bool bClosed)
	{
		FCargoMapBand Band;
		Band.bClosed = bClosed;
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(ArcDeg / ArcStepDeg));
		const int32 PointCount = bClosed ? Steps : Steps + 1;
		for (int32 Point = 0; Point < PointCount; ++Point)
		{
			const double AngleDeg = StartDeg + ArcDeg * Point / Steps;
			Band.InnerCm.Add(RingPoint(CentreCm, Normal, AngleDeg, InnerRadiusCm));
			Band.OuterCm.Add(RingPoint(CentreCm, Normal, AngleDeg, OuterRadiusCm));
		}
		return Band;
	}

	FVector2D JetDirectionOf(const UStellarSystemDefinition& System, const FBodyPlacement& Body)
	{
		const double OrbitDegS = Body.Planet ? Body.Planet->OrbitalSpeedDegS * FMath::Max(System.TimeScale, 0.f) : 0.0;
		const FTransform OrbitTransform = Body.Orbit ? StellarOrbitMath::OrbitLocalTransform(*Body.Orbit) : FTransform::Identity;
		return DropZ(UThrustCargoSource::GetJetAxis(OrbitDegS, OrbitTransform.GetRotation().GetUpVector(),
			Body.Centre - OrbitTransform.GetLocation(), Body.Centre)).GetSafeNormal();
	}

	void AddBeltBands(FCargoMapArea& Area, const UBeltCargoSource& Belt, const FBodyPlacement& Body, int32 Seed)
	{
		const FVector2D CentreCm = DropZ(Body.Centre);
		const FVector Normal = Belt.GetRingNormal(Body.Rotation);
		for (int32 SegmentIndex = 0; SegmentIndex < Belt.SegmentCount; ++SegmentIndex)
		{
			const FCargoBeltSegment Segment = Belt.GetSegment(Seed + Belt.SeedOffset, SegmentIndex);
			Area.Bands.Add(MakeArcBand(CentreCm, Normal, Segment.StartDeg, Segment.ArcDeg, Belt.InnerRadiusCm, Belt.OuterRadiusCm, false));
		}
		FCargoMapBand& Outline = Area.Bands.Add_GetRef(MakeArcBand(CentreCm, Normal, 0.0, 360.0, Belt.InnerRadiusCm, Belt.OuterRadiusCm, true));
		Outline.bOutlineOnly = true;
	}

	void AddThrustBands(FCargoMapArea& Area, const UThrustCargoSource& Thrust, const UStellarSystemDefinition& System, const FBodyPlacement& Body)
	{
		const FVector2D CentreCm = DropZ(Body.Centre);
		Area.Bands.Add(MakeArcBand(CentreCm, FVector::UpVector, 0.0, 360.0, 0.0, Thrust.Explosion.GetReachCm(), true));

		const FVector2D JetDirection = JetDirectionOf(System, Body);
		if (!JetDirection.IsNearlyZero())
		{
			// The ring of the up normal has angle 0 at +Y and turns towards -X.
			const double AxisDeg = FMath::RadiansToDegrees(FMath::Atan2(-JetDirection.X, JetDirection.Y));
			const double HalfAngleDeg = Thrust.Jet.ConeHalfAngleDeg;
			Area.Bands.Add(MakeArcBand(CentreCm, FVector::UpVector, AxisDeg - HalfAngleDeg, 2.0 * HalfAngleDeg, 0.0, Thrust.Jet.GetReachCm(), false));
		}
	}

	/** The area of one item; empty for a body the system does not have. */
	TOptional<FCargoMapArea> BuildArea(const UStellarSystemDefinition& System, const FCargoMapSourceItem& SourceItem)
	{
		UCargoSource* Item = SourceItem.Item;
		FCargoMapArea Area;
		Area.Source = Item;
		Area.Cargo = Item->Cargo;
		Area.Colour = Item->Cargo ? Item->Cargo->PlanetColour : EPlanetColour::None;
		Area.Name = FString::Printf(TEXT("%s %s"), *Item->GetClass()->GetDisplayNameText().ToString(), ColourLetter(Area.Colour));

		if (const UScatterCargoSource* Scatter = Cast<UScatterCargoSource>(Item))
		{
			Area.SupplyCount = Scatter->Count;
			Area.Bands.Add(MakeArcBand(FVector2D::ZeroVector, FVector::UpVector, 0.0, 360.0, Scatter->MinRadiusCm, Scatter->MaxRadiusCm, true));
			return Area;
		}
		const UBodyCargoSource* BodySource = Cast<UBodyCargoSource>(Item);
		const TOptional<FBodyPlacement> Body = BodySource ? FindBody(System, BodySource->BodyId) : TOptional<FBodyPlacement>();
		if (!Body)
		{
			return {};
		}
		if (const UBeltCargoSource* Belt = Cast<UBeltCargoSource>(Item))
		{
			Area.SupplyCount = Belt->Count;
			AddBeltBands(Area, *Belt, *Body, SourceItem.Seed);
		}
		else if (const URingCargoSource* Ring = Cast<URingCargoSource>(Item))
		{
			Area.SupplyCount = Ring->Count;
			Area.Bands.Add(MakeArcBand(DropZ(Body->Centre), Ring->GetRingNormal(Body->Rotation), 0.0, 360.0, Ring->InnerRadiusCm, Ring->OuterRadiusCm, true));
		}
		else if (const UThrustCargoSource* Thrust = Cast<UThrustCargoSource>(Item))
		{
			Area.SupplyCount = Thrust->Jet.MaxCount + Thrust->Explosion.MaxCount;
			AddThrustBands(Area, *Thrust, System, *Body);
		}
		else
		{
			return {};
		}
		return Area;
	}

	void FitBoundsCircle(FCargoMapModel& Model)
	{
		FBox2D Box(ForceInit);
		const auto AddDisc = [&Box](const FVector2D& Centre, double Radius)
		{
			Box += Centre - FVector2D(Radius, Radius);
			Box += Centre + FVector2D(Radius, Radius);
		};
		for (const FCargoMapStar& Star : Model.Stars) AddDisc(Star.CentreCm, Star.RadiusCm);
		for (const FCargoMapPlanet& Planet : Model.Planets) AddDisc(Planet.CentreCm, Planet.RadiusCm);
		for (const FCargoMapOrbit& Orbit : Model.Orbits)
		{
			for (const FVector2D& Point : Orbit.PointsCm) AddDisc(Point, 0.0);
		}
		for (const FCargoMapArea& Area : Model.Areas)
		{
			for (const FCargoMapBand& Band : Area.Bands)
			{
				for (const FVector2D& Point : Band.OuterCm) AddDisc(Point, 0.0);
			}
		}
		if (!Box.bIsValid)
		{
			return;
		}
		Model.BoundsCentreCm = Box.GetCenter();
		Model.BoundsRadiusCm = Box.GetExtent().Size();
	}

	void RecordBodyClassRead(FCargoMapModel& Model, const UClass* BodyClass)
	{
		if (!BodyClass)
		{
			return;
		}
		StellarReadSet::AddIfValid(Model.ReadObjects, BodyClass);
		if (const APlanet* Planet = Cast<APlanet>(BodyClass->GetDefaultObject()))
		{
			StellarReadSet::AddIfValid(Model.ReadObjects, Planet->VisualDefinition);
		}
	}

	TArray<FAssetData> ListAssetsSortedByName(const UClass* Class)
	{
		TArray<FAssetData> Assets;
		IAssetRegistry::Get()->GetAssetsByClass(Class->GetClassPathName(), Assets);
		Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
		return Assets;
	}
}

bool FCargoMapSelection::Selects(const FCargoMapArea& Area) const
{
	const UObject* Selected = Asset.Get();
	return Selected && (Selected == Area.Source.Get() || Selected == Area.Cargo.Get());
}

FCargoMapModel BuildCargoMapModel(const UStellarSystemDefinition& System, const UPlanetAttributeDefinition* Attributes,
	TConstArrayView<FCargoMapSourceItem> Sources, const UShipCargoTuning* ShipCargo)
{
	FCargoMapModel Model;
	StellarReadSet::AddIfValid(Model.ReadObjects, &System);
	StellarReadSet::AddIfValid(Model.ReadObjects, Attributes);
	StellarReadSet::AddIfValid(Model.ReadObjects, ShipCargo);
	if (ShipCargo)
	{
		Model.ShootRangeCm = ShipCargo->ShootRangeM * 100.0;
		Model.AutoSendRangeCm = ShipCargo->AutoSendRangeM * 100.0;
	}

	for (const FStarDefinition& Star : System.Stars)
	{
		RecordBodyClassRead(Model, Star.StarClass.LoadSynchronous());
		const float BaseRadiusCm = AStar::GetBaseRadiusCmFromClass(Star.StarClass.LoadSynchronous()).Get(0.f);
		Model.Stars.Add({Star.StarId, DropZ(Star.InitialTransform.GetLocation()), BaseRadiusCm * Star.Scale});
	}

	for (const FOrbitDefinition& Orbit : System.Orbits)
	{
		Model.Orbits.Add(BuildOrbit(Orbit));
	}

	for (const FPlanetDefinition& Planet : System.Planets)
	{
		const FOrbitDefinition* Orbit = FindOrbitOf(System, Planet);
		if (!Orbit)
		{
			continue;
		}
		const FPlanetAttributes* Row = Attributes ? Attributes->FindAttributes(Planet.PlanetId) : nullptr;
		RecordBodyClassRead(Model, Planet.PlanetClass.LoadSynchronous());
		const float BaseRadiusCm = APlanet::GetBaseRadiusCmFromClass(Planet.PlanetClass.LoadSynchronous(), Planet.VisualId).Get(0.f);
		Model.Planets.Add({Planet.PlanetId, DropZ(OrbitPointAtPhase(*Orbit, Planet.InitialPhaseDeg)), BaseRadiusCm * Planet.Scale,
			Row ? Row->Colour : EPlanetColour::None, PlanetLabel(Planet, Row), Row ? Row->SatisfactionTarget : 0});
	}

	for (const FCargoMapSourceItem& SourceItem : Sources)
	{
		if (SourceItem.Item)
		{
			StellarReadSet::AddIfValid(Model.ReadObjects, SourceItem.Item);
			StellarReadSet::AddIfValid(Model.ReadObjects, SourceItem.Item->Cargo);
			if (TOptional<FCargoMapArea> Area = BuildArea(System, SourceItem))
			{
				Model.Areas.Add(MoveTemp(*Area));
			}
		}
	}

	FitBoundsCircle(Model);
	return Model;
}

FString FCargoMapBalance::ToText() const
{
	const TCHAR* Note = Demand == 0 ? TEXT(" (no planet)") : Supply == 0 ? TEXT(" (no source)") : TEXT("");
	return FString::Printf(TEXT("%s %d / %d%s"), ColourLetter(Colour), Demand, Supply, Note);
}

TArray<FCargoMapBalance> BuildCargoMapBalance(const FCargoMapModel& Model)
{
	TArray<FCargoMapBalance> Result;
	for (const EPlanetColour Colour : {EPlanetColour::Red, EPlanetColour::Green, EPlanetColour::Blue})
	{
		FCargoMapBalance Balance{Colour};
		for (const FCargoMapPlanet& Planet : Model.Planets)
		{
			Balance.Demand += Planet.Colour == Colour ? Planet.SatisfactionTarget : 0;
		}
		for (const FCargoMapArea& Area : Model.Areas)
		{
			Balance.Supply += Area.Colour == Colour ? Area.SupplyCount : 0;
		}
		if (Balance.Demand > 0 || Balance.Supply > 0)
		{
			Result.Add(Balance);
		}
	}
	return Result;
}

TArray<FString> ListCargoMapModelIssues(const FCargoMapModel& Model)
{
	TArray<FString> Issues;
	for (const FCargoMapPlanet& Planet : Model.Planets)
	{
		if (Planet.Colour == EPlanetColour::None)
		{
			Issues.Add(FString::Printf(TEXT("Planet '%s' has no attribute row or its Colour is None."), *Planet.PlanetId.ToString()));
		}
	}
	for (const FCargoMapArea& Area : Model.Areas)
	{
		if (Area.Colour == EPlanetColour::None)
		{
			Issues.Add(FString::Printf(TEXT("Cargo area '%s' has no Cargo or its Cargo has no PlanetColour."), *Area.Name));
		}
	}
	return Issues;
}

TArray<FString> ListDataValidationIssues(TConstArrayView<const UObject*> Assets)
{
	TArray<FString> Issues;
	for (const UObject* Asset : Assets)
	{
		if (!Asset)
		{
			continue;
		}
		FDataValidationContext Context;
		Asset->IsDataValid(Context);
		for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
		{
			Issues.Add(FString::Printf(TEXT("%s: %s"), *Asset->GetName(), *Issue.Message.ToString()));
		}
	}
	return Issues;
}

FCargoMapSelection PickCargoMapItem(const FCargoMapModel& Model, const FVector2D& PointCm, double MinPlanetRadiusCm, bool bPickAreas)
{
	for (const FCargoMapPlanet& Planet : Model.Planets)
	{
		if (FVector2D::Distance(Planet.CentreCm, PointCm) <= FMath::Max(Planet.RadiusCm, MinPlanetRadiusCm))
		{
			return FCargoMapSelection::OfPlanet(Planet.PlanetId);
		}
	}

	FCargoMapSelection Selection;
	if (!bPickAreas)
	{
		return Selection;
	}
	double SmallestArea = TNumericLimits<double>::Max();
	for (const FCargoMapArea& Area : Model.Areas)
	{
		if (!Area.Bands.ContainsByPredicate([&PointCm](const FCargoMapBand& Band) { return CargoMapGeometry::IsPointInBand(Band, PointCm); }))
		{
			continue;
		}
		double TotalArea = 0.0;
		for (const FCargoMapBand& Band : Area.Bands)
		{
			TotalArea += CargoMapGeometry::GetBandArea(Band);
		}
		if (TotalArea < SmallestArea)
		{
			SmallestArea = TotalArea;
			Selection = FCargoMapSelection::OfAsset(Area.Source.Get());
		}
	}
	return Selection;
}

TArray<FCargoMapRangeRing> ListCargoMapRangeRings(const FCargoMapModel& Model, const FCargoMapSelection& Selection)
{
	TArray<FCargoMapRangeRing> Rings;
	const auto AddRingsOf = [&Model, &Rings](const FCargoMapPlanet& Planet)
	{
		if (Model.ShootRangeCm > 0.0)
		{
			Rings.Add({Planet.CentreCm, Planet.RadiusCm + Model.ShootRangeCm, true, FString::Printf(TEXT("Shoot %.0f m"), Model.ShootRangeCm / 100.0)});
		}
		if (Model.AutoSendRangeCm > 0.0)
		{
			Rings.Add({Planet.CentreCm, Planet.RadiusCm + Model.AutoSendRangeCm, false, FString::Printf(TEXT("Auto %.0f m"), Model.AutoSendRangeCm / 100.0)});
		}
	};

	const bool bEveryPlanet = Selection.Asset.IsValid() && Selection.Asset->IsA<UShipCargoTuning>();
	for (const FCargoMapPlanet& Planet : Model.Planets)
	{
		if (bEveryPlanet || Selection.Selects(Planet))
		{
			AddRingsOf(Planet);
		}
	}
	return Rings;
}

const ACargoSourceSpawner* FindSpawnerOf(const UCargoSourceList& List)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (const ACargoSourceSpawner* Spawner : TActorRange<ACargoSourceSpawner>(World))
	{
		if (Spawner->Sources.Get() == &List)
		{
			return Spawner;
		}
	}
	return nullptr;
}

FCargoMapSources CollectCargoMapSources(const UStellarSystemDefinition& System,
	TFunctionRef<const ACargoSourceSpawner*(const UCargoSourceList&)> LookupSpawner)
{
	FCargoMapSources Result;
	const int32 DefaultSeed = GetDefault<ACargoSourceSpawner>()->Seed;
	const auto IsOfSystem = [&System](const UCargoSource* Item) { return Item && Item->System == &System; };
	TArray<FString> SeedLabels;
	for (const FAssetData& ListAsset : ListAssetsSortedByName(UCargoSourceList::StaticClass()))
	{
		UCargoSourceList* List = Cast<UCargoSourceList>(ListAsset.GetAsset());
		if (!List || !List->Sources.ContainsByPredicate(IsOfSystem))
		{
			continue;
		}
		const ACargoSourceSpawner* Spawner = LookupSpawner(*List);
		const int32 ListSeed = Spawner ? Spawner->Seed : DefaultSeed;
		Result.Lists.Add(List);
		Result.ReadObjects.AddUnique(Spawner ? static_cast<const UObject*>(Spawner)
			: static_cast<const UObject*>(GetDefault<ACargoSourceSpawner>()));
		for (int32 Index = 0; Index < List->Sources.Num(); ++Index)
		{
			if (IsOfSystem(List->Sources[Index]))
			{
				Result.Items.Add({List->Sources[Index], ListSeed + Index});
			}
		}
		SeedLabels.AddUnique(FString::Printf(TEXT("Seed %d%s"), ListSeed, Spawner ? TEXT("") : TEXT(" (default)")));
	}
	if (SeedLabels.IsEmpty())
	{
		SeedLabels.Add(FString::Printf(TEXT("Seed %d (default)"), DefaultSeed));
	}
	Result.SeedLabel = FString::Join(SeedLabels, TEXT(", "));
	return Result;
}

FCargoMapSources CollectCargoMapSources(const UStellarSystemDefinition& System)
{
	return CollectCargoMapSources(System, [](const UCargoSourceList& List) { return FindSpawnerOf(List); });
}

TArray<FAssetData> ListStellarSystemAssets()
{
	return ListAssetsSortedByName(UStellarSystemDefinition::StaticClass());
}

UPlanetAttributeDefinition* FindPlanetAttributesOf(const UStellarSystemDefinition& System, int32* OutMatchCount)
{
	UPlanetAttributeDefinition* First = nullptr;
	int32 MatchCount = 0;
	for (const FAssetData& Asset : ListAssetsSortedByName(UPlanetAttributeDefinition::StaticClass()))
	{
		UPlanetAttributeDefinition* Candidate = Cast<UPlanetAttributeDefinition>(Asset.GetAsset());
		if (Candidate && Candidate->System == &System)
		{
			First = First ? First : Candidate;
			++MatchCount;
		}
	}
	if (OutMatchCount)
	{
		*OutMatchCount = MatchCount;
	}
	return First;
}

FCargoMapShipCargo ResolveShipCargo(TConstArrayView<const ACargoRing*> Rings)
{
	FCargoMapShipCargo Result;
	TArray<const UShipCargoTuning*> Tunings;
	for (const ACargoRing* Ring : Rings)
	{
		if (Ring)
		{
			Result.ReadObjects.AddUnique(Ring->GetClass());
			Tunings.AddUnique(&Ring->GetTuning());
		}
	}
	if (Tunings.IsEmpty())
	{
		Result.Tuning = GetDefault<UShipCargoTuning>();
		Result.Issues.Add(TEXT("No ship Blueprint has a cargo ring; the map uses the class default ship cargo tuning."));
		return Result;
	}
	Result.Tuning = Tunings[0];
	Result.ReadObjects.Append(Tunings);
	if (Tunings.Num() > 1)
	{
		TArray<FString> Names;
		for (const UShipCargoTuning* Tuning : Tunings)
		{
			Names.Add(Tuning->GetName());
		}
		Result.Issues.Add(FString::Printf(TEXT("%d ship cargo tunings are in use (%s); the map uses %s."),
			Tunings.Num(), *FString::Join(Names, TEXT(", ")), *Names[0]));
	}
	return Result;
}

FCargoMapShipCargo FindShipCargo()
{
	TSet<FTopLevelAssetPath> DerivedPaths;
	IAssetRegistry::Get()->GetDerivedClassNames({ASKKBShipPawn::StaticClass()->GetClassPathName()}, {}, DerivedPaths);
	TArray<FString> ShipClassPaths;
	for (const FTopLevelAssetPath& Path : DerivedPaths)
	{
		ShipClassPaths.Add(Path.ToString());
	}
	ShipClassPaths.Sort();

	TArray<const UObject*> Ships;
	TArray<const ACargoRing*> Rings;
	for (const FString& ShipClassPath : ShipClassPaths)
	{
		const UClass* ShipClass = TSoftClassPtr<ASKKBShipPawn>(FSoftObjectPath(ShipClassPath)).LoadSynchronous();
		if (!ShipClass)
		{
			continue;
		}
		const ASKKBShipPawn* Ship = ShipClass->GetDefaultObject<ASKKBShipPawn>();
		Ships.Add(ShipClass);
		if (Ship->CargoRingClass)
		{
			Rings.Add(Ship->CargoRingClass->GetDefaultObject<ACargoRing>());
		}
	}
	FCargoMapShipCargo Result = ResolveShipCargo(Rings);
	Result.ReadObjects.Append(Ships);
	return Result;
}
