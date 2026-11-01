#include "World/SolarSystemActor.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Flight/Ship/ShipPawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "World/OrbitActor.h"
#include "World/PlanetActor.h"
#include "World/SolarSystemLayout.h"
#include "World/SolarSystemPreset.h"

DEFINE_LOG_CATEGORY_STATIC(LogSolarSystemActor, Log, All);

namespace SolarSystemActorPrivate
{
	/** Undo support: Modify() exists in editor builds only. */
	void RecordForUndo(UObject* Object)
	{
#if WITH_EDITOR
		if (Object)
		{
			Object->Modify();
		}
#else
		(void)Object;
#endif
	}

	void WriteOrbitPreset(AOrbitActor& Orbit, const FOrbitPreset& OrbitPreset)
	{
		Orbit.SetOrbit(OrbitPreset.Radius, OrbitPreset.Normal);
		Orbit.LineColor = OrbitPreset.LineColor;
		Orbit.LineSegments = FMath::Max(OrbitPreset.LineSegments, 3);
		Orbit.bDrawLines = OrbitPreset.bDrawLines;
		Orbit.SourceOrbitId = OrbitPreset.OrbitId;
	}

	void WritePlanetPreset(APlanetActor& Planet, const FPlanetPreset& PlanetPreset, AOrbitActor* Orbit)
	{
		Planet.Orbit = Orbit;
		Planet.SourceOrbitId = PlanetPreset.OrbitId;
		Planet.SourcePlanetId = PlanetPreset.Body.BodyId;
		Planet.bIsStar = false;
		Planet.OrbitAngleDegrees = PlanetPreset.InitialAngleDegrees;
		Planet.OrbitalSpeedDegreesPerSecond = PlanetPreset.OrbitalSpeedDegreesPerSecond;
		Planet.VisualRadius = PlanetPreset.Body.VisualRadius;
		Planet.CollisionRadius = PlanetPreset.Body.CollisionRadius;
		Planet.Color = PlanetPreset.Body.Color;
		Planet.Glow = PlanetPreset.Body.Glow;
		Planet.GlowHaze = PlanetPreset.Body.GlowHaze;
	}

	void WriteCentralBodyPreset(APlanetActor& Star, const FBodyPreset& Body)
	{
		Star.Orbit = nullptr;
		Star.SourceOrbitId = NAME_None;
		Star.SourcePlanetId = Body.BodyId;
		Star.bIsStar = true;
		Star.OrbitAngleDegrees = 0.f;
		Star.OrbitalSpeedDegreesPerSecond = 0.f;
		Star.VisualRadius = Body.VisualRadius;
		Star.CollisionRadius = Body.CollisionRadius;
		Star.Color = Body.Color;
		Star.Glow = Body.Glow;
		Star.GlowHaze = Body.GlowHaze;
	}

	/** The first broken reference, so one message names the same problem for every report site. */
	FString DescribeFirstBrokenReference(const ASolarSystemActor& System)
	{
		if (!System.Star)
		{
			return TEXT("the assembly needs a star");
		}

		for (const TObjectPtr<APlanetActor>& Planet : System.Planets)
		{
			if (Planet && !Planet->Orbit && Planet != System.Star)
			{
				return FString::Printf(TEXT("planet %s has no orbit"), *GetNameSafe(Planet.Get()));
			}
		}

		return TEXT("every planet resolves its own orbit");
	}

	/** Shared by the one incomplete-layout report, so the message names the same counts. */
	FString DescribeIncompleteLayout(const ASolarSystemActor& System)
	{
		return FString::Printf(TEXT("%s; found %d orbits, %d planets, star %s"),
			*DescribeFirstBrokenReference(System), System.Orbits.Num(), System.Planets.Num(),
			*GetNameSafe(System.Star.Get()));
	}

	/** Logs every id used by more than one actor and returns the number of duplicated ids. */
	int32 ReportDuplicateIds(const TCHAR* Kind, const FString& OwnerName, const TArray<FName>& Ids)
	{
		TMap<FName, int32> UsageCounts;
		for (const FName& Id : Ids)
		{
			if (!Id.IsNone())
			{
				++UsageCounts.FindOrAdd(Id);
			}
		}

		int32 ProblemCount = 0;
		for (const TPair<FName, int32>& Pair : UsageCounts)
		{
			if (Pair.Value < 2)
			{
				continue;
			}
			++ProblemCount;
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: %s id %s is used by %d actors."), *OwnerName, Kind,
				*Pair.Key.ToString(), Pair.Value);
		}
		return ProblemCount;
	}
}

ASolarSystemActor::ASolarSystemActor()
{
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void ASolarSystemActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Derived state only. A level that has not been assembled yet is left alone: spawning here would
	// run construction again and duplicate actors.
	RefreshDerived();
}

void ASolarSystemActor::BeginPlay()
{
	Super::BeginPlay();

	// BatchedLines is not a UPROPERTY, so the orbit rings are never serialized with the level.
	RefreshDerived();

	if (bDisableShipGravity)
	{
		// The handler fires right after the pawn spawns and before its first tick, so no physics
		// step ever applies gravity. The lambda must capture nothing: the world owns the handler,
		// so EndPlay needs no unregister. A future change that needs `this` must unregister it.
		GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda(
			[](AActor* SpawnedActor)
			{
				if (AShipPawn* Ship = Cast<AShipPawn>(SpawnedActor))
				{
					Ship->SetGravityEnabled(false);
				}
			}));

		// A pawn that already exists predates the handler, so it is switched off here rather than
		// on the next tick: every physics step it runs with gravity on leaves velocity behind.
		bool bDisabledAnyPawn = false;
		for (TActorIterator<AShipPawn> It(GetWorld()); It; ++It)
		{
			It->SetGravityEnabled(false);
			bDisabledAnyPawn = true;
		}

		// The backstop only runs when the sweep above found no pawn. A pawn spawned later is
		// already covered by the OnActorSpawned handler.
		if (!bDisabledAnyPawn)
		{
			GetWorldTimerManager().SetTimerForNextTick(this, &ASolarSystemActor::DisableShipGravity);
		}
	}
}

void ASolarSystemActor::DisableShipGravity()
{
	AShipPawn* Ship = Cast<AShipPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Ship)
	{
		UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: no player pawn to disable gravity on."), *GetName());
		return;
	}

	Ship->SetGravityEnabled(false);
}

bool ASolarSystemActor::HasCompleteLayout() const
{
	if (!Star)
	{
		return false;
	}

	for (const TObjectPtr<APlanetActor>& Planet : Planets)
	{
		// An empty slot is a broken reference that ValidateSystem() reports, so it is skipped here
		// instead of stopping the refresh for the whole assembly. The central body is the one body
		// without an orbit; every other planet has to resolve one.
		if (Planet && !Planet->Orbit && Planet != Star)
		{
			return false;
		}
	}
	return true;
}

void ASolarSystemActor::Rebuild()
{
	RefreshDerived();
}

void ASolarSystemActor::RefreshDerived()
{
	if (bIsRefreshing)
	{
		// OnConstruction runs it while the editor or a PIE duplication constructs the actors; a
		// nested call would write the same transforms again and recurse through the same callbacks.
		return;
	}
	// The guard has to clear on every exit, including the incomplete-layout return below.
	TGuardValue<bool> RefreshScope(bIsRefreshing, true);

	// The star role comes from the reference, not from the preset workflow: a level loaded without
	// one still renders its central body with the star material. Set before the layout check, so an
	// assembly that lost its star still clears the stale flag, and before the pass, so a body that
	// is both the star and a planets entry is drawn as the star by both visits.
	ApplyStarRole();

	if (!HasCompleteLayout())
	{
		// One report site and one level for both construction and an explicit Rebuild(): the level
		// assembly calls OnConstruction once per actor it adds and is incomplete every time, so the
		// message fires once per breakage instead of once per pass. A complete refresh clears the
		// flag, so a layout that breaks later reports again instead of staying silent.
		if (!bReportedIncompleteLayout)
		{
			bReportedIncompleteLayout = true;
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: %s. Nothing was updated."), *GetName(),
				*SolarSystemActorPrivate::DescribeIncompleteLayout(*this));
		}
		return;
	}
	bReportedIncompleteLayout = false;

	// One pass per actor and no pairing across the arrays: an orbit redraws itself and any number of
	// planets may share it.
	for (const TObjectPtr<AOrbitActor>& Orbit : Orbits)
	{
		if (Orbit)
		{
			Orbit->RefreshDerived();
		}
	}

	for (const TObjectPtr<APlanetActor>& Planet : Planets)
	{
		if (Planet)
		{
			Planet->RefreshDerived();
		}
	}

	Star->RefreshDerived();
}

void ASolarSystemActor::ApplyStarRole()
{
	// A body that stopped being the star must lose the flag and the star material even when it is
	// not in Planets, so the refresh pass will not visit it: it is refreshed here instead. Runs
	// before the layout check, so an assembly without a star still clears the stale flag.
	if (PreviousStar && PreviousStar != Star)
	{
		PreviousStar->bIsStar = false;
		PreviousStar->RefreshDerived();
	}
	PreviousStar = Star;

	// The reference is the only source of the role, so a planets entry that is not the star never
	// keeps a flag written by an earlier star.
	for (const TObjectPtr<APlanetActor>& Planet : Planets)
	{
		if (Planet && Planet != Star)
		{
			Planet->bIsStar = false;
		}
	}

	if (!Star)
	{
		return;
	}

	// Only the role is derived here, so a refresh never reverts a radius the author edited; the
	// preset workflow is the only writer of the radii.
	Star->bIsStar = true;
}

void ASolarSystemActor::ApplyPreset()
{
	WritePresetToMatchedActors(true, TEXT("ApplyPreset"));
}

void ASolarSystemActor::ResetToPreset()
{
	WritePresetToMatchedActors(false, TEXT("ResetToPreset"));
}

void ASolarSystemActor::RefreshVisuals()
{
	RefreshDerived();
}

void ASolarSystemActor::WritePresetToMatchedActors(bool bCreateMissing, const TCHAR* OperationName)
{
	if (!Preset)
	{
		UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: no preset assigned; nothing was written."), *GetName());
		return;
	}

	int32 CreatedCount = 0;
	int32 UpdatedCount = 0;
	int32 SkippedCount = 0;
	int32 EmptyIdCount = 0;

	// The gravity switch belongs to the preset as much as the geometry does, so both preset writes
	// carry it. The call owns its transaction, so undo restores the previous value.
	SolarSystemActorPrivate::RecordForUndo(this);
	bDisableShipGravity = Preset->bDisableShipGravity;

	// A deleted actor leaves a null slot, and the preset can only match real actors, so the empty
	// entries are dropped before the repair writes the list back.
	Orbits.RemoveAll([](const TObjectPtr<AOrbitActor>& Orbit) { return !Orbit; });
	Planets.RemoveAll([](const TObjectPtr<APlanetActor>& Planet) { return !Planet; });

	// Two entries with the same id match one actor, so the later entry silently overwrites the
	// earlier one while the counters still report both.
	TSet<FName> SeenOrbitIds;
	for (const FOrbitPreset& OrbitPreset : Preset->Orbits)
	{
		if (!OrbitPreset.OrbitId.IsNone() && SeenOrbitIds.Contains(OrbitPreset.OrbitId))
		{
			UE_LOG(LogSolarSystemActor, Warning,
				TEXT("%s: preset lists orbit id %s twice; the later entry overwrites the earlier one."),
				*GetName(), *OrbitPreset.OrbitId.ToString());
		}
		SeenOrbitIds.Add(OrbitPreset.OrbitId);
	}

	TSet<FName> SeenPlanetIds;
	for (const FPlanetPreset& PlanetPreset : Preset->Planets)
	{
		if (!PlanetPreset.Body.BodyId.IsNone() && SeenPlanetIds.Contains(PlanetPreset.Body.BodyId))
		{
			UE_LOG(LogSolarSystemActor, Warning,
				TEXT("%s: preset lists planet id %s twice; the later entry overwrites the earlier one."),
				*GetName(), *PlanetPreset.Body.BodyId.ToString());
		}
		SeenPlanetIds.Add(PlanetPreset.Body.BodyId);
	}

	for (const FOrbitPreset& OrbitPreset : Preset->Orbits)
	{
		if (OrbitPreset.OrbitId.IsNone())
		{
			// An empty id matches no actor, so writing it would spawn another one on every call.
			++EmptyIdCount;
			continue;
		}

		AOrbitActor* Orbit = FindOrbitById(OrbitPreset.OrbitId);
		if (!Orbit)
		{
			if (!bCreateMissing)
			{
				++SkippedCount;
				continue;
			}
			Orbit = SpawnOrbitActor();
			if (!Orbit)
			{
				++SkippedCount;
				continue;
			}
			++CreatedCount;
		}
		else
		{
			SolarSystemActorPrivate::RecordForUndo(Orbit);
			++UpdatedCount;
		}

		SolarSystemActorPrivate::WriteOrbitPreset(*Orbit, OrbitPreset);
	}

	for (const FPlanetPreset& PlanetPreset : Preset->Planets)
	{
		if (PlanetPreset.Body.BodyId.IsNone() || PlanetPreset.OrbitId.IsNone())
		{
			// The same rule as an empty orbit id: nothing can be matched, so nothing is spawned.
			++EmptyIdCount;
			continue;
		}

		AOrbitActor* Orbit = FindOrbitById(PlanetPreset.OrbitId);
		if (!Orbit)
		{
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: preset body %s names orbit %s, which no actor has."),
				*GetName(), *PlanetPreset.Body.BodyId.ToString(), *PlanetPreset.OrbitId.ToString());
			++SkippedCount;
			continue;
		}

		APlanetActor* Planet = FindPlanetById(PlanetPreset.Body.BodyId);
		if (!Planet)
		{
			if (!bCreateMissing)
			{
				++SkippedCount;
				continue;
			}
			Planet = SpawnPlanetActor();
			if (!Planet)
			{
				++SkippedCount;
				continue;
			}
			Planets.Add(Planet);
			++CreatedCount;
		}
		else
		{
			SolarSystemActorPrivate::RecordForUndo(Planet);
			++UpdatedCount;
		}

		SolarSystemActorPrivate::WritePlanetPreset(*Planet, PlanetPreset, Orbit);
		// The preset write is the transaction owner here, so the attachment follows the reference.
		Planet->SyncParentToOrbit();
	}

	if (!Star && bCreateMissing)
	{
		Star = SpawnPlanetActor();
		if (Star)
		{
			++CreatedCount;
		}
	}

	if (Star)
	{
		SolarSystemActorPrivate::RecordForUndo(Star);
		SolarSystemActorPrivate::WriteCentralBodyPreset(*Star, Preset->CentralBody);
		// The central body has no orbit, so its parent follows the cleared reference.
		Star->SyncParentToOrbit();
		++UpdatedCount;
	}
	else
	{
		++SkippedCount;
	}

	if (EmptyIdCount > 0)
	{
		UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: %s skipped %d preset entries that have an empty id."),
			*GetName(), OperationName, EmptyIdCount);
	}

	RefreshDerived();

	UE_LOG(LogSolarSystemActor, Display, TEXT("%s: %s with preset %s wrote %d created, %d updated, %d skipped."),
		*GetName(), OperationName, *GetNameSafe(Preset.Get()), CreatedCount, UpdatedCount, SkippedCount);
}

void ASolarSystemActor::RegenerateProcedural()
{
	if (!Preset)
	{
		UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: no preset assigned; the generator did not run."), *GetName());
		return;
	}

	const TArray<FPlanetLayout> Layout =
		SolarSystemLayout::GenerateSolarSystemLayout(Preset->GeneratorDefaults, static_cast<uint32>(Preset->Seed));

	int32 UpdatedCount = 0;
	int32 SkippedCount = 0;
	int32 SharedOrbitSkipCount = 0;

	// Two planets may share one orbit, and the record is per planet. Writing the orbit once per pass
	// keeps the first planet in charge of the ring instead of the last one overwriting it.
	TSet<AOrbitActor*> WrittenOrbits;

	for (const FPlanetLayout& Record : Layout)
	{
		// Only the actors the assembly already has take the generated values; the generator never
		// creates or deletes anything.
		APlanetActor* Planet = FindPlanetById(FName(*Record.Id));
		if (!Planet || !Planet->Orbit)
		{
			++SkippedCount;
			continue;
		}

		SolarSystemActorPrivate::RecordForUndo(Planet);

		AOrbitActor* PlanetOrbit = Planet->Orbit;
		if (WrittenOrbits.Contains(PlanetOrbit))
		{
			++SharedOrbitSkipCount;
		}
		else
		{
			SolarSystemActorPrivate::RecordForUndo(PlanetOrbit);
			PlanetOrbit->SetOrbit(Record.OrbitRadius, Record.OrbitNormal);
			WrittenOrbits.Add(PlanetOrbit);
		}

		Planet->OrbitAngleDegrees = Record.OrbitAngleDegrees;
		Planet->VisualRadius = Record.VisualRadius;
		Planet->CollisionRadius = Record.CollisionRadius;
		Planet->Color = Record.Color;
		++UpdatedCount;
	}

	RefreshDerived();

	UE_LOG(LogSolarSystemActor, Display,
		TEXT("%s: RegenerateProcedural updated %d planets, skipped %d, and skipped %d orbit writes that two ")
		TEXT("planets share."),
		*GetName(), UpdatedCount, SkippedCount, SharedOrbitSkipCount);
}

void ASolarSystemActor::ValidateSystem()
{
	const int32 ProblemCount = ReportDuplicateIds() + ReportBrokenReferences() + ReportGeometryIssues();

	if (ProblemCount == 0)
	{
		UE_LOG(LogSolarSystemActor, Display, TEXT("%s: %d orbits, %d planets, star %s; no problems found."),
			*GetName(), Orbits.Num(), Planets.Num(), *GetNameSafe(Star.Get()));
		return;
	}

	UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: %d problems in %d orbits and %d planets."), *GetName(),
		ProblemCount, Orbits.Num(), Planets.Num());
}

int32 ASolarSystemActor::ReportDuplicateIds() const
{
	TArray<FName> OrbitIds;
	TArray<FName> PlanetIds;

	OrbitIds.Reserve(Orbits.Num());
	for (const TObjectPtr<AOrbitActor>& Orbit : Orbits)
	{
		if (Orbit)
		{
			OrbitIds.Add(Orbit->SourceOrbitId);
		}
	}

	PlanetIds.Reserve(Planets.Num() + 1);
	for (const TObjectPtr<APlanetActor>& Planet : Planets)
	{
		if (Planet)
		{
			PlanetIds.Add(Planet->SourcePlanetId);
		}
	}
	if (Star && !Planets.Contains(Star))
	{
		PlanetIds.Add(Star->SourcePlanetId);
	}

	return SolarSystemActorPrivate::ReportDuplicateIds(TEXT("orbit"), GetName(), OrbitIds)
		+ SolarSystemActorPrivate::ReportDuplicateIds(TEXT("planet"), GetName(), PlanetIds);
}

int32 ASolarSystemActor::ReportBrokenReferences() const
{
	int32 ProblemCount = 0;

	if (!Star)
	{
		++ProblemCount;
		UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: no star is assigned."), *GetName());
	}

	for (int32 Index = 0; Index < Orbits.Num(); ++Index)
	{
		if (!Orbits[Index])
		{
			++ProblemCount;
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: orbit %d is null."), *GetName(), Index);
		}
	}

	for (int32 Index = 0; Index < Planets.Num(); ++Index)
	{
		const APlanetActor* Planet = Planets[Index];
		if (!Planet)
		{
			++ProblemCount;
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: planet %d is null."), *GetName(), Index);
			continue;
		}
		if (!Planet->Orbit)
		{
			// The central body is the one body allowed to have no orbit, the same rule
			// HasCompleteLayout() applies, so it is not a broken reference.
			if (Planet != Star.Get())
			{
				++ProblemCount;
				UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: planet %s has no orbit."), *GetName(),
					*GetNameSafe(Planet));
			}
			continue;
		}
		if (!Orbits.Contains(Planet->Orbit))
		{
			++ProblemCount;
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: planet %s points at orbit %s, which is not in this system."),
				*GetName(), *GetNameSafe(Planet), *GetNameSafe(Planet->Orbit.Get()));
		}
	}

	return ProblemCount;
}

int32 ASolarSystemActor::ReportGeometryIssues() const
{
	const float Boundary = WorldBoundary();
	int32 ProblemCount = 0;

	for (const TObjectPtr<AOrbitActor>& Orbit : Orbits)
	{
		if (!Orbit)
		{
			continue;
		}
		if (Orbit->OrbitNormal.IsNearlyZero())
		{
			++ProblemCount;
			UE_LOG(LogSolarSystemActor, Warning, TEXT("%s: orbit %s has the degenerate normal %s."), *GetName(),
				*GetNameSafe(Orbit.Get()), *Orbit->OrbitNormal.ToString());
		}
	}

	for (const TObjectPtr<APlanetActor>& Planet : Planets)
	{
		if (!Planet || !Planet->Orbit)
		{
			continue;
		}
		const double OuterEdge = static_cast<double>(FMath::Max(Planet->Orbit->OrbitRadius, 0.f))
			+ FMath::Max(Planet->VisualRadius, Planet->CollisionRadius);
		if (OuterEdge > Boundary)
		{
			++ProblemCount;
			UE_LOG(LogSolarSystemActor, Warning,
				TEXT("%s: planet %s reaches %.1f, beyond the world boundary %.1f."), *GetName(),
				*GetNameSafe(Planet.Get()), OuterEdge, Boundary);
		}
	}

	return ProblemCount;
}

AOrbitActor* ASolarSystemActor::FindOrbitById(FName OrbitId) const
{
	if (OrbitId.IsNone())
	{
		return nullptr;
	}

	for (const TObjectPtr<AOrbitActor>& Orbit : Orbits)
	{
		if (Orbit && Orbit->SourceOrbitId == OrbitId)
		{
			return Orbit;
		}
	}
	return nullptr;
}

APlanetActor* ASolarSystemActor::FindPlanetById(FName PlanetId) const
{
	if (PlanetId.IsNone())
	{
		return nullptr;
	}

	for (const TObjectPtr<APlanetActor>& Planet : Planets)
	{
		if (Planet && Planet->SourcePlanetId == PlanetId)
		{
			return Planet;
		}
	}
	return nullptr;
}

AOrbitActor* ASolarSystemActor::SpawnOrbitActor()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AOrbitActor* Orbit = World->SpawnActor<AOrbitActor>(AOrbitActor::StaticClass(), GetActorTransform(), SpawnParameters);
	if (!Orbit)
	{
		return nullptr;
	}

	Orbit->SetFlags(RF_Transactional);
	// The spawn already placed the actor in world space, so the relative transform it keeps on
	// attachment must be derived from that world transform, not copied from it.
	Orbit->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	Orbits.Add(Orbit);
	return Orbit;
}

APlanetActor* ASolarSystemActor::SpawnPlanetActor()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	APlanetActor* Planet = World->SpawnActor<APlanetActor>(APlanetActor::StaticClass(), GetActorTransform(), SpawnParameters);
	if (!Planet)
	{
		return nullptr;
	}

	Planet->SetFlags(RF_Transactional);
	// Same rule as the orbit: the spawn point is a world transform, so it is kept as one.
	Planet->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	return Planet;
}

float ASolarSystemActor::WorldBoundary() const
{
	const USolarSystemPreset* BoundarySource = Preset ? Preset.Get() : GetDefault<USolarSystemPreset>();
	return BoundarySource->GeneratorDefaults.WorldBoundary;
}

#if WITH_EDITOR
void ASolarSystemActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);

	RefreshDerived();
}

void ASolarSystemActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	RefreshDerived();
}

void ASolarSystemActor::PostEditUndo()
{
	Super::PostEditUndo();

	RefreshDerived();
}
#endif
