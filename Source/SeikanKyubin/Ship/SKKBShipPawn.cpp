#include "Ship/SKKBShipPawn.h"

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
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Expressway/SKKBTunnelFxComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeLock.h"
#include "PhysicsEngine/BodySetup.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PBDRigidsSolver.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBExhaustFxComponent.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBSpeedFxComponent.h"
#include "Stellar/StellarSystemActor.h"
#include "UObject/ConstructorHelpers.h"
#include "World/WorldBoundaryActor.h"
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
			&& Previous.Rotation == Boundary.Rotation && Previous.Extent == Boundary.Extent && Previous.Height == Boundary.Height;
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

const FName ASKKBShipPawn::WingLeft(TEXT("WingLeft"));
const FName ASKKBShipPawn::WingRight(TEXT("WingRight"));
const FName ASKKBShipPawn::DishBase(TEXT("DishBase"));
const FName ASKKBShipPawn::Dish(TEXT("Dish"));

#if ENABLE_DRAW_DEBUG
namespace SKKBShipConsole
{
	TAutoConsoleVariable<int32> CVarShowAttachPoints(
		TEXT("skkb.ShowAttachPoints"), 0,
		TEXT("1: draws every SKKB ship's attach points (axes and names) each frame."));

	TAutoConsoleVariable<int32> CVarShowPickupSphere(
		TEXT("skkb.Cargo.ShowPickupSphere"), 0,
		TEXT("1: draws every SKKB ship's cargo pickup sphere in play."));
}
#endif

ASKKBShipPawn::ASKKBShipPawn()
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

	// The numbers live in the USKKBShipTuning asset that Tuning points at; the game's class defaults are the
	// fallback a game-world ship gets when Tuning is empty (ResolveTuningFallback).

	// The score and combo system rides on every SKKB ship; it finds its tuning through the game config.
	ScoreComponent = CreateDefaultSubobject<USKKBScoreComponent>(TEXT("ScoreComponent"));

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

	SpeedFx = CreateDefaultSubobject<USKKBSpeedFxComponent>(TEXT("SpeedFx"));

	TunnelFx = CreateDefaultSubobject<USKKBTunnelFxComponent>(TEXT("TunnelFx"));

	// The expressway ride ticks before the ship (the component's BeginPlay adds that prerequisite), so the ship's
	// flight law and the physics step read the frame's flow, pull and hit levers.
	ExpresswayRider = CreateDefaultSubobject<USKKBExpresswayRiderComponent>(TEXT("ExpresswayRider"));

	// The model's parts hang on sockets in the hull mesh, and the dish on a socket in the dish base, so the hull's
	// scale, yaw and centring carry the whole assembly. Their meshes stay empty until a Blueprint sets them;
	// ApplyShipTuning shows the parts that have one.
	ShipWingLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipWingLeft"));
	ShipWingLeft->SetupAttachment(ShipModel, WingLeft);
	ShipWingRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipWingRight"));
	ShipWingRight->SetupAttachment(ShipModel, WingRight);
	ShipDishBase = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipDishBase"));
	ShipDishBase->SetupAttachment(ShipModel, DishBase);
	ShipDish = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipDish"));
	ShipDish->SetupAttachment(ShipDishBase, Dish);
	for (UStaticMeshComponent* Part : { ShipWingLeft.Get(), ShipWingRight.Get(), ShipDishBase.Get(), ShipDish.Get() })
	{
		// Visual only, like ShipModel: the body carries the collision and the mass.
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetVisibility(false, false);
	}

	// One scene component per attach point, named after it, on its row's parent; GetAttachPoint finds it by that
	// name. Construction places them.
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
	{
		const ESKKBAttachPoint Point = static_cast<ESKKBAttachPoint>(Index);
		const FSKKBAttachPointSpec* Spec = SKKBAttachPoints::FindSpec(Point);
		if (!Spec)
		{
			continue; // SKKB.Ship.AttachPoints reports a point without a row
		}
		USceneComponent* Component = CreateDefaultSubobject<USceneComponent>(SKKBAttachPoints::GetPointName(Point));
		Component->SetupAttachment(Spec->Parent == ESKKBAttachParent::Body ? GetBody() : GetVisualRoot());
	}

	// The scout model's own motion and its glow ride on every SKKB ship: ApplyShipTuning shows the parts and lights the
	// glow, and the motion component ticks itself.
	ModelMotion = CreateDefaultSubobject<USKKBShipModelMotionComponent>(TEXT("ModelMotion"));
	Glow = CreateDefaultSubobject<USKKBShipGlowComponent>(TEXT("Glow"));
	// The engine exhaust rides on every SKKB ship too: it builds its layers at BeginPlay, on the ExhaustNozzle point,
	// so BP_SKKBShip needs no wiring or resave for it.
	ExhaustFx = CreateDefaultSubobject<USKKBExhaustFxComponent>(TEXT("ExhaustFx"));
}

void ASKKBShipPawn::BeginPlay()
{
	// Before the plugin's BeginPlay first reads Body and Control: a ship spawned without construction must still
	// fly the game's numbers rather than the plugin's code defaults.
	ResolveTuningFallback();
	Super::BeginPlay();
	// The trails sample this frame's wing tips: the speed effects tick after the model's motion, which ticks after the
	// ship (the motion component's own BeginPlay adds that edge). The ship must never wait for either.
	SpeedFx->AddTickPrerequisiteComponent(ModelMotion);
	// The exhaust writes this frame's nozzle and layers after the model has moved for the frame.
	ExhaustFx->AddTickPrerequisiteComponent(ModelMotion);
	// Apply the numbers unconditionally, not through the edit-version check, so BeginPlay never depends on how the
	// actor reached the game world: a PIE duplicate starts with an empty applied record and would apply anyway, while
	// the same actor carried over from an editor world (as the placed-ship test does) keeps its record and would not.
	// A second apply on a ship whose construction already applied the numbers is an idempotent pass.
	ApplyShipTuning();
	RefreshWorldBoundary();
	SpawnCargoRing();
}

void ASKKBShipPawn::RefreshWorldBoundary()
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
		BoundaryOwner.Reset();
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
			UE_LOG(LogSKKBShip, Error, TEXT("%s: %s"), *GetName(), Reason);
			bBoundaryErrorReported = true;
		}
	};
	const TCHAR* OwnerError = nullptr;
	AWorldBoundaryActor* BoundaryActor = AWorldBoundaryActor::FindSingle(*GetWorld(), OwnerError);
	if (OwnerError)
	{
		ReportInvalid(OwnerError);
		DisableBoundary();
		return;
	}
	if (!BoundaryActor || !BoundaryActor->HasActorBegunPlay())
	{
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
	const WorldBoundaryMath::FBoundary Boundary = BoundaryActor->GetBoundary();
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
	const bool bChanged = !BoundaryCallback->Matches(Object, Boundary, Offset, Radius) || BoundaryOwner.Get() != BoundaryActor;
	BoundaryCallback->Initialize(Object, Boundary, Offset, Radius);
	if (bChanged) BoundaryCallback->InvalidateContacts();
	if (bChanged || ActiveBoundaryMaterial.Get() != WorldBoundaryMaterial.Get())
	{
		if (BoundaryVisual) BoundaryVisual->DestroyComponent();
		BoundaryVisual = nullptr;
		BoundaryOwner = BoundaryActor;
		ActiveBoundaryMaterial = WorldBoundaryMaterial;
		if (WorldBoundaryMaterial)
		{
			BoundaryVisual = NewObject<UWorldBoundaryVisualComponent>(this);
			BoundaryVisual->RegisterComponent();
			if (!BoundaryVisual->InitializeBoundary(Boundary, this, WorldBoundaryMaterial))
			{
				BoundaryVisual->DestroyComponent();
				BoundaryVisual = nullptr;
				UE_LOG(LogSKKBShip, Error, TEXT("%s: world boundary visual initialization failed"), *GetName());
			}
		}
	}
	bBoundaryErrorReported = false;
}

void ASKKBShipPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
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

void ASKKBShipPawn::OnFlightRelocated()
{
	// A respawn or a teleport leaves no ride behind: no carried velocity, override, block, owner or recovery outlives it.
	// This runs first, before the early return below skips the world boundary work on a ship that never had one.
	if (ExpresswayRider)
	{
		ExpresswayRider->ResetRide();
	}
	// A teleport, a reset or a respawn must not flick the wings: they go level at once and drop their acceleration
	// history, so the jump is not measured. The radar keeps its phase.
	ModelMotion->ResetMotion();
	// Nor may a burning exhaust outlive the jump: all six of its levels go to 0 at once, so the nozzle and its halo
	// drop to the idle glow, the plume hides, and the old haze sprites and light motes are cleared and their systems
	// restart where the ship now is.
	ExhaustFx->ResetExhaust();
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

void ASKKBShipPawn::PostLoad()
{
	Super::PostLoad();
	// A Blueprint saved before the tuning asset still carries its built-in tuning subobject, and its Tuning points at
	// it: loading brings the subobject back as an orphan outside any package, and the ship would fly it silently.
	if (Tuning && !Tuning->IsAsset() && Tuning.Get() != GetDefault<USKKBShipTuning>())
	{
		UE_LOG(LogSKKBShip, Warning,
			TEXT("%s: Tuning is %s, not an asset (a Blueprint saved before the tuning asset?); point it at DA_SKKBShipTuning"),
			*GetName(), *Tuning->GetPathName());
	}
}

void ASKKBShipPawn::ResolveTuningFallback()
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
		Tuning = GetMutableDefault<USKKBShipTuning>();
		if (!bWarnedNoTuning)
		{
			bWarnedNoTuning = true;
			if (World->WorldType == EWorldType::PIE)
			{
				UE_LOG(LogSKKBShip, Warning,
					TEXT("%s has no Tuning asset; flying the USKKBShipTuning class defaults"), *GetName());
			}
			else
			{
				UE_LOG(LogSKKBShip, Log,
					TEXT("%s has no Tuning asset; flying the USKKBShipTuning class defaults"), *GetName());
			}
		}
		return;
	}

	// A teammate's plain UFlightControlTuning is flown for Body and Control, but it has none of the game's size
	// numbers (or effects): those stay the class defaults.
	if (!Tuning->IsA<USKKBShipTuning>() && !bWarnedNotASKKBTuning)
	{
		bWarnedNotASKKBTuning = true;
		UE_LOG(LogSKKBShip, Warning,
			TEXT("%s flies %s, which is not a USKKBShipTuning: size and effects use the class defaults"),
			*GetName(), *Tuning->GetPathName());
	}
}

void ASKKBShipPawn::OnConstruction(const FTransform& Transform)
{
	// Before the plugin's construction reads Body and Control: a ship with no tuning must fly the game's numbers.
	ResolveTuningFallback();
	Super::OnConstruction(Transform);

	// The model, the collision scale and the attach points all come from the numbers, so a Blueprint only sets the
	// model mesh; its Tuning asset (or the class-default fallback) supplies the rest.
	ApplyShipTuning();
	PickupSphere->SetVisibility(bDrawPickupSphere);
}

void ASKKBShipPawn::SpawnCargoRing()
{
	USceneComponent* Point = GetAttachPoint(ESKKBAttachPoint::CargoRing);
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

const USKKBShipTuning* ASKKBShipPawn::GetShipNumbers() const
{
	// A plain UFlightControlTuning (another team's tuning asset) has none of the size numbers; the game's defaults
	// are what the ship falls back to until the asset is migrated to a USKKBShipTuning.
	if (const USKKBShipTuning* Numbers = Cast<USKKBShipTuning>(Tuning))
	{
		return Numbers;
	}
	return GetDefault<USKKBShipTuning>();
}

UFlightControlTuning* ASKKBShipPawn::GetTuningForEdit() const
{
	// Class defaults (the fallback or any other CDO/archetype) are read-only. A tuning that is not an asset can only
	// be a pre-#28 Blueprint's orphan subobject: writing it would dirty the Blueprint's package, not the tuning asset
	// (PostLoad warns about it). Only a real asset is offered to skkb.Tune.
	if (!Tuning || IsFlyingClassDefaults() || Tuning->IsTemplate() || !Tuning->IsAsset())
	{
		return nullptr;
	}
	return Tuning.Get();
}

bool ASKKBShipPawn::IsFlyingClassDefaults() const
{
	return Tuning.Get() == GetDefault<USKKBShipTuning>();
}

bool ASKKBShipPawn::RefreshTuningIfChanged()
{
	// A game-world ship's Tuning can be cleared at runtime (a probe, a Blueprint); restore the class-default
	// fallback before comparing, or the plugin would fly its own Body/Control defaults while the sizes stay game ones.
	ResolveTuningFallback();
	const USKKBShipTuning* Numbers = Cast<USKKBShipTuning>(Tuning.Get());
	const uint32 Version = Numbers ? Numbers->GetEditVersion() : 0;
	if (AppliedTuning.Get() == Tuning.Get() && AppliedEditVersion == Version)
	{
		return false;
	}
	ApplyShipTuning();
	return true;
}

USceneComponent* ASKKBShipPawn::ResolveAttachParent(const ESKKBAttachPoint Point) const
{
	switch (SKKBAttachPoints::GetParent(Point))
	{
	case ESKKBAttachParent::Body:
		return GetBody();
	case ESKKBAttachParent::WingLeft:
		return ShipWingLeftMesh ? ShipWingLeft.Get() : GetVisualRoot();
	case ESKKBAttachParent::WingRight:
		return ShipWingRightMesh ? ShipWingRight.Get() : GetVisualRoot();
	case ESKKBAttachParent::Visual:
	default:
		return GetVisualRoot();
	}
}

UStaticMeshComponent* ASKKBShipPawn::GetPartComponent(const ESKKBShipPart Part) const
{
	switch (Part)
	{
	case ESKKBShipPart::Hull:
		return ShipModel;
	case ESKKBShipPart::WingLeft:
		return ShipWingLeft;
	case ESKKBShipPart::WingRight:
		return ShipWingRight;
	case ESKKBShipPart::DishBase:
		return ShipDishBase;
	case ESKKBShipPart::Dish:
		return ShipDish;
	default:
		return nullptr;
	}
}

UStaticMesh* ASKKBShipPawn::GetPartMesh(const ESKKBShipPart Part) const
{
	switch (Part)
	{
	case ESKKBShipPart::Hull:
		return ShipModelMesh;
	case ESKKBShipPart::WingLeft:
		return ShipWingLeftMesh;
	case ESKKBShipPart::WingRight:
		return ShipWingRightMesh;
	case ESKKBShipPart::DishBase:
		return ShipDishBaseMesh;
	case ESKKBShipPart::Dish:
		return ShipDishMesh;
	default:
		return nullptr;
	}
}

FTransform ASKKBShipPawn::FindSocketTransform(const UStaticMesh* Mesh, const FName Socket)
{
	const UStaticMeshSocket* Found = Mesh ? Mesh->FindSocket(Socket) : nullptr;
	// The socket's transform is in the mesh's own frame, which is the frame the part hangs in.
	return Found ? FTransform(Found->RelativeRotation, Found->RelativeLocation, Found->RelativeScale) : FTransform::Identity;
}

FTransform ASKKBShipPawn::ComputePartRestTransformInHull(const ESKKBShipPart Part) const
{
	switch (Part)
	{
	case ESKKBShipPart::Hull:
		return FTransform::Identity;
	case ESKKBShipPart::WingLeft:
		return FindSocketTransform(ShipModelMesh, WingLeft);
	case ESKKBShipPart::WingRight:
		return FindSocketTransform(ShipModelMesh, WingRight);
	case ESKKBShipPart::DishBase:
		return FindSocketTransform(ShipModelMesh, DishBase);
	case ESKKBShipPart::Dish:
		// A transform's product applies the left operand first: the dish's socket on the dish base (dish -> base),
		// then the dish base's socket on the hull (base -> hull). Without a dish base mesh the dish sits at the dish
		// base's origin.
		return FindSocketTransform(ShipDishBaseMesh, Dish) * FindSocketTransform(ShipModelMesh, DishBase);
	default:
		return FTransform::Identity;
	}
}

FTransform ASKKBShipPawn::ComputePartRestTransform(const ESKKBShipPart Part) const
{
	return ComputePartRestTransformInHull(Part) * ComputeModelTransform();
}

FBoxSphereBounds ASKKBShipPawn::ComputeModelLocalBounds() const
{
	FBoxSphereBounds Bounds(ForceInit);
	bool bSeeded = false;
	const auto Add = [&Bounds, &bSeeded](const UStaticMesh* Mesh, const FTransform& InHull)
	{
		if (!Mesh)
		{
			return;
		}
		// The hull's own frame needs no transform, and taking its bounds unstirred keeps the hull-only model exact.
		const FBoxSphereBounds PartBounds = InHull.Equals(FTransform::Identity)
			? Mesh->GetBounds()
			: Mesh->GetBounds().TransformBy(InHull);
		// Seeded from the first mesh with bounds, never from an empty origin bound.
		if (bSeeded)
		{
			Bounds = Bounds + PartBounds;
		}
		else
		{
			Bounds = PartBounds;
			bSeeded = true;
		}
	};

	Add(ShipModelMesh, FTransform::Identity);
	Add(ShipWingLeftMesh, ComputePartRestTransformInHull(ESKKBShipPart::WingLeft));
	Add(ShipWingRightMesh, ComputePartRestTransformInHull(ESKKBShipPart::WingRight));
	Add(ShipDishBaseMesh, ComputePartRestTransformInHull(ESKKBShipPart::DishBase));
	Add(ShipDishMesh, ComputePartRestTransformInHull(ESKKBShipPart::Dish));
	return Bounds;
}

FTransform ASKKBShipPawn::ComputeModelTransform() const
{
	const USKKBShipTuning* Numbers = GetShipNumbers();
	const FBoxSphereBounds Bounds = ComputeModelLocalBounds();
	// The model is whatever has bounds, not the hull alone: an empty hull with a part on it still has something to
	// measure and scale. The hull-only case is the hull's bounds as before, and nothing with bounds is identity.
	if (!Numbers || Bounds.SphereRadius <= 0.0)
	{
		return FTransform::Identity;
	}

	const double Scale = Numbers->ModelRadiusM > 0.f
		? static_cast<double>(Numbers->ModelRadiusM) * 100.0 / Bounds.SphereRadius // m to the bounds' cm
		: 1.0;
	const FRotator Rotation(0.f, Numbers->ModelYawDeg, 0.f);
	// Turn and scale the whole model's bounds centre onto the pivot, as the setup script did, so the anchors
	// measure the model where it actually is.
	const FVector Translation = -Rotation.RotateVector(Bounds.Origin * Scale);
	return FTransform(Rotation, Translation, FVector(Scale));
}

void ASKKBShipPawn::WarnIfPartSocketMissing(const ESKKBShipPart Part)
{
	if (bWarnedMissingPartSocket)
	{
		return;
	}
	const UStaticMesh* PartMesh = GetPartMesh(Part);
	if (!PartMesh)
	{
		// An empty part misses no socket: it is hidden and stays at its parent's origin silently.
		return;
	}
	const UStaticMesh* ParentMesh = nullptr;
	FName Socket = NAME_None;
	switch (Part)
	{
	case ESKKBShipPart::WingLeft:
		ParentMesh = ShipModelMesh;
		Socket = WingLeft;
		break;
	case ESKKBShipPart::WingRight:
		ParentMesh = ShipModelMesh;
		Socket = WingRight;
		break;
	case ESKKBShipPart::DishBase:
		ParentMesh = ShipModelMesh;
		Socket = DishBase;
		break;
	case ESKKBShipPart::Dish:
		ParentMesh = ShipDishBaseMesh;
		Socket = Dish;
		break;
	default:
		return;
	}
	// Without a parent mesh there is no socket to miss: the part sits at the parent component's origin.
	if (ParentMesh && !ParentMesh->FindSocket(Socket))
	{
		bWarnedMissingPartSocket = true;
		UE_LOG(LogSKKBShip, Warning, TEXT("%s: %s has no %s socket on %s; it sits at its parent's origin"),
			*GetName(), *PartMesh->GetName(), *Socket.ToString(), *ParentMesh->GetName());
	}
}

float ASKKBShipPawn::ComputeBodyScale() const
{
	const USKKBShipTuning* Numbers = GetShipNumbers();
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
			UE_LOG(LogSKKBShip, Warning,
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

void ASKKBShipPawn::ApplyShipTuning()
{
	ShipModel->SetStaticMesh(ShipModelMesh);

	// The parts show their authored meshes; an empty part is hidden and stays out of the model's bounds. The
	// visibility does not propagate: an empty dish base must not hide a dish that has a mesh.
	for (const ESKKBShipPart Part : { ESKKBShipPart::WingLeft, ESKKBShipPart::WingRight,
		ESKKBShipPart::DishBase, ESKKBShipPart::Dish })
	{
		UStaticMeshComponent* Component = GetPartComponent(Part);
		UStaticMesh* Mesh = GetPartMesh(Part);
		Component->SetStaticMesh(Mesh);
		Component->SetVisibility(Mesh != nullptr, false);
		WarnIfPartSocketMissing(Part);
	}

	// The glow slots live on the meshes just set: put a dynamic instance on each and write the tuning's intensities.
	// In an editor world this does nothing, so the viewport shows the material instances' preview intensity.
	Glow->ApplyGlow();
	// ApplyGlow has just relit the engine's thruster instance with its own intensity; the exhaust puts its last frame
	// back on top, so a begun ship shows the nozzle's idle glow at throttle 0 even while paused and no tick can correct
	// the write.
	if (ExhaustFx && ExhaustFx->HasBegunPlay())
	{
		ExhaustFx->ReapplyFrame();
	}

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
	const FTransform ModelTransform = ComputeModelTransform();
	ShipModel->SetRelativeTransform(ModelTransform);
	// A changed model transform moves both wing reference points in one frame (a size, yaw or tuning edit). A part's
	// rest transform can change without it (a swapped part mesh or socket), and a wing mesh's bounds origin moves its
	// reference point even when the socket and the union box stay the same. Each is tracked so any of them drops the
	// measurement: without that the jump reads as a huge acceleration and pins the wings at their stop. The angles,
	// the radar and (for a fresh construction) the empty history are left alone.
	bool bMeasurementMoved = bHasAppliedModelTransform && !AppliedModelTransform.Equals(ModelTransform, 1e-3f);
	AppliedPartRestTransforms.SetNum(static_cast<int32>(ESKKBShipPart::Count));
	for (int32 Index = 0; Index < AppliedPartRestTransforms.Num(); ++Index)
	{
		const FTransform Rest = ComputePartRestTransform(static_cast<ESKKBShipPart>(Index));
		bMeasurementMoved |= bHasAppliedModelTransform && !Rest.Equals(AppliedPartRestTransforms[Index], 1e-3f);
		AppliedPartRestTransforms[Index] = Rest;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// The wing's reference point as the motion component measures it, in the visual root's frame: its rest
		// transform times the wing mesh's bounds origin.
		const ESKKBShipPart Wing = Side == 0 ? ESKKBShipPart::WingLeft : ESKKBShipPart::WingRight;
		const UStaticMesh* WingMesh = GetPartMesh(Wing);
		const FVector ReferenceCm = WingMesh
			? ComputePartRestTransform(Wing).TransformPosition(WingMesh->GetBounds().Origin)
			: FVector::ZeroVector;
		bMeasurementMoved |= bHasAppliedModelTransform && !ReferenceCm.Equals(AppliedWingReferencePointsCm[Side], 1e-3);
		AppliedWingReferencePointsCm[Side] = ReferenceCm;
	}
	if (ModelMotion && bMeasurementMoved)
	{
		ModelMotion->ResetMeasurement();
	}
	AppliedModelTransform = ModelTransform;
	bHasAppliedModelTransform = true;

	ApplyAttachPoints();

	// What was applied just now, so Tick's RefreshTuningIfChanged notices an asset edit or a swap. USKKBShipTuning
	// owns GroundClearance itself (it follows CollisionRadiusM), so the ship never writes it.
	AppliedTuning = Tuning.Get();
	const USKKBShipTuning* Numbers = Cast<USKKBShipTuning>(Tuning.Get());
	AppliedEditVersion = Numbers ? Numbers->GetEditVersion() : 0;

	if (HasActorBegunPlay()) RefreshWorldBoundary();
}

void ASKKBShipPawn::Tick(float DeltaSeconds)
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
		for (const FWorldBoundaryContact& Contact : Contacts)
		{
			if (BoundaryVisual) BoundaryVisual->StartRipple(Contact.Point);
			// The boundary is not a body contact, so the ship's OnContact never sees it: the ride takes its hit here.
			// This runs after the rider's step (inside Super::Tick), so the ride handles the hit on its next step.
			if (ExpresswayRider) ExpresswayRider->NotifyHit();
		}
	}
	PickUpCargoInSphere();

#if ENABLE_DRAW_DEBUG
	if (SKKBShipConsole::CVarShowAttachPoints.GetValueOnGameThread() != 0)
	{
		DrawAttachPoints();
	}
	PickupSphere->SetVisibility(bDrawPickupSphere || SKKBShipConsole::CVarShowPickupSphere.GetValueOnGameThread() != 0);
#else
	PickupSphere->SetVisibility(bDrawPickupSphere);
#endif
}

void ASKKBShipPawn::PickUpCargoInSphere()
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

USceneComponent* ASKKBShipPawn::GetAttachPoint(const ESKKBAttachPoint Point) const
{
	if (Point >= ESKKBAttachPoint::Count)
	{
		return nullptr;
	}
	// A hash lookup by the point's name: the components are default subobjects, so the name is their identity in the
	// Blueprint's data and on every spawned ship.
	return Cast<USceneComponent>(
		const_cast<ASKKBShipPawn*>(this)->GetDefaultSubobjectByName(SKKBAttachPoints::GetPointName(Point)));
}

FTransform ASKKBShipPawn::GetAttachPointTransform(const ESKKBAttachPoint Point) const
{
	const USceneComponent* Component = GetAttachPoint(Point);
	return Component ? Component->GetComponentTransform() : FTransform::Identity;
}

FBox ASKKBShipPawn::GetModelBox() const
{
	const FBoxSphereBounds Bounds = ComputeModelLocalBounds();
	// The measured model, not the hull alone: an empty hull with a part on it still has a box the anchors can use.
	return Bounds.SphereRadius > 0.0 ? Bounds.GetBox().TransformBy(ComputeModelTransform()) : FBox(ForceInit);
}

FVector ASKKBShipPawn::ComputeAttachPointLocation(const ESKKBAttachPoint Point) const
{
	bool bMirrored = false;
	const FSKKBAttachPointSpec* Spec = SKKBAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec)
	{
		return FVector::ZeroVector;
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	const FVector OffsetM = Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector);
	// The table is in metres; the world is in centimetres.
	FVector Location = SKKBAttachPoints::GetAnchorLocation(Spec->Anchor, GetModelBox()) + OffsetM * 100.0;
	if (bMirrored)
	{
		Location.Y = -Location.Y;
	}
	return Location;
}

bool ASKKBShipPawn::NudgeAttachPoint(const ESKKBAttachPoint Point, const FVector& DeltaM)
{
	bool bMirrored = false;
	const FSKKBAttachPointSpec* Spec = SKKBAttachPoints::FindSpec(Point, &bMirrored);
	if (!Spec || !GetAttachPoint(Point))
	{
		return false;
	}
	AttachPointNudgesM.FindOrAdd(Spec->Point) += bMirrored ? FVector(DeltaM.X, -DeltaM.Y, DeltaM.Z) : DeltaM;
	ApplyAttachPoints();
	return true;
}

FString ASKKBShipPawn::DescribeAttachPointRow(const ESKKBAttachPoint Point) const
{
	const FSKKBAttachPointSpec* Spec = SKKBAttachPoints::FindSpec(Point);
	if (!Spec)
	{
		return FString();
	}
	const FVector* Nudge = AttachPointNudgesM.Find(Spec->Point);
	return SKKBAttachPoints::FormatRow(*Spec, Spec->OffsetM + (Nudge ? *Nudge : FVector::ZeroVector));
}

void ASKKBShipPawn::ApplyAttachPoints()
{
	const float Scale = ComputeBodyScale();
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
	{
		const ESKKBAttachPoint Point = static_cast<ESKKBAttachPoint>(Index);
		USceneComponent* Component = GetAttachPoint(Point);
		if (!Component)
		{
			continue;
		}
		// The point hangs on the wing whose mesh makes it real, or on the visual root without one. SetupAttachment is
		// only for the constructor (a point may already be in a parent's AttachChildren); an instance reattaches.
		USceneComponent* Parent = ResolveAttachParent(Point);
		if (Parent && Component->GetAttachParent() != Parent)
		{
			Component->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
			Parent = Component->GetAttachParent();
		}
		// ComputeAttachPointLocation measures the ship in its own unscaled frame (cm); the point keeps that place and
		// its upright rest rotation wherever it hangs.
		const FVector Location = ComputeAttachPointLocation(Point);
		if (Parent == ShipWingLeft || Parent == ShipWingRight)
		{
			// Relative to the wing's rest transform, not its current one: the wing's swing still carries the point,
			// and the point stays upright in the ship's frame at rest.
			const ESKKBShipPart Wing = Parent == ShipWingLeft ? ESKKBShipPart::WingLeft : ESKKBShipPart::WingRight;
			Component->SetRelativeTransform(FTransform(FQuat::Identity, Location).GetRelativeTransform(ComputePartRestTransform(Wing)));
			continue;
		}
		// A point on the scaled body divides that scale out again (so it keeps its position and world scale 1); one
		// on the visual root sits there already.
		const bool bOnBody = Parent == GetBody();
		Component->SetRelativeLocation(bOnBody ? Location / Scale : Location);
		Component->SetRelativeRotation(FRotator::ZeroRotator);
		Component->SetRelativeScale3D(bOnBody ? FVector(1.0 / Scale) : FVector::OneVector);
	}
}

void ASKKBShipPawn::DrawAttachPoints() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
	{
		if (const USceneComponent* Component = GetAttachPoint(static_cast<ESKKBAttachPoint>(Index)))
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
				SKKBAttachPoints::GetPointName(static_cast<ESKKBAttachPoint>(Index)).ToString(), nullptr,
				FColor::Yellow, 0.0f, true, 1.0f);
		}
	}
#endif
}

ASKKBShipPawn* ASKKBShipPawn::GetPlayerShip(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	return PlayerController ? Cast<ASKKBShipPawn>(PlayerController->GetPawn()) : nullptr;
}

AStellarSystemActor* ASKKBShipPawn::GetNearestStellarSystem() const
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

float ASKKBShipPawn::GetDistanceToSystemCentreM() const
{
	const AStellarSystemActor* System = GetNearestStellarSystem();

	// The HUD reads metres, like the rest of the gameplay-facing values; the world is in centimetres.
	const FVector Centre = System ? System->GetActorLocation() : FVector::ZeroVector;
	return static_cast<float>(FVector::Dist(GetActorLocation(), Centre) / 100.0);
}

void ASKKBShipPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// The plugin binds the flight on this component first; the modules go on top, so their contexts can take
	// keys the flight does not use or take keys from it.
	BindModuleInput(Cast<UEnhancedInputComponent>(PlayerInputComponent));

#if !UE_BUILD_SHIPPING
	PlayerInputComponent->BindKey(EKeys::Hyphen, IE_Pressed, this, &ASKKBShipPawn::DebugRemoveLastCargo);
	PlayerInputComponent->BindKey(EKeys::Equals, IE_Pressed, this, &ASKKBShipPawn::DebugAddCargo);
#endif
}

#if !UE_BUILD_SHIPPING
void ASKKBShipPawn::DebugAddCargo()
{
	if (CargoRing)
	{
		CargoRing->AddCargo(1);
	}
}

void ASKKBShipPawn::DebugRemoveLastCargo()
{
	if (CargoRing)
	{
		CargoRing->RemoveCargoAt(CargoRing->GetHeldCount() - 1);
	}
}
#endif

void ASKKBShipPawn::NotifyControllerChanged()
{
	// APawn::NotifyControllerChanged ends by storing the new controller in PreviousController, so keep the old one
	// before Super updates it. Super also adds the plugin's flight context to the new controller.
	AController* const OldController = PreviousController;

	Super::NotifyControllerChanged();

	UEnhancedInputLocalPlayerSubsystem* const OldSubsystem = GetInputSubsystemForController(OldController);
	UEnhancedInputLocalPlayerSubsystem* const NewSubsystem = GetLocalPlayerInputSubsystem();
	for (const FSKKBShipInputContext& InputContext : GetModuleInputContexts())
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

void ASKKBShipPawn::RegisterModule(USKKBShipModuleComponent* Module)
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
		for (const FSKKBShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && !Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->AddMappingContext(InputContext.Context, InputContext.Priority);
			}
		}
	}
}

void ASKKBShipPawn::UnregisterModule(USKKBShipModuleComponent* Module)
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
		for (const FSKKBShipInputContext& InputContext : Module->InputContexts)
		{
			if (InputContext.Context && Subsystem->HasMappingContext(InputContext.Context))
			{
				Subsystem->RemoveMappingContext(InputContext.Context);
			}
		}
	}
}

void ASKKBShipPawn::BindModuleInput(UEnhancedInputComponent* Input)
{
	if (!Input)
	{
		return;
	}
	// BindForShip is a BlueprintNativeEvent: a module's binding can register or unregister modules and reallocate
	// Modules, so bind from a copy, the way NotifyControllerChanged's loop reads GetModuleInputContexts(). A module
	// bound earlier may have unregistered one of the copy's entries; binding it would keep it bound after it left
	// the ship.
	const TArray<TObjectPtr<USKKBShipModuleComponent>> Binding = Modules;
	for (const TObjectPtr<USKKBShipModuleComponent>& Module : Binding)
	{
		if (Module && Modules.Contains(Module))
		{
			Module->BindForShip(Input);
		}
	}
}

TArray<FSKKBShipInputContext> ASKKBShipPawn::GetModuleInputContexts() const
{
	TArray<FSKKBShipInputContext> Contexts;
	for (const TObjectPtr<USKKBShipModuleComponent>& Module : Modules)
	{
		if (Module)
		{
			Contexts.Append(Module->InputContexts);
		}
	}
	return Contexts;
}

bool ASKKBShipPawn::IsInputContextActive(const UInputMappingContext* Context) const
{
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = GetLocalPlayerInputSubsystem();
	return Context && Subsystem && Subsystem->HasMappingContext(Context);
}

UEnhancedInputLocalPlayerSubsystem* ASKKBShipPawn::GetLocalPlayerInputSubsystem() const
{
	return GetInputSubsystemForController(Controller);
}
