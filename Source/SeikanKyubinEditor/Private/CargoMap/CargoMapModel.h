#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"
#include "Cargo/CargoColour.h"
#include "CargoMap/CargoMapGeometry.h"
#include "UObject/WeakObjectPtrTemplates.h"

class ACargoRing;
class ACargoSourceSpawner;
class UCargoDefinition;
class UCargoSource;
class UCargoSourceList;
class UPlanetAttributeDefinition;
class UShipCargoTuning;
class UStellarSystemDefinition;

struct FCargoMapStar
{
	FName Id;
	FVector2D CentreCm = FVector2D::ZeroVector;
	double RadiusCm = 0.0;
};

struct FCargoMapOrbit
{
	/** A closed loop: the last point repeats the first. */
	TArray<FVector2D> PointsCm;
};

struct FCargoMapPlanet
{
	FName PlanetId;
	FVector2D CentreCm = FVector2D::ZeroVector;
	double RadiusCm = 0.0;
	/** None when the planet has no attribute row. */
	EPlanetColour Colour = EPlanetColour::None;
	FString Label;
	/** 0 when the planet has no attribute row. */
	int32 SatisfactionTarget = 0;
};

/** The ground one cargo source item covers, as strips of the map. */
struct FCargoMapArea
{
	TWeakObjectPtr<UCargoSource> Source;
	/** The source class's display name and the cargo's colour letter, e.g. "Belt G". */
	FString Name;
	/** None when the item has no Cargo. */
	EPlanetColour Colour = EPlanetColour::None;
	TWeakObjectPtr<UCargoDefinition> Cargo;
	/** The most cargo the item keeps in the world at once: Count, or for a thrust the MaxCount of both emitters. */
	int32 SupplyCount = 0;
	TArray<FCargoMapBand> Bands;
};

struct FCargoMapModel
{
	TArray<FCargoMapStar> Stars;
	TArray<FCargoMapOrbit> Orbits;
	TArray<FCargoMapPlanet> Planets;
	TArray<FCargoMapArea> Areas;

	/** The launch ranges from a planet's surface; 0 when the model has no ship cargo tuning. */
	double ShootRangeCm = 0.0;
	double AutoSendRangeCm = 0.0;

	/** The circle that holds every item; Fit shows it. */
	FVector2D BoundsCentreCm = FVector2D::ZeroVector;
	double BoundsRadiusCm = 0.0;

	/** Every object the builder read: a change to one of them changes the model. */
	TArray<TWeakObjectPtr<const UObject>> ReadObjects;
};

/** What is selected: nothing, a planet of the system definition, or an asset: a cargo source item, a cargo definition, or the ship cargo tuning. */
struct FCargoMapSelection
{
	FName PlanetId;
	TWeakObjectPtr<UObject> Asset;

	static FCargoMapSelection OfPlanet(FName InPlanetId) { return {InPlanetId, nullptr}; }
	static FCargoMapSelection OfAsset(UObject* InAsset) { return {NAME_None, InAsset}; }

	bool IsNone() const { return PlanetId.IsNone() && !Asset.IsValid(); }
	bool Selects(const FCargoMapPlanet& Planet) const { return !PlanetId.IsNone() && PlanetId == Planet.PlanetId; }
	/** True for the area's source item and for its cargo definition. */
	bool Selects(const FCargoMapArea& Area) const;

	bool operator==(const FCargoMapSelection& Other) const { return PlanetId == Other.PlanetId && Asset == Other.Asset; }
};

/** One launch range as a circle round a planet. */
struct FCargoMapRangeRing
{
	FVector2D CentreCm = FVector2D::ZeroVector;
	double RadiusCm = 0.0;
	bool bShoot = false;
	/** e.g. "Shoot 300 m". */
	FString Label;
};

/** The launch ranges to draw: round the selected planet, or round every planet when the ship cargo tuning is selected. Radius = planet radius + range; a range of 0 gives no ring. Shoot first, then auto send, per planet. */
TArray<FCargoMapRangeRing> ListCargoMapRangeRings(const FCargoMapModel& Model, const FCargoMapSelection& Selection);

/** One colour's demand against its supply. */
struct FCargoMapBalance
{
	EPlanetColour Colour = EPlanetColour::None;
	/** The sum of SatisfactionTarget of the planets of the colour. */
	int32 Demand = 0;
	/** The sum of SupplyCount of the areas of the colour. */
	int32 Supply = 0;

	bool IsShort() const { return Supply < Demand; }
	/** e.g. "R 10 / 60"; "(no planet)" or "(no source)" follows when one side is 0. */
	FString ToText() const;
};

/** Red, Green, Blue in that order; a colour with no planet and no area is left out. */
TArray<FCargoMapBalance> BuildCargoMapBalance(const FCargoMapModel& Model);

/** What the model shows as incomplete: a planet without a colour, an area without a cargo colour. */
TArray<FString> ListCargoMapModelIssues(const FCargoMapModel& Model);

/** Each asset's IsDataValid errors and warnings, as "<asset name>: <message>". Null entries are skipped. */
TArray<FString> ListDataValidationIssues(TConstArrayView<const UObject*> Assets);

/** One cargo source item of the system and the seed its context gets: the spawner's seed plus the item's index in its list. */
struct FCargoMapSourceItem
{
	UCargoSource* Item = nullptr;
	int32 Seed = 0;
};

/** The system at its start: planets at InitialPhaseDeg, the system actor at the origin. Attributes and ShipCargo may be null. */
FCargoMapModel BuildCargoMapModel(const UStellarSystemDefinition& System, const UPlanetAttributeDefinition* Attributes,
	TConstArrayView<FCargoMapSourceItem> Sources = {}, const UShipCargoTuning* ShipCargo = nullptr);

/** A planet wins over an area; among areas the one with the least area wins. MinPlanetRadiusCm is the planet pick radius at least. */
FCargoMapSelection PickCargoMapItem(const FCargoMapModel& Model, const FVector2D& PointCm, double MinPlanetRadiusCm, bool bPickAreas = true);

/** The cargo source items of the system, found in every UCargoSourceList asset. */
struct FCargoMapSources
{
	TArray<FCargoMapSourceItem> Items;
	/** The lists that hold at least one item of the system. */
	TArray<UCargoSourceList*> Lists;
	/** The objects whose Seed was read: a spawner, or the class default when there is none. */
	TArray<const UObject*> ReadObjects;
	/** e.g. "Seed 12345 (default)": the seeds of the lists above; (default) marks a list with no spawner in the editor world. */
	FString SeedLabel;
};

/** The spawner in the editor world that uses the given list; null when there is none. */
const ACargoSourceSpawner* FindSpawnerOf(const UCargoSourceList& List);

FCargoMapSources CollectCargoMapSources(const UStellarSystemDefinition& System);

/** As above, with the spawner lookup given by the caller (a spec uses this). */
FCargoMapSources CollectCargoMapSources(const UStellarSystemDefinition& System,
	TFunctionRef<const ACargoSourceSpawner*(const UCargoSourceList&)> LookupSpawner);

/** Every UStellarSystemDefinition asset, sorted by name. */
TArray<FAssetData> ListStellarSystemAssets();

/** The first UPlanetAttributeDefinition whose System is the given one; null when there is none. OutMatchCount gets how many there are. */
UPlanetAttributeDefinition* FindPlanetAttributesOf(const UStellarSystemDefinition& System, int32* OutMatchCount = nullptr);

/** The tuning the game's cargo ring reads, with what the lookup read and what the map should tell about it. */
struct FCargoMapShipCargo
{
	/** Never null: the class defaults when no ship has a cargo ring. */
	const UShipCargoTuning* Tuning = nullptr;
	TArray<FString> Issues;
	TArray<const UObject*> ReadObjects;
};

/** The tuning of the given cargo rings: one distinct tuning is used; none gives the class defaults and an issue; several give the first and an issue that names them. */
FCargoMapShipCargo ResolveShipCargo(TConstArrayView<const ACargoRing*> Rings);

/** Follows the game's chain: Blueprint classes of ASKKBShipPawn, their CargoRingClass defaults, then ResolveShipCargo. */
FCargoMapShipCargo FindShipCargo();
