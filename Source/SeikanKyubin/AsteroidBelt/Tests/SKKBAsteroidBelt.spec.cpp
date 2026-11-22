#include "Misc/AutomationTest.h"

#include "AsteroidBelt/AsteroidBeltLayout.h"
#include "AsteroidBelt/SKKBAsteroid.h"
#include "AsteroidBelt/SKKBAsteroidBelt.h"
#include "AsteroidBelt/Tests/SKKBAsteroidBeginPlayProbe.h"
#include "Breakable/SKKBBreakableComponent.h"
#include "Breakable/SKKBBreakerComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "NiagaraComponent.h"
#include "NiagaraTypes.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Star.h"
#include "Stellar/StellarOrbitActor.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBAsteroidBeltSpec, "SKKB.AsteroidBelt.Actor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/**
	 * A belt whose every input a behaviour test sets itself, none of them the start values: a small, deterministic ring.
	 * Only `pins the belt actor start values` reads the start values.
	 */
	ASKKBAsteroidBelt* SpawnTestBelt(const FVector& Location = FVector::ZeroVector,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (!World)
		{
			return nullptr;
		}
		ASKKBAsteroidBelt* Belt = World->SpawnActor<ASKKBAsteroidBelt>(Location, Rotation);
		if (!Belt)
		{
			return nullptr;
		}
		FSKKBRockSize Size;
		Size.RadiusCm = 100.f;
		Size.Weight = 1.f;
		Belt->Count = 10;
		Belt->Seed = 4242;
		Belt->InnerRadiusCm = 4000.f;
		Belt->OuterRadiusCm = 6000.f;
		Belt->HalfHeightCm = 600.f;
		Belt->BoxExtentCm = FVector(3000.0, 3000.0, 600.0);
		Belt->SphereInnerRadiusCm = 1000.f;
		Belt->SphereOuterRadiusCm = 3000.f;
		Belt->Sizes = { Size };
		Belt->DenseArcCount = 1;
		Belt->DenseArcRocks = 2;
		Belt->DenseArcSpacingCm = 400.f;
		Belt->ClearanceCm = 0.f;
		Belt->MaxPlacementTries = 200;
		Belt->OrbitPeriodS = 120.f;
		Belt->SpinRadSRange = FFloatInterval(0.5f, 1.f);
		Belt->PlayerStartClearanceCm = 500.f;
		Belt->MaxDrawDistanceCm = 40000.f;
		return Belt;
	}

	/** True when every rock's mesh faces `FrameRotation × its generated rotation`: the frame applied once, not twice. */
	bool RocksFaceFrame(const ASKKBAsteroidBelt& Belt, const TArray<FSKKBBeltRock>& Generated) const
	{
		const TArray<TObjectPtr<ASKKBAsteroid>>& Rocks = Belt.GetRocks();
		if (Rocks.IsEmpty() || Rocks.Num() != Generated.Num())
		{
			return false;
		}
		const FQuat FrameRotation = Belt.GetBeltFrame().GetRotation();
		for (int32 Index = 0; Index < Rocks.Num(); ++Index)
		{
			if (!Rocks[Index] || !Rocks[Index]->Mesh
				|| Rocks[Index]->Mesh->GetComponentQuat().AngularDistance(FrameRotation * Generated[Index].Rotation) > 1e-3)
			{
				return false;
			}
		}
		return true;
	}

	/** The home system's definition asset, spawned deferred so its bodies build before the belt sees it. */
	AStellarSystemActor* SpawnHomeSystem(const FVector& Location)
	{
		UStellarSystemDefinition* Definition =
			LoadObject<UStellarSystemDefinition>(nullptr, TEXT("/Game/Stellar/DA_StellarSystem_Home.DA_StellarSystem_Home"));
		if (!World || !Definition)
		{
			return nullptr;
		}
		const FTransform Where(Location);
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Where);
		if (!System)
		{
			return nullptr;
		}
		System->Definition = Definition;
		System->FinishSpawning(Where);
		return System;
	}

	/** The one star the system spawned, by its owner; null when the system has none. */
	AStar* FindSystemStar(const AStellarSystemActor* System) const
	{
		if (!World || !System)
		{
			return nullptr;
		}
		for (TActorIterator<AStar> It(World); It; ++It)
		{
			if (It->GetOwner() == System)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** A star of RadiusCm that circles the Z axis through SystemCentre at 10 deg/s, the cargo field spec's helper. */
	AStar* SpawnOrbitingStar(const FVector& Location, float RadiusCm, const FVector& SystemCentre)
	{
		UStaticMesh* Sphere = SKKBScoreTest::LoadEngineSphere();
		if (!World || !Sphere)
		{
			return nullptr;
		}
		const FTransform Where(Location);
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), Where);
		if (!Star)
		{
			return nullptr;
		}
		Star->FindComponentByClass<UStaticMeshComponent>()->SetStaticMesh(Sphere);
		FStarSpawnParams Params;
		Params.Scale = RadiusCm / static_cast<float>(Sphere->GetBounds().SphereRadius);
		Params.Motion.OrbitalSpeedDegS = 10.f;
		Params.SystemTransform = FTransform(SystemCentre);
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(Where);
		return Star;
	}

	/** Where Rock sits in the belt's own frame. */
	FVector LocalOf(const ASKKBAsteroidBelt& Belt, const ASKKBAsteroid& Rock) const
	{
		return Belt.GetActorTransform().InverseTransformPosition(Rock.GetActorLocation());
	}

	/** The rock's spheres whose world position is not on the frame: an empty array means every rock matches. */
	TArray<int32> RocksOffFrame(const ASKKBAsteroidBelt& Belt, const TArray<FSKKBBeltRock>& Generated) const
	{
		TArray<int32> Off;
		const FTransform Frame = Belt.GetBeltFrame();
		const TArray<TObjectPtr<ASKKBAsteroid>>& Rocks = Belt.GetRocks();
		for (int32 Index = 0; Index < Rocks.Num() && Index < Generated.Num(); ++Index)
		{
			if (!Rocks[Index] || !Rocks[Index]->GetActorLocation().Equals(Frame.TransformPosition(Generated[Index].LocalCm), 1.0))
			{
				Off.Add(Index);
			}
		}
		return Off;
	}

	/** A ship begun play, the player's when bPossess is set. */
	ASKKBShipPawn* SpawnShip(const bool bPossess)
	{
		ASKKBShipPawn* Ship = SKKBScoreTest::SpawnShip(World);
		if (!Ship)
		{
			return nullptr;
		}
		if (bPossess)
		{
			ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
			if (!Controller)
			{
				return nullptr;
			}
			Controller->Possess(Ship);
		}
		Ship->DispatchBeginPlay();
		return Ship;
	}

	/** Breaks every breakable of the first Num rocks; false when a rock has none. */
	bool BreakRocks(ASKKBAsteroidBelt* Belt, const int32 Num)
	{
		const TArray<TObjectPtr<ASKKBAsteroid>>& Rocks = Belt->GetRocks();
		if (Rocks.Num() < Num)
		{
			return false;
		}
		for (int32 Index = 0; Index < Num; ++Index)
		{
			if (!Rocks[Index] || !Rocks[Index]->Breakable)
			{
				return false;
			}
			Rocks[Index]->Breakable->Break(FSKKBBreakContext());
		}
		return true;
	}

	/** True when the first Num rocks are all broken, or all whole when bBroken is false. */
	bool RocksAre(const ASKKBAsteroidBelt* Belt, const int32 Num, const bool bBroken)
	{
		const TArray<TObjectPtr<ASKKBAsteroid>>& Rocks = Belt->GetRocks();
		if (Rocks.Num() < Num)
		{
			return false;
		}
		for (int32 Index = 0; Index < Num; ++Index)
		{
			if (!Rocks[Index] || !Rocks[Index]->Breakable || Rocks[Index]->Breakable->IsBroken() != bBroken)
			{
				return false;
			}
		}
		return true;
	}

END_DEFINE_SPEC(FSKKBAsteroidBeltSpec)

void FSKKBAsteroidBeltSpec::Define()
{
	BeforeEach([this]()
	{
		World = SKKBScoreTest::CreateWorld();
		if (TestNotNull(TEXT("test world"), World))
		{
			SKKBScoreTest::InitializeActorsForPlay(World);
		}
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("pins the belt actor start values", [this]()
	{
		ASKKBAsteroidBelt* Belt = World->SpawnActor<ASKKBAsteroidBelt>();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		// The layout fields are the layout's start values; only the actor's own numbers are written here.
		const FSKKBBeltLayoutParams Defaults = MakeDefaultBeltParams();
		TestEqual(TEXT("Shape"), Belt->Shape, Defaults.Shape);
		TestEqual(TEXT("InnerRadiusCm"), Belt->InnerRadiusCm, Defaults.InnerRadiusCm);
		TestEqual(TEXT("OuterRadiusCm"), Belt->OuterRadiusCm, Defaults.OuterRadiusCm);
		TestEqual(TEXT("HalfHeightCm"), Belt->HalfHeightCm, Defaults.HalfHeightCm);
		TestTrue(TEXT("BoxExtentCm"), Belt->BoxExtentCm.Equals(Defaults.BoxExtentCm, 0.0));
		TestEqual(TEXT("SphereInnerRadiusCm"), Belt->SphereInnerRadiusCm, Defaults.SphereInnerRadiusCm);
		TestEqual(TEXT("SphereOuterRadiusCm"), Belt->SphereOuterRadiusCm, Defaults.SphereOuterRadiusCm);
		TestEqual(TEXT("Count"), Belt->Count, Defaults.Count);
		TestEqual(TEXT("Seed"), Belt->Seed, Defaults.Seed);
		if (TestEqual(TEXT("Sizes.Num()"), Belt->Sizes.Num(), Defaults.Sizes.Num()))
		{
			for (int32 Index = 0; Index < Defaults.Sizes.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("Sizes[%d].RadiusCm"), Index), Belt->Sizes[Index].RadiusCm,
					Defaults.Sizes[Index].RadiusCm);
				TestEqual(*FString::Printf(TEXT("Sizes[%d].Weight"), Index), Belt->Sizes[Index].Weight,
					Defaults.Sizes[Index].Weight);
			}
		}
		TestEqual(TEXT("DenseArcCount"), Belt->DenseArcCount, Defaults.DenseArcCount);
		TestEqual(TEXT("DenseArcRocks"), Belt->DenseArcRocks, Defaults.DenseArcRocks);
		TestEqual(TEXT("DenseArcSpacingCm"), Belt->DenseArcSpacingCm, Defaults.DenseArcSpacingCm);
		TestEqual(TEXT("ClearanceCm"), Belt->ClearanceCm, Defaults.ClearanceCm);
		TestEqual(TEXT("MaxPlacementTries"), Belt->MaxPlacementTries, Defaults.MaxPlacementTries);

		TestEqual(TEXT("OrbitPeriodS"), Belt->OrbitPeriodS, 600.f);
		TestEqual(TEXT("SpinRadSRange.Min"), Belt->SpinRadSRange.Min, 0.1f);
		TestEqual(TEXT("SpinRadSRange.Max"), Belt->SpinRadSRange.Max, 0.6f);
		TestEqual(TEXT("PlayerStartClearanceCm"), Belt->PlayerStartClearanceCm, 1000.f);
		TestEqual(TEXT("MaxDrawDistanceCm"), Belt->MaxDrawDistanceCm, 0.f);
		if (TestEqual(TEXT("three default looks"), Belt->Looks.Num(), 3))
		{
			const FLinearColor Colours[] = { FLinearColor(0.3072f, 0.2360f, 0.1942f),
				FLinearColor(0.2285f, 0.1787f, 0.1563f), FLinearColor(0.1122f, 0.1146f, 0.1366f) };
			const TCHAR* Names[] = { TEXT("SM_SKKBAsteroidSmall"), TEXT("SM_SKKBAsteroidMedium"), TEXT("SM_SKKBAsteroidLarge") };
			for (int32 Index = 0; Index < 3; ++Index)
			{
				if (TestNotNull(TEXT("default mesh"), Belt->Looks[Index].Mesh.Get()))
					TestEqual(TEXT("default mesh name"), Belt->Looks[Index].Mesh->GetName(), FString(Names[Index]));
				TestTrue(TEXT("imported colour"), Belt->Looks[Index].BurstColor.Equals(Colours[Index], 0.0001f));
			}
		}
		TestTrue(TEXT("AsteroidClass is ASKKBAsteroid"), Belt->AsteroidClass == ASKKBAsteroid::StaticClass());
		TestTrue(TEXT("no rocks before play"), Belt->GetRocks().IsEmpty());
	});

	It("keeps a turning ring clear of a start at the same orbital radius", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt)) return;
		Belt->Count = 1;
		Belt->DenseArcCount = 0;
		Belt->InnerRadiusCm = Belt->OuterRadiusCm = 5000.f;
		Belt->HalfHeightCm = 0.f;
		Belt->OrbitPeriodS = 0.f;
		const TArray<FSKKBBeltRock> Initial = Belt->GenerateRocks();
		if (!TestEqual(TEXT("initial placement"), Initial.Num(), 1)) return;
		APlayerStart* Start = World->SpawnActor<APlayerStart>(-Initial[0].LocalCm, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("start"), Start)) return;
		TestEqual(TEXT("static ring keeps the opposite rock"), Belt->GenerateRocks().Num(), 1);
		Belt->OrbitPeriodS = 120.f;
		AddExpectedMessage(TEXT("rocks found no free point"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		TestEqual(TEXT("turning ring excludes that orbit"), Belt->GenerateRocks().Num(), 0);
	});

	It("uses a sphere for missing looks in play", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt)) return;
		Belt->Looks.Empty();
		AddExpectedMessage(TEXT("missing rock mesh"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Belt->DispatchBeginPlay();
		if (!TestTrue(TEXT("rocks placed"), !Belt->GetRocks().IsEmpty())) return;
		for (const ASKKBAsteroid* Rock : Belt->GetRocks())
		{
			TestNotNull(TEXT("missing look has visible mesh"), Rock->Mesh->GetStaticMesh().Get());
		}
	});

	It("does not build previews in a game world", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt)) return;
		Belt->RefreshPreview();
		TestTrue(TEXT("no game-world preview components"), Belt->GetPreviews().IsEmpty());
	});

	It("initializes runtime rock subclasses before BeginPlay", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt(FVector(2000, 0, 0));
		if (!TestNotNull(TEXT("belt"), Belt)) return;
		Belt->Count = 1;
		Belt->AsteroidClass = ASKKBAsteroidBeginPlayProbe::StaticClass();
		const TArray<FSKKBBeltRock> Generated = Belt->GenerateRocks();
		if (!TestEqual(TEXT("one generated rock"), Generated.Num(), 1)) return;
		World->BeginPlay();
		Belt->DispatchBeginPlay();
		if (!TestEqual(TEXT("one spawned rock"), Belt->GetRocks().Num(), 1)) return;
		const ASKKBAsteroidBeginPlayProbe* Rock = Cast<ASKKBAsteroidBeginPlayProbe>(Belt->GetRocks()[0]);
		if (!TestNotNull(TEXT("probe"), Rock)) return;
		TestEqual(TEXT("radius at BeginPlay"), Rock->RadiusAtBegin, Generated[0].RadiusCm);
		TestNotNull(TEXT("mesh at BeginPlay"), Rock->MeshAtBegin.Get());
		TestTrue(TEXT("position at BeginPlay"), Rock->LocationAtBegin.Equals(Rock->GetActorLocation(), 0.1));
	});

	It("moves its reset binding with possession", [this]()
	{
		ASKKBShipPawn* A = SpawnShip(true);
		ASKKBShipPawn* B = SpawnShip(false);
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("ship A"), A) || !TestNotNull(TEXT("ship B"), B) || !TestNotNull(TEXT("belt"), Belt)) return;
		ASKKBPlayerController* Controller = Cast<ASKKBPlayerController>(A->GetController());
		if (!TestNotNull(TEXT("controller"), Controller)) return;
		Belt->DispatchBeginPlay();
		if (!TestTrue(TEXT("rock breaks"), BreakRocks(Belt, 1))) return;
		Controller->Possess(B);
		Belt->Tick(0.f);
		A->OnReset.Broadcast();
		TestTrue(TEXT("old ship no longer restores"), RocksAre(Belt, 1, true));
		B->OnReset.Broadcast();
		TestTrue(TEXT("new ship restores"), RocksAre(Belt, 1, false));
		BreakRocks(Belt, 1);
		Controller->UnPossess();
		Belt->Tick(0.f);
		B->OnReset.Broadcast();
		TestTrue(TEXT("unpossessed ship no longer restores"), RocksAre(Belt, 1, true));
		Controller->Possess(A);
		Belt->Tick(0.f);
		A->OnReset.Broadcast();
		TestTrue(TEXT("return to first ship restores"), RocksAre(Belt, 1, false));
	});

	It("ticks after the selected centre star", [this]()
	{
		AStellarSystemActor* System = SpawnHomeSystem(FVector(100000, 0, 0));
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		AStar* Star = FindSystemStar(System);
		if (!TestNotNull(TEXT("system"), System) || !TestNotNull(TEXT("belt"), Belt)
			|| !TestNotNull(TEXT("star"), Star)) return;
		Belt->Count = 0;
		Belt->StellarSystem = System;
		Belt->DispatchBeginPlay();
		TestTrue(TEXT("star tick is a prerequisite"), Belt->PrimaryActorTick.GetPrerequisites().ContainsByPredicate(
			[Star](const FTickPrerequisite& Prerequisite) { return Prerequisite.Get() == &Star->PrimaryActorTick; }));
	});

	It("covers the midpoint of a sampled box obstacle path", [this]()
	{
		const double Mid = UE_PI / 64.0;
		const FVector Centre(-1000.0 * FMath::Cos(Mid), -1000.0 * FMath::Sin(Mid), 70.0);
		AStar* Star = SpawnOrbitingStar(Centre + FVector(1000, 0, 0), 1.f, Centre);
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("star"), Star) || !TestNotNull(TEXT("belt"), Belt)) return;
		Belt->Shape = ESKKBBeltShape::Box;
		Belt->BoxExtentCm = FVector::ZeroVector;
		Belt->Count = 1;
		Belt->Sizes[0].RadiusCm = 10.f;
		Belt->ClearanceCm = 50.f;
		Belt->MaxPlacementTries = 1;
		AddExpectedMessage(TEXT("rocks found no free point"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		TestEqual(TEXT("midpoint is excluded"), Belt->GenerateRocks().Num(), 0);
	});

	It("charges box path clearance only once", [this]()
	{
		const double Mid = UE_PI / 64.0;
		const FVector Centre(-1000.0 * FMath::Cos(Mid), -1000.0 * FMath::Sin(Mid), 225.0);
		AStar* Star = SpawnOrbitingStar(Centre + FVector(1000, 0, 0), 1.f, Centre);
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("star"), Star) || !TestNotNull(TEXT("belt"), Belt)) return;
		Belt->Shape = ESKKBBeltShape::Box;
		Belt->BoxExtentCm = FVector::ZeroVector;
		Belt->Count = 1;
		Belt->Sizes[0].RadiusCm = 10.f;
		Belt->ClearanceCm = 100.f;
		Belt->MaxPlacementTries = 1;
		TestEqual(TEXT("point outside one clearance and the conservative padding is placed"), Belt->GenerateRocks().Num(), 1);
	});

	It("spawns one tagged breakable asteroid per generated rock", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		// One look, so the spawned rocks carry a mesh and the score's near-miss radius can be checked against the
		// collider on the belt's own rocks too.
		UStaticMesh* Small = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Asteroids/SM_SKKBAsteroidSmall.SM_SKKBAsteroidSmall"));
		if (!TestNotNull(TEXT("SM_SKKBAsteroidSmall (run the asteroid import, #69 Task 7)"), Small))
		{
			return;
		}
		FSKKBRockLook Look;
		Look.Mesh = Small;
		Belt->Looks = { Look };
		const TArray<FSKKBBeltRock> Generated = Belt->GenerateRocks();
		TestTrue(TEXT("preview fixture placed rocks"), !Generated.IsEmpty());
		TestTrue(TEXT("the test belt places rocks"), Generated.Num() > 0);
		Belt->DispatchBeginPlay();

		if (!TestEqual(TEXT("one rock per generated rock"), Belt->GetRocks().Num(), Generated.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Generated.Num(); ++Index)
		{
			ASKKBAsteroid* Rock = Belt->GetRocks()[Index];
			if (!TestNotNull(*FString::Printf(TEXT("rock %d"), Index), Rock))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("rock %d is a near-miss target"), Index),
				Rock->ActorHasTag(SKKBScoreTags::NearMissTarget));
			TestFalse(*FString::Printf(TEXT("rock %d does not tick"), Index), Rock->PrimaryActorTick.bCanEverTick);
			if (!TestNotNull(*FString::Printf(TEXT("rock %d's breakable"), Index), Rock->Breakable.Get()))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("rock %d's breakable collider is its sphere"), Index),
				Rock->Breakable->GetCollider() == Rock->Collider);
			TestEqual(*FString::Printf(TEXT("rock %d's sphere radius"), Index),
				Rock->Collider->GetUnscaledSphereRadius(), Generated[Index].RadiusCm);
			// The mesh's bounds sphere is the collider radius, so the score's near-miss radius is never smaller than
			// the collider the breaker hits.
			TestTrue(*FString::Printf(TEXT("rock %d's mesh bounds sphere is its collider radius"), Index),
				FMath::IsNearlyEqual(Rock->Mesh->Bounds.SphereRadius,
					static_cast<double>(Rock->Collider->GetUnscaledSphereRadius()),
					0.01 * static_cast<double>(Rock->Collider->GetUnscaledSphereRadius())));

			TInlineComponentArray<UPrimitiveComponent*> Primitives;
			Rock->GetComponents(Primitives);
			for (const UPrimitiveComponent* Primitive : Primitives)
			{
				TestFalse(*FString::Printf(TEXT("rock %d's %s generates no overlap events"), Index,
					*Primitive->GetName()), Primitive->GetGenerateOverlapEvents());
			}
		}
	});

	It("sizes and centres the mesh on the rock", [this]()
	{
		UStaticMesh* Small = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Asteroids/SM_SKKBAsteroidSmall.SM_SKKBAsteroidSmall"));
		if (!TestNotNull(TEXT("SM_SKKBAsteroidSmall (run the asteroid import, #69 Task 7)"), Small))
		{
			return;
		}
		// The meshes' pivots are at their bottoms: the bounds origin sits above the actor's pivot.
		TestTrue(TEXT("the mesh's pivot is at its bottom"), Small->GetBounds().Origin.Size() > 10.0);

		ASKKBAsteroid* Rock = World->SpawnActor<ASKKBAsteroid>(FVector(1000.0, 2000.0, 3000.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("rock"), Rock))
		{
			return;
		}
		Rock->DispatchBeginPlay();
		FSKKBRockLook Look;
		Look.Mesh = Small;
		Rock->SetRock(Look, 300.f, FQuat::Identity, FVector::UpVector, 1.f);

		TestTrue(*FString::Printf(TEXT("the mesh's world sphere is the rock's radius (%f)"),
			Rock->Mesh->Bounds.SphereRadius), FMath::IsNearlyEqual(Rock->Mesh->Bounds.SphereRadius, 300.f, 3.f));
		TestEqual(TEXT("the mesh's bounds sphere is the collider radius"),
			Rock->Mesh->Bounds.SphereRadius, static_cast<double>(Rock->Collider->GetUnscaledSphereRadius()), 3.0);
		TestTrue(TEXT("the mesh's bounds origin is the actor's location"),
			Rock->Mesh->Bounds.Origin.Equals(Rock->GetActorLocation(), 1.0));

		Rock->AdvanceSpin(1.0f);
		TestTrue(*FString::Printf(TEXT("the spin keeps the mesh's radius (%f)"),
			Rock->Mesh->Bounds.SphereRadius), FMath::IsNearlyEqual(Rock->Mesh->Bounds.SphereRadius, 300.f, 3.f));
		TestEqual(TEXT("the spin keeps the mesh's bounds sphere on the collider radius"),
			Rock->Mesh->Bounds.SphereRadius, static_cast<double>(Rock->Collider->GetUnscaledSphereRadius()), 3.0);
		TestTrue(TEXT("the spin keeps the mesh centred"),
			Rock->Mesh->Bounds.Origin.Equals(Rock->GetActorLocation(), 1.0));
	});

	It("breaks at once without shrinking", [this]()
	{
		ASKKBAsteroid* Rock = World ? World->SpawnActor<ASKKBAsteroid>() : nullptr;
		if (!TestNotNull(TEXT("rock"), Rock) || !TestNotNull(TEXT("breakable"), Rock->Breakable.Get()))
		{
			return;
		}
		TestEqual(TEXT("asteroid fade seconds"), Rock->Breakable->FadeSeconds, 0.f);
		Rock->Breakable->SetBurstSetupOnlyForTest(true);
		Rock->SetRock(FSKKBRockLook(), 250.f, FQuat::Identity, FVector::UpVector, 0.f);
		Rock->DispatchBeginPlay();
		const FVector InitialScale = Rock->GetActorScale3D();
		if (!TestTrue(TEXT("the break"), Rock->Breakable->Break(FSKKBBreakContext())))
		{
			return;
		}
		TestTrue(TEXT("hidden in the same frame"), Rock->IsHidden());
		TestTrue(TEXT("root scale unchanged"), Rock->GetActorScale3D().Equals(InitialScale));
		UNiagaraComponent* Burst = Rock->Breakable->GetLastBurst();
		if (TestNotNull(TEXT("burst"), Burst))
		{
			const uint8* Data = Burst->GetOverrideParameters().GetParameterData(
				FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.RockRadius")));
			if (TestNotNull(TEXT("rock radius override"), Data))
			{
				TestEqual(TEXT("burst retains the rock radius"), *reinterpret_cast<const float*>(Data), 250.f, 1e-3f);
			}
			Burst->DestroyComponent();
		}
	});

	It("passes the look's burst colour to the breakable", [this]()
	{
		ASKKBAsteroid* Rock = World ? World->SpawnActor<ASKKBAsteroid>(FVector(1000.0, 2000.0, 3000.0),
			FRotator::ZeroRotator) : nullptr;
		if (!TestNotNull(TEXT("rock"), Rock) || !TestNotNull(TEXT("the rock's breakable"), Rock->Breakable.Get()))
		{
			return;
		}
		FSKKBRockLook Look;
		const FLinearColor BurstColor(0.1f, 0.25f, 0.6f, 1.f);
		Look.BurstColor = BurstColor;
		Rock->SetRock(Look, 300.f, FQuat::Identity, FVector::UpVector, 1.f);
		TestTrue(TEXT("the breakable's burst colour is the look's"),
			Rock->Breakable->BurstColor.Equals(BurstColor, UE_KINDA_SMALL_NUMBER));
	});

	It("places the rocks on the frame from the first frame", [this]()
	{
		AStellarSystemActor* System = SpawnHomeSystem(FVector(5000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("home system"), System))
		{
			return;
		}
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->StellarSystem = System;
		const TArray<FSKKBBeltRock> Generated = Belt->GenerateRocks();
		TestTrue(TEXT("the belt places rocks"), Generated.Num() > 0);
		Belt->DispatchBeginPlay();

		if (!TestEqual(TEXT("rock count"), Belt->GetRocks().Num(), Generated.Num()))
		{
			return;
		}
		TestTrue(TEXT("every rock sits on the frame after BeginPlay"), RocksOffFrame(*Belt, Generated).IsEmpty());
		Belt->Tick(1.0f);
		TestTrue(TEXT("every rock sits on the frame after one tick"), RocksOffFrame(*Belt, Generated).IsEmpty());
	});

	It("falls back to the system actor for an unknown star", [this]()
	{
		AStellarSystemActor* System = SpawnHomeSystem(FVector(5000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("home system"), System))
		{
			return;
		}
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->StellarSystem = System;
		Belt->StarId = TEXT("no-such-star");
		Belt->DispatchBeginPlay();
		TestTrue(TEXT("the frame sits on the system actor"),
			Belt->GetBeltFrame().GetLocation().Equals(System->GetActorLocation(), 1e-3));
	});

	It("centres on the star, not the system actor", [this]()
	{
		AStellarSystemActor* System = SpawnHomeSystem(FVector(5000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("home system"), System))
		{
			return;
		}
		AStar* Star = FindSystemStar(System);
		if (!TestNotNull(TEXT("the system's star"), Star))
		{
			return;
		}
		// Off the system actor's origin, so "on the star" and "on the system actor" are different answers.
		const FVector StarLocation = System->GetActorLocation() + FVector(4000.0, 3000.0, 0.0);
		Star->SetActorLocation(StarLocation);

		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->StellarSystem = System;
		Belt->DispatchBeginPlay();
		TestTrue(TEXT("the frame sits on the star"), Belt->GetBeltFrame().GetLocation().Equals(StarLocation, 1.0));
		TestFalse(TEXT("the frame is not on the system actor"),
			Belt->GetBeltFrame().GetLocation().Equals(System->GetActorLocation(), 1.0));
	});

	It("keeps the frame off the star's spin", [this]()
	{
		AStellarSystemActor* System = SpawnHomeSystem(FVector(5000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("home system"), System))
		{
			return;
		}
		AStar* Star = FindSystemStar(System);
		if (!TestNotNull(TEXT("the system's star"), Star))
		{
			return;
		}
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->StellarSystem = System;
		Belt->DispatchBeginPlay();

		const FQuat Before = Belt->GetBeltFrame().GetRotation();
		Star->SetActorRotation(FRotator(0.0, 90.0, 0.0));
		TestTrue(TEXT("the frame keeps its rotation"), Belt->GetBeltFrame().GetRotation().Equals(Before, 1e-6));
		TestTrue(TEXT("the frame's rotation is the system actor's"),
			Belt->GetBeltFrame().GetRotation().Equals(System->GetActorQuat(), 1e-6));
	});

	It("turns a quarter in a quarter period", [this]()
	{
		ASKKBAsteroidBelt* Turning = SpawnTestBelt();
		ASKKBAsteroidBelt* Still = SpawnTestBelt();
		if (!TestNotNull(TEXT("turning belt"), Turning) || !TestNotNull(TEXT("still belt"), Still))
		{
			return;
		}
		Turning->OrbitPeriodS = 600.f;
		Still->OrbitPeriodS = 0.f;
		const TArray<FSKKBBeltRock> Generated = Turning->GenerateRocks();
		TestTrue(TEXT("the belt places rocks"), Generated.Num() > 0);
		Turning->DispatchBeginPlay();
		Still->DispatchBeginPlay();

		const FVector FramePointCm(5000.0, 0.0, 0.0);
		const FVector Centre = Turning->GetActorLocation();
		for (int32 Tick = 0; Tick < 150; ++Tick)
		{
			Turning->Tick(1.0f);
			Still->Tick(1.0f);
		}
		TestTrue(TEXT("a local +X point sits on +Y after a quarter period"),
			Turning->GetBeltFrame().TransformPosition(FramePointCm).Equals(Centre + FVector(0.0, 5000.0, 0.0), 1.0));
		TestTrue(TEXT("every rock turned with the frame"), RocksOffFrame(*Turning, Generated).IsEmpty());
		TestTrue(TEXT("an orbit period of 0 keeps the belt still"),
			Still->GetBeltFrame().TransformPosition(FramePointCm).Equals(Centre + FramePointCm, 1.0));
	});

	It("turns a sphere the same way as a ring", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->Shape = ESKKBBeltShape::Sphere;
		Belt->OrbitPeriodS = 600.f;
		Belt->DispatchBeginPlay();
		const FVector Centre = Belt->GetActorLocation();
		const FVector FramePointCm(0.0, 2000.0, 0.0);
		for (int32 Tick = 0; Tick < 150; ++Tick)
		{
			Belt->Tick(1.0f);
		}
		TestTrue(TEXT("a local +Y point sits on -X after a quarter period"),
			Belt->GetBeltFrame().TransformPosition(FramePointCm).Equals(Centre + FVector(-2000.0, 0.0, 0.0), 1.0));
	});

	It("keeps a box on its own transform", [this]()
	{
		AStellarSystemActor* System = SpawnHomeSystem(FVector(10000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("home system"), System))
		{
			return;
		}
		ASKKBAsteroidBelt* Belt = SpawnTestBelt(FVector(1000.0, 0.0, 0.0), FRotator(0.0, 30.0, 0.0));
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->Shape = ESKKBBeltShape::Box;
		Belt->StellarSystem = System;
		const TArray<FSKKBBeltRock> Generated = Belt->GenerateRocks();
		TestTrue(TEXT("the box places rocks"), Generated.Num() > 0);
		Belt->DispatchBeginPlay();

		if (!TestEqual(TEXT("rock count"), Belt->GetRocks().Num(), Generated.Num()))
		{
			return;
		}
		const FTransform Before = Belt->GetActorTransform();
		TArray<FVector> BeforeLocations;
		for (const TObjectPtr<ASKKBAsteroid>& Rock : Belt->GetRocks())
		{
			BeforeLocations.Add(Rock ? Rock->GetActorLocation() : FVector::ZeroVector);
		}
		for (int32 Tick = 0; Tick < 10; ++Tick)
		{
			Belt->Tick(1.0f);
		}
		TestTrue(TEXT("the belt did not move"), Belt->GetActorTransform().Equals(Before, 1e-3));
		for (int32 Index = 0; Index < Belt->GetRocks().Num(); ++Index)
		{
			const ASKKBAsteroid* Rock = Belt->GetRocks()[Index];
			TestTrue(*FString::Printf(TEXT("rock %d did not move"), Index),
				Rock && Rock->GetActorLocation().Equals(BeforeLocations[Index], 1e-3));
			const FVector LocalCm = Rock ? LocalOf(*Belt, *Rock) : FVector::ZeroVector;
			const FVector Extent = Belt->BoxExtentCm;
			TestTrue(*FString::Printf(TEXT("rock %d stays in the box"), Index),
				FMath::Abs(LocalCm.X) <= Extent.X + 0.01 && FMath::Abs(LocalCm.Y) <= Extent.Y + 0.01
				&& FMath::Abs(LocalCm.Z) <= Extent.Z + 0.01);
		}
	});

	It("applies the frame rotation to the rocks once", [this]()
	{
		// The box's own 30 degrees of yaw are its frame.
		ASKKBAsteroidBelt* Box = SpawnTestBelt(FVector(1000.0, 0.0, 0.0), FRotator(0.0, 30.0, 0.0));
		if (!TestNotNull(TEXT("box belt"), Box))
		{
			return;
		}
		Box->Shape = ESKKBBeltShape::Box;
		const TArray<FSKKBBeltRock> BoxRocks = Box->GenerateRocks();
		Box->DispatchBeginPlay();
		TestTrue(TEXT("the box's rocks face the frame once"), RocksFaceFrame(*Box, BoxRocks));

		// A ring whose frame is the system actor, turned 30 degrees.
		AStellarSystemActor* System = SpawnHomeSystem(FVector(0.0, 40000.0, 0.0));
		if (!TestNotNull(TEXT("home system"), System))
		{
			return;
		}
		System->SetActorRotation(FRotator(0.0, 30.0, 0.0));
		ASKKBAsteroidBelt* Ring = SpawnTestBelt();
		if (!TestNotNull(TEXT("ring belt"), Ring))
		{
			return;
		}
		Ring->StellarSystem = System;
		const TArray<FSKKBBeltRock> RingRocks = Ring->GenerateRocks();
		Ring->DispatchBeginPlay();
		TestTrue(TEXT("the ring's rocks face the frame once"), RocksFaceFrame(*Ring, RingRocks));
	});

	It("moves the rocks before the breaker sweeps", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		ASKKBShipPawn* Ship = SpawnShip(false);
		if (!TestNotNull(TEXT("belt"), Belt) || !TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		TestTrue(TEXT("the belt moves and spins rocks in TG_PrePhysics"),
			Belt->PrimaryActorTick.TickGroup == TG_PrePhysics);
		const USKKBBreakerComponent* Breaker = Ship->GetBreaker();
		if (!TestNotNull(TEXT("the ship's breaker"), Breaker))
		{
			return;
		}
		TestTrue(TEXT("the breaker sweeps after physics in TG_PostPhysics"),
			Breaker->PrimaryComponentTick.TickGroup == TG_PostPhysics);
	});

	It("keeps rocks off a planet's swept orbit", [this]()
	{
		const FVector Centre(0.0, 0.0, 0.0);
		const double PathRadiusCm = 5000.0;
		const float BodyRadiusCm = 500.f;
		AStar* Orbiting = SpawnOrbitingStar(Centre + FVector(PathRadiusCm, 0.0, 0.0), BodyRadiusCm, Centre);
		if (!TestNotNull(TEXT("the orbiting star"), Orbiting))
		{
			return;
		}
		const double RockRadiusCm = 100.0;
		const double BandLowCm = PathRadiusCm - BodyRadiusCm - RockRadiusCm;
		const double BandHighCm = PathRadiusCm + BodyRadiusCm + RockRadiusCm;

		ASKKBAsteroidBelt* Ring = SpawnTestBelt(Centre);
		if (!TestNotNull(TEXT("ring belt"), Ring))
		{
			return;
		}
		Ring->DispatchBeginPlay();
		TestTrue(TEXT("the ring places rocks"), Ring->GetRocks().Num() > 0);
		for (const TObjectPtr<ASKKBAsteroid>& Rock : Ring->GetRocks())
		{
			if (!Rock)
			{
				continue;
			}
			const double DistanceCm = LocalOf(*Ring, *Rock).Size();
			TestTrue(*FString::Printf(TEXT("ring rock at %f cm is off the swept band"), DistanceCm),
				DistanceCm < BandLowCm || DistanceCm > BandHighCm);
		}

		ASKKBAsteroidBelt* Box = SpawnTestBelt(Centre);
		if (!TestNotNull(TEXT("box belt"), Box))
		{
			return;
		}
		Box->Shape = ESKKBBeltShape::Box;
		Box->BoxExtentCm = FVector(6000.0, 6000.0, 1500.0);
		Box->DispatchBeginPlay();
		TestTrue(TEXT("the box places rocks"), Box->GetRocks().Num() > 0);
		for (const TObjectPtr<ASKKBAsteroid>& Rock : Box->GetRocks())
		{
			if (!Rock)
			{
				continue;
			}
			const FVector LocalCm = LocalOf(*Box, *Rock);
			for (int32 Sample = 0; Sample < 64; ++Sample)
			{
				const FVector SampleWorld = Orbiting->GetOrbitPosition(360.f * Sample / 64.f);
				const FVector SampleLocal = Box->GetActorTransform().InverseTransformPosition(SampleWorld);
				TestTrue(*FString::Printf(TEXT("box rock at %s is off path sample %d"), *LocalCm.ToString(), Sample),
					FVector::Dist(LocalCm, SampleLocal) >= RockRadiusCm + BodyRadiusCm);
			}
		}
	});

	It("restores every rock on the player ship's reset", [this]()
	{
		ASKKBShipPawn* Ship = SpawnShip(true);
		if (!TestNotNull(TEXT("the player's ship"), Ship))
		{
			return;
		}
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->DispatchBeginPlay();
		if (!TestTrue(TEXT("two rocks broke"), BreakRocks(Belt, 2)))
		{
			return;
		}
		Ship->ResetTo(Ship->GetActorTransform());
		TestTrue(TEXT("both rocks came back"), RocksAre(Belt, 2, false));
	});

	It("binds the player ship that appears after the belt begins", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->DispatchBeginPlay();
		ASKKBShipPawn* Ship = SpawnShip(true);
		if (!TestNotNull(TEXT("the player's ship"), Ship))
		{
			return;
		}
		Belt->Tick(1.0f);
		if (!TestTrue(TEXT("two rocks broke"), BreakRocks(Belt, 2)))
		{
			return;
		}
		Ship->ResetTo(Ship->GetActorTransform());
		TestTrue(TEXT("both rocks came back"), RocksAre(Belt, 2, false));
	});

	It("ignores a non-player ship's reset", [this]()
	{
		ASKKBShipPawn* PlayerShip = SpawnShip(true);
		ASKKBShipPawn* OtherShip = SpawnShip(false);
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("the player's ship"), PlayerShip) || !TestNotNull(TEXT("another ship"), OtherShip)
			|| !TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		Belt->DispatchBeginPlay();
		if (!TestTrue(TEXT("two rocks broke"), BreakRocks(Belt, 2)))
		{
			return;
		}
		OtherShip->ResetTo(OtherShip->GetActorTransform());
		TestTrue(TEXT("the rocks stay broken"), RocksAre(Belt, 2, true));
	});

	It("restores every rock from skkb.AsteroidBelt.Restore", [this]()
	{
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		ASKKBAsteroidBelt* Other = SpawnTestBelt(FVector(9000.0, 0.0, 0.0));
		if (!TestNotNull(TEXT("belt"), Belt) || !TestNotNull(TEXT("the other belt"), Other))
		{
			return;
		}
		Belt->DispatchBeginPlay();
		Other->DispatchBeginPlay();
		if (!TestTrue(TEXT("two rocks broke"), BreakRocks(Belt, 2)))
		{
			return;
		}
		if (!TestTrue(TEXT("the other belt's rock broke"), BreakRocks(Other, 1)))
		{
			return;
		}

		FStringOutputDevice Output;
		TestTrue(TEXT("the restore command ran"),
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.AsteroidBelt.Restore"), Output, World));
		TestTrue(TEXT("the belt's rocks came back"), RocksAre(Belt, 2, false));
		TestTrue(TEXT("the other belt's rock came back"), RocksAre(Other, 1, false));
		TestTrue(*FString::Printf(TEXT("names the belts: %s"), *Output), Output.Contains(TEXT("belt")));
	});

#if WITH_EDITOR
	It("rebuilds the preview to match the rocks", [this]()
	{
		World->DestroyWorld(false);
		World = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), World)) return;
		SKKBScoreTest::InitializeActorsForPlay(World);
		UStaticMesh* Small = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/Asteroids/SM_SKKBAsteroidSmall.SM_SKKBAsteroidSmall"));
		if (!TestNotNull(TEXT("SM_SKKBAsteroidSmall (run the asteroid import, #69 Task 7)"), Small))
		{
			return;
		}
		// A rotated belt: the frame rotation is not the identity, so a rock turned by it twice cannot match the
		// preview, which turns it once.
		ASKKBAsteroidBelt* Belt = SpawnTestBelt(FVector(1000.0, 0.0, 0.0), FRotator(0.0, 30.0, 0.0));
		if (!TestNotNull(TEXT("belt"), Belt))
		{
			return;
		}
		FSKKBRockLook Look;
		Look.Mesh = Small;
		Belt->Looks = { Look };
		// Twice: a rebuild must replace the instances, not add to them.
		Belt->RefreshPreview();
		Belt->RefreshPreview();
		Belt->DispatchBeginPlay();
		const TArray<FSKKBBeltRock> Generated = Belt->GenerateRocks();
		const TArray<TObjectPtr<ASKKBAsteroid>>& Rocks = Belt->GetRocks();
		if (!TestEqual(TEXT("one preview per look"), Belt->GetPreviews().Num(), 1))
		{
			return;
		}
		UInstancedStaticMeshComponent* Preview = Belt->GetPreviews()[0];
		if (!TestNotNull(TEXT("the preview"), Preview))
		{
			return;
		}
		TestTrue(TEXT("preview is transient and excluded from duplication and text export"),
			Preview->HasAllFlags(RF_Transient | RF_TextExportTransient | RF_DuplicateTransient));
		if (!TestEqual(TEXT("one instance per generated rock"), Preview->GetInstanceCount(), Generated.Num()))
		{
			return;
		}
		if (!TestEqual(TEXT("one spawned rock per generated rock"), Rocks.Num(), Generated.Num()))
		{
			return;
		}
		for (int32 Index = 0; Index < Rocks.Num(); ++Index)
		{
			FTransform Actual;
			if (!TestTrue(*FString::Printf(TEXT("instance %d is readable"), Index),
				Preview->GetInstanceTransform(Index, Actual, true)))
			{
				continue;
			}
			// The play transform of the same rock: the mesh the spawned asteroid built from SKKBAsteroidMeshTransform.
			const FTransform Play = Rocks[Index]->Mesh->GetComponentTransform();
			TestTrue(*FString::Printf(TEXT("instance %d's location matches play (instance %s, play %s, rock %s, frame %s)"),
				Index, *Actual.GetLocation().ToString(), *Play.GetLocation().ToString(),
				*Rocks[Index]->GetActorLocation().ToString(), *Belt->GetBeltFrame().GetLocation().ToString()),
				Actual.GetLocation().Equals(Play.GetLocation(), 1.0));
			TestTrue(*FString::Printf(TEXT("instance %d's rotation matches play"), Index),
				Actual.GetRotation().AngularDistance(Play.GetRotation()) < 1e-3);
			TestTrue(*FString::Printf(TEXT("instance %d's scale matches play"), Index),
				Actual.GetScale3D().Equals(Play.GetScale3D(), 1e-3));
		}
	});

	It("matches missing and valid preview meshes in play", [this]()
	{
		World->DestroyWorld(false);
		World = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("editor world"), World)) return;
		SKKBScoreTest::InitializeActorsForPlay(World);
		ASKKBAsteroidBelt* Belt = SpawnTestBelt();
		if (!TestNotNull(TEXT("belt"), Belt)) return;
		FSKKBRockLook Good = Belt->Looks[0];
		Belt->Looks = { Good, FSKKBRockLook() };
		Belt->Count = 30;
		Belt->RefreshPreview();
		const TArray<FSKKBBeltRock> Generated = Belt->GenerateRocks();
		if (!TestTrue(TEXT("rocks generated"), !Generated.IsEmpty()) || !TestEqual(TEXT("two previews"), Belt->GetPreviews().Num(), 2)) return;
		AddExpectedMessage(TEXT("missing rock mesh"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Belt->DispatchBeginPlay();
		if (!TestEqual(TEXT("rocks spawned"), Belt->GetRocks().Num(), Generated.Num())) return;
		bool bSawValid = false, bSawFallback = false;
		for (int32 Index = 0; Index < Generated.Num(); ++Index)
		{
			const int32 MeshIndex = Generated[Index].MeshIndex;
			bSawValid |= MeshIndex == 0;
			bSawFallback |= MeshIndex == 1;
			TestTrue(TEXT("preview and runtime use the same mesh"),
				Belt->GetPreviews()[MeshIndex]->GetStaticMesh() == Belt->GetRocks()[Index]->Mesh->GetStaticMesh());
		}
		TestTrue(TEXT("both looks used"), bSawValid && bSawFallback);

		ASKKBAsteroidBelt* EmptyBelt = SpawnTestBelt();
		if (!TestNotNull(TEXT("empty-look belt"), EmptyBelt)) return;
		EmptyBelt->Looks.Empty();
		EmptyBelt->RefreshPreview();
		if (!TestEqual(TEXT("empty list has one preview"), EmptyBelt->GetPreviews().Num(), 1)) return;
		AddExpectedMessage(TEXT("missing rock mesh"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		EmptyBelt->DispatchBeginPlay();
		if (!TestTrue(TEXT("empty-look belt places rocks"), !EmptyBelt->GetRocks().IsEmpty())) return;
		for (const ASKKBAsteroid* Rock : EmptyBelt->GetRocks())
		{
			TestTrue(TEXT("empty list uses the preview mesh in play"),
				Rock->Mesh->GetStaticMesh() == EmptyBelt->GetPreviews()[0]->GetStaticMesh());
		}
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
