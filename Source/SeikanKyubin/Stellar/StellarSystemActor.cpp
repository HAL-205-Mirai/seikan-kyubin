#include "Stellar/StellarSystemActor.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Components/SceneComponent.h"
#include "CoreGlobals.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstance.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarOrbitMath.h"
#include "Stellar/StellarReadSet.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarValidation.h"
#include "UObject/UnrealType.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

namespace StellarSystemActorPrivate
{
	// AActor::Destroy leaves the editor selection's element handles alive, and the next GC then
	// asserts in TypedElementRegistry; UUnrealEdEngine::DeleteActors deselects first for the same reason.
	void DeselectInEditor(AActor& Body)
	{
#if WITH_EDITOR
		if (!GEditor || Body.GetWorld()->WorldType != EWorldType::Editor) return;
		for (UActorComponent* Component : Body.GetComponents())
		{
			if (Component && Component->IsSelected())
			{
				GEditor->SelectComponent(Component, false, true);
			}
		}
		if (Body.IsSelected())
		{
			GEditor->SelectActor(&Body, false, true);
		}
#endif
	}

	void FinishBody(AActor* Body, const FTransform& Transform, AActor* Parent, FName Id)
	{
		Body->ClearFlags(RF_Transactional);
		Body->FinishSpawning(Transform);
		Body->AttachToActor(Parent, FAttachmentTransformRules::KeepWorldTransform);
#if WITH_EDITOR
		if (Body->GetWorld()->WorldType == EWorldType::Editor)
		{
			Body->SetActorLabel(Body->GetOwner()->GetActorLabel() + TEXT("_") + Id.ToString(), false);
			Body->SetLockLocation(true);
		}
#endif
	}

	template <typename BodyType>
	void DestroyRegistry(TMap<FName, TObjectPtr<BodyType>>& Registry)
	{
		const TMap<FName, TObjectPtr<BodyType>> Bodies = MoveTemp(Registry);
		Registry.Reset();
		for (const auto& Entry : Bodies)
		{
			if (IsValid(Entry.Value) && !Entry.Value->IsActorBeingDestroyed())
			{
				DeselectInEditor(*Entry.Value);
				Entry.Value->Destroy(false, false);
			}
		}
	}
}

AStellarSystemActor::AStellarSystemActor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AStellarSystemActor::RebuildBodies()
{
	if (bRebuilding) return;
	TGuardValue<bool> RebuildScope(bRebuilding, true);
#if WITH_EDITOR
	// SpawnActor records the level in GUndo even for transient actors; only the definition is undoable.
	TGuardValue<ITransaction*> SuppressTransaction(GUndo, nullptr);
#endif
	DestroyBodies();
#if WITH_EDITOR
	ReadObjects.Reset();
	StellarReadSet::AddIfValid(ReadObjects, Definition);
	StellarReadSet::AddIfValid(ReadObjects, PlanetAttributes);
#endif
	UWorld* World = GetWorld();
	if (!Definition || !World || World->bIsTearingDown) return;
	const FStellarBuildPlan Plan = StellarValidation::BuildPlan(*Definition);
	const FTransform RigidTransform(GetActorRotation(), GetActorLocation());
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.OverrideLevel = GetLevel();
	SpawnParams.ObjectFlags = RF_Transient | RF_DuplicateTransient | RF_TextExportTransient;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.bDeferConstruction = true;

	UMaterialInstance* OrbitLineMaterial = Definition->OrbitLineMaterial.LoadSynchronous();
	for (int32 Index : Plan.ValidOrbitIndices)
	{
		const FOrbitDefinition& Entry = Definition->Orbits[Index];
		const FTransform Transform = StellarOrbitMath::OrbitLocalTransform(Entry) * RigidTransform;
		AStellarOrbitActor* Orbit = World->SpawnActor<AStellarOrbitActor>(AStellarOrbitActor::StaticClass(), Transform, SpawnParams);
		if (!Orbit) continue;
		Orbit->InitializeFromDefinition(Entry, OrbitLineMaterial);
		StellarSystemActorPrivate::FinishBody(Orbit, Transform, this, Entry.OrbitId);
		OrbitsById.Add(Entry.OrbitId, Orbit);
	}
	TArray<TObjectPtr<AStar>> Stars;
	for (int32 Index : Plan.ValidStarIndices)
	{
		const FStarDefinition& Entry = Definition->Stars[Index];
		const FTransform LocalTransform(Entry.InitialTransform.GetRotation(), Entry.InitialTransform.GetLocation());
		const FTransform Transform = LocalTransform * RigidTransform;
		UClass* StarClass = Entry.StarClass.LoadSynchronous();
#if WITH_EDITOR
		StellarReadSet::AddIfValid(ReadObjects, StarClass);
#endif
		AStar* Star = World->SpawnActor<AStar>(StarClass, Transform, SpawnParams);
		if (!Star) continue;
		FStarSpawnParams Params;
		Params.StarId = Entry.StarId;
		Params.Scale = Entry.Scale;
		Params.Light = Entry.Light;
		Params.Motion = Entry.Motion;
		Params.TimeScale = FMath::Max(Definition->TimeScale, 0.f);
		Params.SystemTransform = RigidTransform;
		Star->InitializeFromSystem(Params);
		StellarSystemActorPrivate::FinishBody(Star, Transform, this, Entry.StarId);
		StarsById.Add(Entry.StarId, Star);
		Stars.Add(Star);
	}
	for (int32 Index : Plan.ValidPlanetIndices)
	{
		const FPlanetDefinition& Entry = Definition->Planets[Index];
		AStellarOrbitActor* Orbit = FindOrbit(Entry.OrbitId);
		if (!Orbit) continue;
		const FTransform Transform(Orbit->GetActorQuat(), Orbit->GetOrbitPosition(Entry.InitialPhaseDeg));
		UClass* PlanetClass = Entry.PlanetClass.LoadSynchronous();
#if WITH_EDITOR
		StellarReadSet::AddIfValid(ReadObjects, PlanetClass);
		if (const APlanet* Defaults = PlanetClass ? PlanetClass->GetDefaultObject<APlanet>() : nullptr)
		{
			StellarReadSet::AddIfValid(ReadObjects, Defaults->VisualDefinition);
		}
#endif
		APlanet* Planet = World->SpawnActor<APlanet>(PlanetClass, Transform, SpawnParams);
		if (!Planet) continue;
		FPlanetSpawnParams Params;
		Params.PlanetId = Entry.PlanetId;
		Params.VisualId = Entry.VisualId;
		Params.Orbit = Orbit;
		Params.TimeScale = FMath::Max(Definition->TimeScale, 0.f);
		Params.InitialPhaseDeg = Entry.InitialPhaseDeg;
		Params.OrbitalSpeedDegS = Entry.OrbitalSpeedDegS;
		Params.SpinAxis = Entry.SpinAxis;
		Params.SpinSpeedDegS = Entry.SpinSpeedDegS;
		Params.Scale = Entry.Scale;
		Params.CollisionScale = Entry.CollisionScale;
		Params.Stars = Stars;
		Planet->InitializeFromSystem(Params);
		StellarSystemActorPrivate::FinishBody(Planet, Transform, Orbit, Entry.PlanetId);
		if (const FPlanetAttributes* Row = FindPlanetAttributes(Entry.PlanetId))
		{
			Planet->GetCargoReceiver()->Configure(Row->Colour, Row->SatisfactionTarget, Planet->GetBodyRadiusCm());
		}
		PlanetsById.Add(Entry.PlanetId, Planet);
		Orbit->Planets.Add(Planet);
	}
}

void AStellarSystemActor::DestroyBodies()
{
#if WITH_EDITOR
	TGuardValue<ITransaction*> SuppressTransaction(GUndo, nullptr);
#endif
	StellarSystemActorPrivate::DestroyRegistry(PlanetsById);
	StellarSystemActorPrivate::DestroyRegistry(OrbitsById);
	StellarSystemActorPrivate::DestroyRegistry(StarsById);
}

APlanet* AStellarSystemActor::FindPlanet(FName PlanetId) const
{
	const TObjectPtr<APlanet>* Planet = PlanetsById.Find(PlanetId);
	return Planet ? Planet->Get() : nullptr;
}

APlanet* AStellarSystemActor::FindPlanetInWorld(const UWorld* World, FName SystemId, FName PlanetId)
{
	for (TActorIterator<AStellarSystemActor> It(World); It; ++It)
	{
		if (It->Definition && It->Definition->GetFName() == SystemId)
		{
			if (APlanet* Planet = It->FindPlanet(PlanetId))
			{
				return Planet;
			}
		}
	}
	return nullptr;
}

FText AStellarSystemActor::FindPlanetDisplayNameInWorld(const UWorld* World, FName SystemId, FName PlanetId)
{
	if (World)
	{
		for (TActorIterator<AStellarSystemActor> It(World); It; ++It)
		{
			if (It->Definition && It->Definition->GetFName() == SystemId)
			{
				const FPlanetDefinition* Entry = It->Definition->Planets.FindByPredicate(
					[PlanetId](const FPlanetDefinition& Planet) { return Planet.PlanetId == PlanetId; });
				if (Entry && !Entry->DisplayName.IsEmpty())
				{
					return Entry->DisplayName;
				}
			}
		}
	}
	return FText::FromName(PlanetId);
}

AStellarOrbitActor* AStellarSystemActor::FindOrbit(FName OrbitId) const
{
	const TObjectPtr<AStellarOrbitActor>* Orbit = OrbitsById.Find(OrbitId);
	return Orbit ? Orbit->Get() : nullptr;
}

AStar* AStellarSystemActor::FindStar(FName StarId) const
{
	const TObjectPtr<AStar>* Star = StarsById.Find(StarId);
	return Star ? Star->Get() : nullptr;
}

const FPlanetAttributes* AStellarSystemActor::FindPlanetAttributes(FName PlanetId) const
{
	return PlanetAttributes ? PlanetAttributes->FindAttributes(PlanetId) : nullptr;
}

void AStellarSystemActor::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (GetWorld() && GetWorld()->WorldType == EWorldType::Editor)
	{
		RebuildBodies();
	}
}

void AStellarSystemActor::PreInitializeComponents()
{
	Super::PreInitializeComponents();
	// Level load, level streaming and runtime spawns all pass here before any actor of the level begins play.
	if (GetWorld()->IsGameWorld())
	{
		RebuildBodies();
	}
}

void AStellarSystemActor::UnregisterAllComponents(bool bForReregister)
{
	DestroyBodies();
	Super::UnregisterAllComponents(bForReregister);
}

#if WITH_EDITOR
bool AStellarSystemActor::DependsOn(const UObject* Object) const
{
	return StellarReadSet::IsAffectedByAny(Object, ReadObjects);
}

void AStellarSystemActor::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (GetWorld() && GetWorld()->WorldType == EWorldType::Editor &&
		!(Event.ChangeType & EPropertyChangeType::Interactive) &&
		(Event.GetPropertyName() == GET_MEMBER_NAME_CHECKED(AStellarSystemActor, Definition) ||
			Event.GetPropertyName() == GET_MEMBER_NAME_CHECKED(AStellarSystemActor, PlanetAttributes)))
	{
		RebuildBodies();
	}
}

void AStellarSystemActor::PostEditUndo()
{
	Super::PostEditUndo();
	if (!GetWorld() || GetWorld()->WorldType != EWorldType::Editor) return;
	if (IsValid(this))
	{
		RebuildBodies();
	}
	else
	{
		DestroyBodies();
	}
}

void AStellarSystemActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);
	// Orbit lines store world endpoints, and attachment alone cannot apply the rigid-transform rule.
	if (bFinished && GetWorld() && GetWorld()->WorldType == EWorldType::Editor)
	{
		RebuildBodies();
	}
}
#endif
