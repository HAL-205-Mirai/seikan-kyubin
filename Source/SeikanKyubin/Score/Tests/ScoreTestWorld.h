#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Score/ScoreComboRules.h"
#include "Score/SeikanScoreComponent.h"
#include "Score/SeikanScoreTuning.h"
#include "Score/Tests/ScoreTestParams.h"
#include "Ship/SeikanShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/Star.h"

/**
 * The score component spec's shared world setup and helpers. The bare game world and the manual BeginPlay follow the
 * flight plugin's own specs (FlightShipTestWorld.h): the world runs no async physics, so every step's sample is
 * injected through StepForTest.
 */
namespace SeikanScoreTest
{
	/** A bare game world: no game mode and no player controller. The spec destroys it in AfterEach. */
	inline UWorld* CreateWorld()
	{
		return UWorld::CreateWorld(EWorldType::Game, false);
	}

	/**
	 * Initializes the world's actors for play. Without it AActor::ProcessEvent drops a delegate-dispatched UFUNCTION
	 * call, so the component's bound handlers would never run.
	 */
	inline void InitializeActorsForPlay(UWorld* World)
	{
		if (World)
		{
			World->InitializeActorsForPlay(FURL());
		}
	}

	/** Spawns the game ship; nullptr when the world is gone. */
	inline ASeikanShipPawn* SpawnShip(UWorld* World)
	{
		return World ? World->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(), FTransform::Identity) : nullptr;
	}

	/** A transient tuning asset holding the rule numbers the specs run with. */
	inline USeikanScoreTuning* MakeTestTuning(UObject* Outer)
	{
		USeikanScoreTuning* Tuning = NewObject<USeikanScoreTuning>(Outer);
		Tuning->Score = MakeScoreTestParams();
		return Tuning;
	}

	/** One sample of the ship's state, as TickComponent would fill it. */
	inline FSeikanScoreSample MakeSample(const FVector& LocationCm, float SpeedMs = 0.f)
	{
		FSeikanScoreSample Sample;
		Sample.ShipLocationCm = LocationCm;
		Sample.SpeedMs = SpeedMs;
		return Sample;
	}

	/** One physics hit, as the ship's OnContact reports it. */
	inline FFlightContactEvent MakeContact(AActor* Other)
	{
		FFlightContactEvent Contact;
		Contact.OtherActor = Other;
		return Contact;
	}

	inline UStaticMesh* LoadEngineSphere()
	{
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	}

	/** A planet with no orbit at LocationCm: the engine sphere scaled so its body and collision radius are RadiusCm. */
	inline APlanet* SpawnScoreTestPlanet(UWorld* World, const FVector& LocationCm, float RadiusCm)
	{
		UStaticMesh* Sphere = LoadEngineSphere();
		if (!World || !Sphere)
		{
			return nullptr;
		}
		UPlanetVisualDefinition* Visual = NewObject<UPlanetVisualDefinition>(World);
		Visual->Visuals.AddDefaulted_GetRef().Mesh = Sphere;
		Visual->AssignMissingIds();
		const FTransform Where(LocationCm);
		APlanet* Planet = World->SpawnActorDeferred<APlanet>(APlanet::StaticClass(), Where);
		Planet->VisualDefinition = Visual;
		Planet->VisualId = TEXT("visual-0");
		FPlanetSpawnParams Params;
		Params.Scale = RadiusCm / static_cast<float>(Sphere->GetBounds().SphereRadius);
		Planet->InitializeFromSystem(Params);
		Planet->FinishSpawning(Where);
		return Planet;
	}

	/** A star at LocationCm: the engine sphere scaled so its body radius is RadiusCm. */
	inline AStar* SpawnScoreTestStar(UWorld* World, const FVector& LocationCm, float RadiusCm)
	{
		UStaticMesh* Sphere = LoadEngineSphere();
		if (!World || !Sphere)
		{
			return nullptr;
		}
		const FTransform Where(LocationCm);
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Where);
		Star->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(Sphere);
		FStarSpawnParams Params;
		Params.Scale = RadiusCm / static_cast<float>(Sphere->GetBounds().SphereRadius);
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(Where);
		return Star;
	}

	/** A plain actor tagged as a near-miss target; its primitive components are added by the caller. */
	inline AActor* SpawnTaggedActor(UWorld* World, const FVector& LocationCm)
	{
		AActor* Actor = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(LocationCm)) : nullptr;
		if (Actor)
		{
			Actor->Tags.Add(SeikanScoreTags::NearMissTarget);
		}
		return Actor;
	}

	/**
	 * A tagged actor with one sphere mesh on a child component: the mesh's bounds origin sits OffsetCm from the
	 * actor's pivot, which is what the near-miss check must measure from.
	 */
	inline AActor* SpawnTaggedSphere(UWorld* World, const FVector& ActorLocationCm, const FVector& OffsetCm,
		float& OutBoundsRadiusCm)
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		AActor* Actor = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(ActorLocationCm)) : nullptr;
		if (!Actor || !Sphere)
		{
			return nullptr;
		}
		Actor->Tags.Add(SeikanScoreTags::NearMissTarget);

		USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("Root"));
		Actor->SetRootComponent(Root);
		Root->RegisterComponent();

		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Actor, TEXT("NearMissSphere"));
		Mesh->SetStaticMesh(Sphere);
		Mesh->SetupAttachment(Root);
		Mesh->SetRelativeLocation(OffsetCm);
		Mesh->RegisterComponent();

		OutBoundsRadiusCm = Mesh->Bounds.SphereRadius;
		return Actor;
	}

	/** One more sphere mesh on an actor from SpawnTaggedSphere, scaled so a test can choose which one is the largest. */
	inline UStaticMeshComponent* AddTaggedSphereMesh(AActor* Actor, const FVector& OffsetCm, float Scale)
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (!Actor || !Sphere || !Actor->GetRootComponent())
		{
			return nullptr;
		}
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Actor);
		Mesh->SetStaticMesh(Sphere);
		Mesh->SetupAttachment(Actor->GetRootComponent());
		Mesh->SetRelativeLocation(OffsetCm);
		Mesh->SetRelativeScale3D(FVector(Scale));
		Mesh->RegisterComponent();
		return Mesh;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
