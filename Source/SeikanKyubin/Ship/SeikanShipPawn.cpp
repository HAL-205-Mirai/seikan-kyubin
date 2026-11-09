#include "Ship/SeikanShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Chaos/PhysicsObjectInternalInterface.h"
#include "Chaos/PBDRigidsEvolution.h"
#include "Chaos/SimCallbackObject.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoTargetingComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeLock.h"
#include "PhysicsEngine/BodySetup.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PBDRigidsSolver.h"
#include "Score/SeikanScoreComponent.h"
#include "Ship/SeikanShipLog.h"
#include "Ship/SeikanSpeedFxComponent.h"
#include "Stellar/StellarSystemActor.h"
#include "UObject/ConstructorHelpers.h"
#include "World/SolarSystemActor.h"
#include "World/SolarSystemPreset.h"
#include "World/WorldBoundaryMath.h"
#include "World/WorldBoundaryVisualComponent.h"

struct FWorldBoundaryInput : Chaos::FSimCallbackInput
{
	mutable Chaos::FConstPhysicsObjectHandle Object = nullptr;
	WorldBoundaryMath::FBoundary Boundary;
	FVector SphereOffset = FVector::ZeroVector;
	double Radius = 0.0;
	uint32 Generation = 0;
	void Reset() { Object = nullptr; }
};

struct FWorldBoundaryOutput : Chaos::FSimCallbackOutput
{
	void Reset() {}
};

struct FWorldBoundaryContact
{
	FVector Point;
	double SimTime;
};

class FWorldBoundaryCallback : public Chaos::TSimCallbackObject<FWorldBoundaryInput, FWorldBoundaryOutput,
	Chaos::ESimCallbackOptions::Presimulate | Chaos::ESimCallbackOptions::PostSolve | Chaos::ESimCallbackOptions::PhysicsObjectUnregister>
{
	FWorldBoundaryInput State;
	FWorldBoundaryInput ExternalState;
	WorldBoundaryMath::FContactState Contact;
	FCriticalSection ContactLock;
	TArray<FWorldBoundaryContact> PendingContacts;
	uint32 Generation = 0;

	void WriteInput()
	{
		FWorldBoundaryInput* Input = GetProducerInputData_External();
		Input->Object = ExternalState.Object;
		Input->Boundary = ExternalState.Boundary;
		Input->SphereOffset = ExternalState.SphereOffset;
		Input->Radius = ExternalState.Radius;
		Input->Generation = Generation;
	}

public:
	void Initialize(Chaos::FConstPhysicsObjectHandle Object, const WorldBoundaryMath::FBoundary& Boundary,
		const FVector& SphereOffset, double Radius)
	{
		ExternalState.Object = Object;
		ExternalState.Boundary = Boundary;
		ExternalState.SphereOffset = SphereOffset;
		ExternalState.Radius = Radius;
		WriteInput();
	}

	bool Matches(Chaos::FConstPhysicsObjectHandle Object, const WorldBoundaryMath::FBoundary& Boundary,
		const FVector& SphereOffset, double Radius) const
	{
		const auto& Previous = ExternalState.Boundary;
		return ExternalState.Object == Object && ExternalState.Radius == Radius && ExternalState.SphereOffset == SphereOffset
			&& Previous.Shape == Boundary.Shape && Previous.Centre == Boundary.Centre
			&& Previous.Rotation == Boundary.Rotation && Previous.Extent == Boundary.Extent;
	}

	void InvalidateContacts()
	{
		{
			FScopeLock Lock(&ContactLock);
			++Generation;
			PendingContacts.Reset();
		}
		WriteInput();
	}

	void ConsumeContacts(TArray<FWorldBoundaryContact>& OutContacts)
	{
		FScopeLock Lock(&ContactLock);
		Swap(OutContacts, PendingContacts);
	}

private:
	virtual FName GetFNameForStatId() const override { return FName(TEXT("WorldBoundary")); }

	virtual void OnPreSimulate_Internal() override
	{
		if (const FWorldBoundaryInput* Input = GetConsumerInput_Internal())
		{
			State.Object = Input->Object;
			State.Boundary = Input->Boundary;
			State.SphereOffset = Input->SphereOffset;
			State.Radius = Input->Radius;
			if (State.Generation != Input->Generation)
			{
				State.Generation = Input->Generation;
				Contact.Reset();
			}
		}
	}

	virtual void OnPhysicsObjectUnregistered_Internal(Chaos::FConstPhysicsObjectHandle Object) override
	{
		if (State.Object == Object) State.Object = nullptr;
		if (const FWorldBoundaryInput* Input = GetConsumerInput_Internal(); Input && Input->Object == Object) Input->Object = nullptr;
	}

	virtual void OnPostSolve_Internal() override
	{
		if (!State.Object) return;
		auto Interface = Chaos::FPhysicsObjectInternalInterface::GetRead();
		Chaos::FPBDRigidParticleHandle* Particle = Interface.GetRigidParticle(State.Object);
		if (!Particle || !Particle->IsDynamic() || Particle->Disabled()) return;
		FVector Position = Particle->GetP();
		FVector Velocity = Particle->GetV();
		const FVector Centre = Position + Particle->GetQ().RotateVector(State.SphereOffset);
		if (WorldBoundaryMath::ConstrainBody(State.Boundary, State.Radius, State.SphereOffset,
			Particle->CenterOfMass(), Particle->GetQ(), Particle->GetW(), Position, Velocity))
		{
			FVector Point;
			if (Contact.Sample(State.Boundary, State.Radius, Centre, Point))
			{
				FScopeLock Lock(&ContactLock);
				if (State.Generation == Generation)
				{
					if (PendingContacts.Num() == 32) PendingContacts.RemoveAt(0);
					PendingContacts.Add({Point, GetSimTime_Internal()});
				}
			}
			if (Position != Particle->GetP() || Velocity != Particle->GetV())
			{
				auto* Evolution = static_cast<Chaos::FPBDRigidsSolver*>(GetSolver())->GetEvolution();
				Evolution->GetParticles().MarkTransientDirtyParticle(Particle);
				Evolution->WakeParticle(Particle);
				Particle->SetP(Position);
				Particle->SetV(Velocity);
				Particle->UpdateWorldSpaceState(Chaos::FRigidTransform3(Particle->GetP(), Particle->GetQ()), Chaos::FVec3(0));
				Evolution->DirtyParticle(*Particle);
			}
		}
	}
};

namespace
{
	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystemForController(const AController* Controller)
	{
		const APlayerController* PC = Cast<APlayerController>(Controller);
		return PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	}
}

#if ENABLE_DRAW_DEBUG
namespace SeikanShipConsole
{
	TAutoConsoleVariable<int32> CVarShowAttachPoints(
		TEXT("seikan.ShowAttachPoints"), 0,
		TEXT("1: draws every Seikan ship's attach points (axes and names) each frame."));

	TAutoConsoleVariable<int32> CVarShowPickupSphere(
		TEXT("seikan.Cargo.ShowPickupSphere"), 0,
		TEXT("1: draws every Seikan ship's cargo pickup sphere in play."));
}
#endif

ASeikanShipPawn::ASeikanShipPawn()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BoundaryMaterial(TEXT("/Game/World/Materials/MI_WorldBoundary.MI_WorldBoundary"));
	WorldBoundaryMaterial = BoundaryMaterial.Object;

	ShipModel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipModel"));
	ShipModel->SetupAttachment(GetVisualRoot());
	// The game ship hangs its own model on the visual root, so the body's 1 m sphere is not drawn over it: the
	// plugin's VisualMesh copy stays empty (bVisualCopiesBody) and new Blueprints of this pawn start without it.
	bVisualCopiesBody = false;
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);

	// The numbers live in the USeikanShipTuning asset that Tuning points at; the game's class defaults are the
	// fallback a game-world ship gets when Tuning is empty (ResolveTuningFallback).

	// The score and combo system rides on every Seikan ship; it finds its tuning through the game config.
	ScoreComponent = CreateDefaultSubobject<USeikanScoreComponent>(TEXT("ScoreComponent"));

	TargetingComponent = CreateDefaultSubobject<UCargoTargetingComponent>(TEXT("TargetingComponent"));

	// Only a shape for the pickup query and its gizmo; the absolute scale keeps the extent free of the body's scale.
	PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
	PickupSphere->SetupAttachment(GetBody());
	PickupSphere->SetUsingAbsoluteScale(true);
	PickupSphere->InitSphereRadius(2000.f);
	PickupSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupSphere->SetGenerateOverlapEvents(false);
	PickupSphere->SetCanEverAffectNavigation(false);
	PickupSphere->SetHiddenInGame(false);
	// The default thin, dim line is near invisible against space after exposure.
	PickupSphere->ShapeColor = FColor::Cyan;
	PickupSphere->SetLineThickness(5.f);

	SpeedFx = CreateDefaultSubobject<USeikanSpeedFxComponent>(TEXT("SpeedFx"));

	// One scene component per attach point, named after it, on its row's parent; GetAttachPoint finds it by that
	// name. Construction places them.
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point);
		if (!Spec)
		{
			continue; // SeikanKyubin.Ship.AttachPoints reports a point without a row
		}
		USceneComponent* Component = CreateDefaultSubobject<USceneComponent>(SeikanAttachPoints::GetPointName(Point));
		Component->SetupAttachment(Spec->Parent == ESeikanAttachParent::Body ? GetBody() : GetVisualRoot());
	}
}

void ASeikanShipPawn::BeginPlay()
{
	// Before the plugin's BeginPlay first reads Body and Control: a ship spawned without construction must still
	// fly the game's numbers rather than the plugin's code defaults.
	ResolveTuningFallback();
	Super::BeginPlay();
	RefreshTuningIfChanged();
	RefreshWorldBoundary();
	SpawnCargoRing();
}

void ASeikanShipPawn::RefreshWorldBoundary()
{
	FPhysScene* Scene = GetWorld()->GetPhysicsScene();
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!Solver) return;
	if (!BoundaryCallback)
	{
		BoundaryCallback = Solver->CreateAndRegisterSimCallbackObject_External<FWorldBoundaryCallback>();
	}
	const auto DisableBoundary = [this]()
	{
		if (BoundaryVisual) BoundaryVisual->DestroyComponent();
		BoundaryVisual = nullptr;
		BoundarySystem.Reset();
		ActiveBoundaryMaterial.Reset();
		const WorldBoundaryMath::FBoundary Empty;
		if (!BoundaryCallback->Matches(nullptr, Empty, FVector::ZeroVector, 0.0))
		{
			BoundaryCallback->Initialize(nullptr, Empty, FVector::ZeroVector, 0.0);
			BoundaryCallback->InvalidateContacts();
		}
	};
	const auto ReportInvalid = [this](const TCHAR* Reason)
	{
		if (!bBoundaryErrorReported)
		{
			UE_LOG(LogSeikanShip, Error, TEXT("%s: %s"), *GetName(), Reason);
			bBoundaryErrorReported = true;
		}
	};
	ASolarSystemActor* System = nullptr;
	for (TActorIterator<ASolarSystemActor> It(GetWorld()); It; ++It)
	{
		if (System)
		{
			ReportInvalid(TEXT("multiple solar systems; world boundary ownership is ambiguous"));
			DisableBoundary();
			return;
		}
		System = *It;
	}
	if (!System || !System->HasActorBegunPlay())
	{
		DisableBoundary();
		return;
	}
	if (!System->GetActorScale3D().Equals(FVector::OneVector, KINDA_SMALL_NUMBER))
	{
		ReportInvalid(TEXT("scaled solar system is unsupported by the world boundary"));
		DisableBoundary();
		return;
	}
	const UStaticMesh* Mesh = Body->GetStaticMesh();
	const UBodySetup* Setup = Mesh ? Mesh->GetBodySetup() : nullptr;
	const FVector Scale = Body->GetComponentScale();
	if (!Setup || Setup->AggGeom.GetElementCount() != 1 || Setup->AggGeom.SphereElems.Num() != 1
		|| Setup->CollisionTraceFlag == CTF_UseComplexAsSimple || !Body->IsSimulatingPhysics()
		|| Scale.ContainsNaN() || Scale.X <= 0.0 || !FMath::IsNearlyEqual(Scale.X, Scale.Y) || !FMath::IsNearlyEqual(Scale.X, Scale.Z))
	{
		ReportInvalid(TEXT("world boundary requires a uniformly scaled simulated body with one simple sphere"));
		DisableBoundary();
		return;
	}
	const USolarSystemPreset* Preset = System->Preset ? System->Preset.Get() : GetDefault<USolarSystemPreset>();
	WorldBoundaryMath::FBoundary Boundary;
	Boundary.Centre = System->GetActorLocation();
	Boundary.Rotation = System->GetActorQuat();
	Boundary.Extent = Preset->GeneratorDefaults.WorldBoundary;
	const EWorldBoundaryShape Shape = Preset->GeneratorDefaults.WorldBoundaryShape;
	if (Shape != EWorldBoundaryShape::Sphere && Shape != EWorldBoundaryShape::Box)
	{
		ReportInvalid(TEXT("invalid world boundary shape"));
		DisableBoundary();
		return;
	}
	Boundary.Shape = Shape == EWorldBoundaryShape::Box ? WorldBoundaryMath::EShape::Box : WorldBoundaryMath::EShape::Sphere;
	const FKSphereElem& Sphere = Setup->AggGeom.SphereElems[0];
	if (Sphere.GetCollisionEnabled() == ECollisionEnabled::NoCollision || Sphere.GetCollisionEnabled() == ECollisionEnabled::QueryOnly)
	{
		ReportInvalid(TEXT("world boundary collision sphere has no physics collision"));
		DisableBoundary();
		return;
	}
	const double Radius = Sphere.Radius * Scale.X;
	FVector Centre = Body->GetComponentTransform().TransformPosition(Sphere.Center);
	FVector Velocity = FVector::ZeroVector;
	if (!WorldBoundaryMath::Constrain(Boundary, Radius, Centre, Velocity) || Sphere.Center.ContainsNaN())
	{
		ReportInvalid(TEXT("invalid world boundary or collision sphere"));
		DisableBoundary();
		return;
	}
	Chaos::FPhysicsObjectHandle Object = Body->GetPhysicsObjectByName(NAME_None);
	if (!Object)
	{
		ReportInvalid(TEXT("world boundary could not access the physics body"));
		DisableBoundary();
		return;
	}
	const FVector Offset = Sphere.Center * Scale.X;
	const bool bChanged = !BoundaryCallback->Matches(Object, Boundary, Offset, Radius) || BoundarySystem.Get() != System;
	BoundaryCallback->Initialize(Object, Boundary, Offset, Radius);
	if (bChanged) BoundaryCallback->InvalidateContacts();
	if (bChanged || ActiveBoundaryMaterial.Get() != WorldBoundaryMaterial.Get())
	{
		if (BoundaryVisual) BoundaryVisual->DestroyComponent();
		BoundaryVisual = nullptr;
		BoundarySystem = System;
		ActiveBoundaryMaterial = WorldBoundaryMaterial;
		if (WorldBoundaryMaterial)
		{
			BoundaryVisual = NewObject<UWorldBoundaryVisualComponent>(this);
			BoundaryVisual->RegisterComponent();
			if (!BoundaryVisual->InitializeBoundary(Boundary, this, WorldBoundaryMaterial))
			{
				BoundaryVisual->DestroyComponent();
				BoundaryVisual = nullptr;
				UE_LOG(LogSeikanShip, Error, TEXT("%s: world boundary visual initialization failed"), *GetName());
			}
		}
	}
	bBoundaryErrorReported = false;
}

void ASeikanShipPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BoundaryVisual) BoundaryVisual->DestroyComponent();
	BoundaryVisual = nullptr;
	if (BoundaryCallback)
	{
		if (FPhysScene* Scene = GetWorld()->GetPhysicsScene())
		{
			if (Chaos::FPhysicsSolver* Solver = Scene->GetSolver())
			{
				Solver->UnregisterAndFreeSimCallbackObject_External(BoundaryCallback);
			}
		}
		BoundaryCallback = nullptr;
	}
	if (IsValid(CargoRing))
	{
		CargoRing->Destroy();
	}
	CargoRing = nullptr;
	Super::EndPlay(EndPlayReason);
}

void ASeikanShipPawn::OnFlightRelocated()
{
	Super::OnFlightRelocated();
	if (!BoundaryCallback) return;
	BoundaryCallback->InvalidateContacts();
	if (BoundaryVisual && WorldBoundaryMaterial)
	{
		BoundaryVisual->DestroyComponent();
		BoundaryVisual = nullptr;
		ActiveBoundaryMaterial.Reset();
	}
}

void ASeikanShipPawn::PostLoad()
{
	Super::PostLoad();
	// A Blueprint saved before the tuning asset still carries its built-in tuning subobject, and its Tuning points at
	// it: loading brings the subobject back as an orphan outside any package, and the ship would fly it silently.
	if (Tuning && !Tuning->IsAsset() && Tuning.Get() != GetDefault<USeikanShipTuning>())
	{
		UE_LOG(LogSeikanShip, Warning,
			TEXT("%s: Tuning is %s, not an asset (a Blueprint saved before the tuning asset?); point it at DA_SeikanShipTuning"),
			*GetName(), *Tuning->GetPathName());
	}
}

void ASeikanShipPawn::ResolveTuningFallback()
{
	const UWorld* World = GetWorld();
	// Only a game-world instance: writing Tuning on a CDO, an archetype or an editor-world actor would save the
	// fallback pointer into the asset or the level.
	if (!World || !World->IsGameWorld() || IsTemplate())
	{
		return;
	}

	if (!Tuning)
	{
		// The plugin's own DefaultBodyParams/DefaultControlParams are private, so the game falls back by pointing
		// Tuning at its class defaults; the plugin then reads the game's numbers.
		Tuning = GetMutableDefault<USeikanShipTuning>();
		if (!bWarnedNoTuning)
		{
			bWarnedNoTuning = true;
			if (World->WorldType == EWorldType::PIE)
			{
				UE_LOG(LogSeikanShip, Warning,
					TEXT("%s has no Tuning asset; flying the USeikanShipTuning class defaults"), *GetName());
			}
			else
			{
				UE_LOG(LogSeikanShip, Log,
					TEXT("%s has no Tuning asset; flying the USeikanShipTuning class defaults"), *GetName());
			}
		}
		return;
	}

	// A teammate's plain UFlightControlTuning is flown for Body and Control, but it has none of the game's size
	// numbers (or effects): those stay the class defaults.
	if (!Tuning->IsA<USeikanShipTuning>() && !bWarnedNotASeikanTuning)
	{
		bWarnedNotASeikanTuning = true;
		UE_LOG(LogSeikanShip, Warning,
			TEXT("%s flies %s, which is not a USeikanShipTuning: size and effects use the class defaults"),
			*GetName(), *Tuning->GetPathName());
	}
}

void ASeikanShipPawn::OnConstruction(const FTransform& Transform)
{
	// Before the plugin's construction reads Body and Control: a ship with no tuning must fly the game's numbers.
	ResolveTuningFallback();
	Super::OnConstruction(Transform);

	// The model, the collision scale and the attach points all come from the numbers, so a Blueprint only sets the
	// model mesh; its Tuning asset (or the class-default fallback) supplies the rest.
	ApplyShipTuning();
	PickupSphere->SetVisibility(bDrawPickupSphere);
}

void ASeikanShipPawn::SpawnCargoRing()
{
	USceneComponent* Point = GetAttachPoint(ESeikanAttachPoint::CargoRing);
	if (!CargoRingClass || !Point)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CargoRing = GetWorld()->SpawnActor<ACargoRing>(CargoRingClass, Point->GetComponentTransform(), Params);
	CargoRing->AttachToComponent(Point, FAttachmentTransformRules::KeepRelativeTransform);
	CargoRing->SetActorRelativeTransform(FTransform::Identity);
	// The ring's lag reads this frame's bank and pitch, so it ticks after the ship.
	CargoRing->AddTickPrerequisiteActor(this);
}

const USeikanShipTuning* ASeikanShipPawn::GetShipNumbers() const
{
	// A plain UFlightControlTuning (another team's tuning asset) has none of the size numbers; the game's defaults
	// are what the ship falls back to until the asset is migrated to a USeikanShipTuning.
	if (const USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(Tuning))
	{
		return Numbers;
	}
	return GetDefault<USeikanShipTuning>();
}

UFlightControlTuning* ASeikanShipPawn::GetTuningForEdit() const
{
	// Class defaults (the fallback or any other CDO/archetype) are read-only. A tuning that is not an asset can only
	// be a pre-#28 Blueprint's orphan subobject: writing it would dirty the Blueprint's package, not the tuning asset
	// (PostLoad warns about it). Only a real asset is offered to seikan.Tune.
	if (!Tuning || IsFlyingClassDefaults() || Tuning->IsTemplate() || !Tuning->IsAsset())
	{
		return nullptr;
	}
	return Tuning.Get();
}

bool ASeikanShipPawn::IsFlyingClassDefaults() const
{
	return Tuning.Get() == GetDefault<USeikanShipTuning>();
}

bool ASeikanShipPawn::RefreshTuningIfChanged()
{
	// A game-world ship's Tuning can be cleared at runtime (a probe, a Blueprint); restore the class-default
	// fallback before comparing, or the plugin would fly its own Body/Control defaults while the sizes stay game ones.
	ResolveTuningFallback();
	const USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(Tuning.Get());
	const uint32 Version = Numbers ? Numbers->GetEditVersion() : 0;
	if (AppliedTuning.Get() == Tuning.Get() && AppliedEditVersion == Version)
	{
		return false;
	}
	ApplyShipTuning();
	return true;
}

FTransform ASeikanShipPawn::ComputeModelTransform() const
{
	const USeikanShipTuning* Numbers = GetShipNumbers();
	if (!ShipModelMesh || !Numbers)
	{
		return FTransform::Identity;
	}

	const FBoxSphereBounds Bounds = ShipModelMesh->GetBounds();
	const double Scale = Bounds.SphereRadius > 0.0 && Numbers->ModelRadiusM > 0.f
		? static_cast<double>(Numbers->ModelRadiusM) * 100.0 / Bounds.SphereRadius // m to the bounds' cm
		: 1.0;
	const FRotator Rotation(0.f, Numbers->ModelYawDeg, 0.f);
	// Turn and scale the bounds' centre onto the pivot, as the setup script did, so the anchors measure the model
	// where it actually is.
	const FVector Translation = -Rotation.RotateVector(Bounds.Origin * Scale);
	return FTransform(Rotation, Translation, FVector(Scale));
}

float ASeikanShipPawn::ComputeBodyScale() const
{
	const USeikanShipTuning* Numbers = GetShipNumbers();
	const UStaticMesh* Mesh = Body ? Body->GetStaticMesh() : nullptr;
	if (!Mesh)
	{
		// A CDO has not run construction, so its Body component has no mesh yet; measure the authored body mesh.
		Mesh = BodyMesh.Get();
	}
	if (!Numbers || !Mesh)
	{
		return 1.f;
	}

	double Radius = 0.0;
	if (const UBodySetup* BodySetup = Mesh->GetBodySetup())
	{
		if (BodySetup->AggGeom.SphereElems.Num() > 0)
		{
			Radius = BodySetup->AggGeom.SphereElems[0].Radius;
		}
	}
	if (Radius <= 0.0)
	{
		// No simple sphere to measure: the whole mesh's bounds are the collision's size. The bounds sphere encloses the
		// whole mesh, not the collision shape, so CollisionRadiusM and the derived GroundClearance do not match the
		// hull; say so once per ship (ApplyShipTuning reads the scale twice per construction, so unguarded this would
		// warn on every call).
		if (!bWarnedNoCollisionSphere)
		{
			bWarnedNoCollisionSphere = true;
			UE_LOG(LogSeikanShip, Warning,
				TEXT("%s: no collision sphere on the body mesh; the body is scaled by the mesh bounds, so CollisionRadiusM and GroundClearance do not match the hull"),
				*GetName());
		}
		Radius = Mesh->GetBounds().SphereRadius;
	}
	if (Radius <= 0.0 || Numbers->CollisionRadiusM <= 0.f)
	{
		return 1.f;
	}
	return static_cast<float>(static_cast<double>(Numbers->CollisionRadiusM) * 100.0 / Radius);
}

void ASeikanShipPawn::ApplyShipTuning()
{
	ShipModel->SetStaticMesh(ShipModelMesh);

	const float Scale = ComputeBodyScale();
	// The body is the physics root: scaling it scales the collision sphere. The visual root, the camera and the
	// body-parented attach points divide the scale back out, so only the collision grows. The plugin's camera arm
	// computes the camera in world centimetres (the spring arm's UpdateDesiredArmLocation, and the chase camera's
	// override of it), so the arm length and height do not scale with the body; the camera's own relative scale
	// keeps its world scale at 1.
	// The body is the root, so this scale is the actor's: a spawn or level scale is replaced.
	Body->SetRelativeScale3D(FVector(Scale));
	VisualRoot->SetRelativeScale3D(FVector(1.0 / Scale));
	Camera->SetRelativeScale3D(FVector(1.0 / Scale));
	ShipModel->SetRelativeTransform(ComputeModelTransform());

	ApplyAttachPoints();

	// What was applied just now, so Tick's RefreshTuningIfChanged notices an asset edit or a swap. USeikanShipTuning
	// owns GroundClearance itself (it follows CollisionRadiusM), so the ship never writes it.
	AppliedTuning = Tuning.Get();
	const USeikanShipTuning* Numbers = Cast<USeikanShipTuning>(Tuning.Get());
	AppliedEditVersion = Numbers ? Numbers->GetEditVersion() : 0;

	if (HasActorBegunPlay()) RefreshWorldBoundary();
}

void ASeikanShipPawn::Tick(float DeltaSeconds)
{
	// Before the flight reads this frame's numbers and the camera: an asset edit (details panel, undo, Tune) bumps
	// its edit version, and the size values are only read here.
	RefreshTuningIfChanged();
	RefreshWorldBoundary();
	Super::Tick(DeltaSeconds);
	if (BoundaryCallback)
	{
		TArray<FWorldBoundaryContact> Contacts;
		BoundaryCallback->ConsumeContacts(Contacts);
		if (BoundaryVisual)
		{
			for (const FWorldBoundaryContact& Contact : Contacts) BoundaryVisual->StartRipple(Contact.Point);
		}
	}
	PickUpCargoInSphere();

#if ENABLE_DRAW_DEBUG
	if (SeikanShipConsole::CVarShowAttachPoints.GetValueOnGameThread() != 0)
	{
		DrawAttachPoints();
	}
	PickupSphere->SetVisibility(bDrawPickupSphere || SeikanShipConsole::CVarShowPickupSphere.GetValueOnGameThread() != 0);
#else
	PickupSphere->SetVisibility(bDrawPickupSphere);
#endif
}

void ASeikanShipPawn::PickUpCargoInSphere()
{
	if (!CargoRing || CargoRing->IsFull())
	{
		return;
	}
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, PickupSphere->GetComponentLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ACargoActor::CollisionChannel),
		FCollisionShape::MakeSphere(PickupSphere->GetScaledSphereRadius()));
	for (const FOverlapResult& Overlap : Overlaps)
	{
		ACargoActor* FreeCargo = Cast<ACargoActor>(Overlap.GetActor());
		if (FreeCargo && FreeCargo->GetState() == ECargoState::Floating && !CargoRing->PickUp(*FreeCargo))
		{
			return;
		}
	}
}

USceneComponent* ASeikanShipPawn::GetAttachPoint(const ESeikanAttachPoint Point) const
{
	if (Point >= ESeikanAttachPoint::Count)
	{
		return nullptr;
	}
	// A hash lookup by the point's name: the components are default subobjects, so the name is their identity in the
	// Blueprint's data and on every spawned ship.
	return Cast<USceneComponent>(
		const_cast<ASeikanShipPawn*>(this)->GetDefaultSubobjectByName(SeikanAttachPoints::GetPointName(Point)));
}

FTransform ASeikanShipPawn::GetAttachPointTransform(const ESeikanAttachPoint Point) const
{
	const USceneComponent* Component = GetAttachPoint(Point);
	return Component ? Component->GetComponentTransform() : FTransform::Identity;
}

FBox ASeikanShipPawn::GetModelBox() const
{
	return ShipModelMesh ? ShipModelMesh->GetBounds().GetBox().TransformBy(ComputeModelTransform()) : FBox(ForceInit);
}

FVector ASeikanShipPawn::ComputeAttachPointLocation(const ESeikanAttachPoint Point) const
{
	bool bMirrored = false;
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec)
	{
		return FVector::ZeroVector;
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	const FVector OffsetM = Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector);
	// The table is in metres; the world is in centimetres.
	FVector Location = SeikanAttachPoints::GetAnchorLocation(Spec->Anchor, GetModelBox()) + OffsetM * 100.0;
	if (bMirrored)
	{
		Location.Y = -Location.Y;
	}
	return Location;
}

bool ASeikanShipPawn::NudgeAttachPoint(const ESeikanAttachPoint Point, const FVector& DeltaM)
{
	bool bMirrored = false;
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec || !GetAttachPoint(Point))
	{
		return false;
	}
	AttachPointNudgesM.FindOrAdd(Spec->Point) += bMirrored ? FVector(DeltaM.X, -DeltaM.Y, DeltaM.Z) : DeltaM;
	ApplyAttachPoints();
	return true;
}

FString ASeikanShipPawn::DescribeAttachPointRow(const ESeikanAttachPoint Point) const
{
	const FSeikanAttachPointSpec* Spec = SeikanAttachPoints::FindSpec(Point);
	if (!Spec)
	{
		return FString();
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	return SeikanAttachPoints::FormatRow(*Spec, Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector));
}

void ASeikanShipPawn::ApplyAttachPoints()
{
	const float Scale = ComputeBodyScale();
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		USceneComponent* Component = GetAttachPoint(Point);
		if (!Component)
		{
			continue;
		}
		// ComputeAttachPointLocation measures the ship in its own cm. A point on the scaled body divides that scale
		// out again (so the point keeps its position and its scale of 1); one on the visual root sits there already.
		const bool bOnBody = Component->GetAttachParent() == GetBody();
		const FVector Location = ComputeAttachPointLocation(Point);
		Component->SetRelativeLocation(bOnBody ? Location / Scale : Location);
		Component->SetRelativeScale3D(bOnBody ? FVector(1.0 / Scale) : FVector::OneVector);
	}
}

void ASeikanShipPawn::DrawAttachPoints() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		if (const USceneComponent* Component = GetAttachPoint(static_cast<ESeikanAttachPoint>(Index)))
		{
			const FVector Location = Component->GetComponentLocation();
			// Red X forward, green Y right, blue Z up, 40 cm long, over the model. Drawn for this frame only: the
			// viewport clears them after drawing, so a HighResShot (a second draw) misses them; Shot keeps them.
			// Drawn from Tick, before physics moves the body, so on a moving ship they trail by speed / frame rate.
			DrawDebugCoordinateSystem(World, Location, Component->GetComponentRotation(), 40.0f, false, -1.0f,
				SDPG_Foreground, 2.0f);
			// The name goes through the player's HUD. Duration 0 shows it for one frame; -1 would keep every frame's
			// copy forever (AHUD only expires text whose time is not -1).
			DrawDebugString(World, Location + FVector(0.0, 0.0, 15.0),
				SeikanAttachPoints::GetPointName(static_cast<ESeikanAttachPoint>(Index)).ToString(), nullptr,
				FColor::Yellow, 0.0f, true, 1.0f);
		}
	}
#endif
}

ASeikanShipPawn* ASeikanShipPawn::GetPlayerShip(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? Cast<ASeikanShipPawn>(PlayerController->GetPawn()) : nullptr;
}

AStellarSystemActor* ASeikanShipPawn::GetNearestStellarSystem() const
{
	// ponytail: scans every system per call; a level holds a few. Keep a registry if that grows.
	AStellarSystemActor* Nearest = nullptr;
	double NearestDistanceSq = TNumericLimits<double>::Max();
	for (AStellarSystemActor* System : TActorRange<AStellarSystemActor>(GetWorld()))
	{
		const double DistanceSq = FVector::DistSquared(GetActorLocation(), System->GetActorLocation());
		if (DistanceSq < NearestDistanceSq)
		{
			Nearest = System;
			NearestDistanceSq = DistanceSq;
		}
	}
	return Nearest;
}

float ASeikanShipPawn::GetDistanceToSystemCentreM() const
{
	const AStellarSystemActor* System = GetNearestStellarSystem();

	// The HUD reads metres, like the rest of the gameplay-facing values; the world is in centimetres.
	const FVector Centre = System ? System->GetActorLocation() : FVector::ZeroVector;
	return static_cast<float>(FVector::Dist(GetActorLocation(), Centre) / 100.0);
}

void ASeikanShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// The plugin binds the flight on this component first; the modules go on top, so their contexts can take
	// keys the flight does not use or take keys from it.
	BindModuleInput(Cast<UEnhancedInputComponent>(PlayerInputComponent));

#if !UE_BUILD_SHIPPING
	PlayerInputComponent->BindKey(EKeys::Hyphen, IE_Pressed, this, &ASeikanShipPawn::DebugRemoveLastCargo);
	PlayerInputComponent->BindKey(EKeys::Equals, IE_Pressed, this, &ASeikanShipPawn::DebugAddCargo);
#endif
}

#if !UE_BUILD_SHIPPING
void ASeikanShipPawn::DebugAddCargo()
{
	if (CargoRing)
	{
		CargoRing->AddCargo(1);
	}
}

void ASeikanShipPawn::DebugRemoveLastCargo()
{
	if (CargoRing)
	{
		CargoRing->RemoveCargoAt(CargoRing->GetHeldCount() - 1);
	}
}
#endif

void ASeikanShipPawn::NotifyControllerChanged()
{
	// APawn::NotifyControllerChanged ends by storing the new controller in PreviousController, so keep the old one
	// before Super updates it. Super also adds the plugin's flight context to the new controller.
	AController* const OldController = PreviousController;

	Super::NotifyControllerChanged();

	UEnhancedInputLocalPlayerSubsystem* const OldSubsystem = GetInputSubsystemForController(OldController);
	UEnhancedInputLocalPlayerSubsystem* const NewSubsystem = GetLocalPlayerInputSubsystem();
	for (const FSeikanShipInputContext& InputContext : GetModuleInputContexts())
	{
		if (!InputContext.Context)
		{
			continue;
		}
		if (OldSubsystem && OldSubsystem->HasMappingContext(InputContext.Context))
		{
			OldSubsystem->RemoveMappingContext(InputContext.Context);
		}
		if (NewSubsystem && !NewSubsystem->HasMappingContext(InputContext.Context))
		{
			NewSubsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
		}
	}
}

void ASeikanShipPawn::RegisterModule(USeikanShipModuleComponent* Module)
{
	if (!Module || Modules.Contains(Module))
	{
		return;
	}
	Modules.Add(Module);

	// A module that joins a ship that is already possessed takes effect at once; on a later possession the input
	// component is bound in SetupPlayerInputComponent and the contexts are added in NotifyControllerChanged.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Module->BindForShip(EnhancedInput);
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem())
	{
		for (const FSeikanShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && !Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
			}
		}
	}
}

void ASeikanShipPawn::UnregisterModule(USeikanShipModuleComponent* Module)
{
	if (!Module)
	{
		return;
	}
	Modules.Remove(Module);

	// A module that leaves keeps no action bindings, so unregistering and registering again does not double them.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->ClearBindingsForObject(Module);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem())
	{
		for (const FSeikanShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->RemoveMappingContext(InputContext.Context);
			}
		}
	}
}

void ASeikanShipPawn::BindModuleInput(UEnhancedInputComponent* Input)
{
	if (!Input)
	{
		return;
	}
	// BindForShip is a BlueprintNativeEvent: a module's binding can register or unregister modules and reallocate
	// Modules, so bind from a copy, the way NotifyControllerChanged's loop reads GetModuleInputContexts(). A module
	// bound earlier may have unregistered one of the copy's entries; binding it would keep it bound after it left
	// the ship.
	const TArray<TObjectPtr<USeikanShipModuleComponent>> Binding = Modules;
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Binding)
	{
		if (Module && Modules.Contains(Module))
		{
			Module->BindForShip(Input);
		}
	}
}

TArray<FSeikanShipInputContext> ASeikanShipPawn::GetModuleInputContexts() const
{
	TArray<FSeikanShipInputContext> Contexts;
	for (const TObjectPtr<USeikanShipModuleComponent>& Module : Modules)
	{
		if (Module)
		{
			Contexts.Append(Module->InputContexts);
		}
	}
	return Contexts;
}

bool ASeikanShipPawn::IsInputContextActive(const UInputMappingContext* Context) const
{
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem();
	return Context && Subsystem && Subsystem->HasMappingContext(Context);
}

UEnhancedInputLocalPlayerSubsystem* ASeikanShipPawn::GetLocalPlayerInputSubsystem() const
{
	return GetInputSubsystemForController(Controller);
}
