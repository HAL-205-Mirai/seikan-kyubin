#include "Ship/SKKBShipPawn.h"

#include "Audio/SKKBShipSfxComponent.h"
#include "Audio/SKKBSfx.h"
#include "Camera/CameraComponent.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoSourceActor.h"
#include "Cargo/CargoTargetingComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Presentation/CargoHandoverFxComponent.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Ship/CarriedCargoVisualComponent.h"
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
#include "FlightCoreMath.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeLock.h"
#include "PhysicsEngine/BodySetup.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PBDRigidsSolver.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/DriftCharge/SKKBDriftChargeComponent.h"
#include "Ship/Exhaust/SKKBDriftBoostComponent.h"
#include "Ship/GateBubble/SKKBGateBubbleComponent.h"
#include "Ship/Exhaust/SKKBExhaustFlameComponent.h"
#include "Ship/SKKBPlanetContact.h"
#include "Ship/SKKBShipContactCallback.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipLightRigComponent.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipReasons.h"
#include "Ship/SKKBSpeedFxComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "Stellar/StellarCollision.h"
#include "Stellar/StellarSystemActor.h"
#include "UObject/ConstructorHelpers.h"
#include "World/WorldBoundaryActor.h"
#include "World/WorldBoundaryMath.h"
#include "World/WorldBoundaryVisualComponent.h"

// The game side of the planet contact. Behind a pointer in the header, so the pawn's header does not need the helpers' types.
struct FSKKBPlanetContactGameState
{
	SKKBPlanetContact::FTracker Tracker;
#if SKKB_PLANET_CONTACT_DEV_TOOLS
	SKKBShipContact::FAlignmentLog Alignment;
#endif
};

namespace
{
	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystemForController(const AController* Controller)
	{
		const APlayerController* PC = Cast<APlayerController>(Controller);
		return PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	}

	// The default subobject name of a part's shadow-only copy; ApplyShipTuning finds the copy by it.
	FName ShadowCopyName(const UStaticMeshComponent& Part)
	{
		return FName(*(Part.GetName() + TEXT("ShadowCopy")));
	}

	// Whether the world has anything planet contact could act on. A ship whose body cannot give the contact callback its
	// sphere only has something to report when there is a planet or a star to touch.
	bool WorldHasStellarBodies(const UWorld& World)
	{
		for (const APlanet* Planet : TActorRange<APlanet>(&World))
		{
			if (Planet) return true;
		}
		for (const AStar* Star : TActorRange<AStar>(&World))
		{
			if (Star) return true;
		}
		return false;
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
	// Ignore stellar bodies: the ship's sim callback resolves planet contact (#70); this makes the body profile Custom.
	Body->SetCollisionResponseToChannel(StellarCollision::Channel, ECR_Ignore);
	// Visual only, like the plugin's VisualMesh: the body carries the collision and the mass.
	ShipModel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShipModel->SetGenerateOverlapEvents(false);
	// Channel 0 takes the stars like the rest of the world; channel 1 takes only the ship's own light rig. The menu
	// studio lights (channel 2) never light the ship: see ShadowCopies.
	ShipModel->LightingChannels.bChannel1 = true;

	// The numbers live in the USKKBShipTuning asset that Tuning points at; the game's class defaults are the
	// fallback a game-world ship gets when Tuning is empty (ResolveTuningFallback).

	// The score and combo system rides on every SKKB ship; it finds its tuning through the game config.
	ScoreComponent = CreateDefaultSubobject<USKKBScoreComponent>(TEXT("ScoreComponent"));

	TargetingComponent = CreateDefaultSubobject<UCargoTargetingComponent>(TEXT("TargetingComponent"));
	CargoHold = CreateDefaultSubobject<UCargoHoldComponent>(TEXT("CargoHold"));
	CarriedCargoVisual = CreateDefaultSubobject<UCarriedCargoVisualComponent>(TEXT("CarriedCargoVisual"));
	CargoHandoverMotion = CreateDefaultSubobject<UCargoHandoverMotionComponent>(TEXT("CargoHandoverMotion"));
	CargoHandoverFx = CreateDefaultSubobject<UCargoHandoverFxComponent>(TEXT("CargoHandoverFx"));
	ShipSfx = CreateDefaultSubobject<USKKBShipSfxComponent>(TEXT("ShipSfx"));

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

	TunnelFx =CreateDefaultSubobject<USKKBTunnelFxComponent>(TEXT("TunnelFx"));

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
		Part->LightingChannels.bChannel1 = true;
		Part->SetVisibility(false, false);
	}

	// A light draws the shadow of a caster on one of its channels only. Each part has a hidden copy on channels 1 and 2
	// that casts for the rig's key and the menu's key, and the part itself casts nothing: a star's point light is too
	// far away to resolve a part, and its shadow of the ship lands on the ship as blocks. The copy hangs on its part to
	// follow the wings and the dish; ApplyShipTuning gives it the part's mesh.
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
	{
		UStaticMeshComponent* Part = GetPartComponent(static_cast<ESKKBShipPart>(Index));
		Part->SetCastShadow(false);
		UStaticMeshComponent* Copy = CreateDefaultSubobject<UStaticMeshComponent>(ShadowCopyName(*Part));
		Copy->SetupAttachment(Part);
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetGenerateOverlapEvents(false);
		Copy->LightingChannels.bChannel0 = false;
		Copy->LightingChannels.bChannel1 = true;
		Copy->LightingChannels.bChannel2 = true;
		Copy->SetVisibility(false, false);
		Copy->bCastHiddenShadow = true;
		Copy->bAffectDynamicIndirectLighting = false;
		Copy->bAffectDistanceFieldLighting = false;
	}

	LightRig = CreateDefaultSubobject<USKKBShipLightRigComponent>(TEXT("LightRig"));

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
	// glow, and the motion component ticks itself. The exhaust makes its parts only on a hull whose mesh has an
	// M_Thruster slot (RefreshFromShip), so an engine-cube fallback gets none.
	ModelMotion = CreateDefaultSubobject<USKKBShipModelMotionComponent>(TEXT("ModelMotion"));
	Glow = CreateDefaultSubobject<USKKBShipGlowComponent>(TEXT("Glow"));
	Exhaust = CreateDefaultSubobject<USKKBExhaustFlameComponent>(TEXT("Exhaust"));
	DriftBoost = CreateDefaultSubobject<USKKBDriftBoostComponent>(TEXT("DriftBoost"));
	DriftCharge = CreateDefaultSubobject<USKKBDriftChargeComponent>(TEXT("DriftCharge"));
	GateBubble = CreateDefaultSubobject<USKKBGateBubbleComponent>(TEXT("GateBubble"));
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
	// Apply the numbers unconditionally, not through the edit-version check, so BeginPlay never depends on how the
	// actor reached the game world: a PIE duplicate starts with an empty applied record and would apply anyway, while
	// the same actor carried over from an editor world (as the placed-ship test does) keeps its record and would not.
	// A second apply on a ship whose construction already applied the numbers is an idempotent pass.
	ApplyShipTuning();
	OnReset.AddDynamic(this, &ASKKBShipPawn::ResetBoundaryWarning);
	RefreshWorldBoundary();
	SpawnCargoRing();
	SpawnTransform = GetActorTransform();
	Progression = USKKBProgressionComponent::Get(this);
	if (Progression.IsValid())
	{
		Progression->OnProgressionChanged.AddUObject(this, &ASKKBShipPawn::ApplyProgression);
		ApplyProgression();
	}
}

void ASKKBShipPawn::ApplyProgression()
{
	if (const USKKBProgressionComponent* Round = Progression.Get())
	{
		SetControlScale(Round->GetUpgradeValue(EShipUpgrade::MaxSpeed, 1.f), Round->GetUpgradeValue(EShipUpgrade::Afterburner, 1.f),
			Round->GetUpgradeValue(EShipUpgrade::Turning, 1.f));
		if (CargoRing)
		{
			CargoRing->SetUpgradedCapacity(Round->GetCargoCapacity(0));
		}
	}
}

void ASKKBShipPawn::ResetToSpawn()
{
	ResetTo(SpawnTransform);
}

bool ASKKBShipPawn::EnsureContactCallback()
{
	if (ContactCallback) return true;
	FPhysScene* Scene = GetWorld()->GetPhysicsScene();
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!Solver) return false;
	ContactCallback = Solver->CreateAndRegisterSimCallbackObject_External<FSKKBShipContactCallback>();
	PlanetContactState = MakeShared<FSKKBPlanetContactGameState>();
	// StartPhysics fires this after every pre-physics tick (the planets and stars have moved) and before it submits the
	// advance, so the sample is taken after the bodies' move, whenever they were spawned or rebuilt this frame.
	PhysScenePreTickHandle = Scene->OnPhysScenePreTick.AddUObject(this, &ASKKBShipPawn::HandlePhysScenePreTick);
	return true;
}

void ASKKBShipPawn::HandlePhysScenePreTick(FPhysScene_Chaos* Scene, float DeltaSeconds)
{
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!ContactCallback || !PlanetContactState || !Solver) return;
	// The sim time at the end of this game frame, on the clock the callback's GetSimTime_Internal() counts: the time the
	// solver has already been given (GetExternalTime_External), plus its fixed-step remainder (GetAccumulatedTime), plus
	// the frame this pre-tick is about to submit.
	const double SampleTime = Solver->GetMarshallingManager().GetExternalTime_External()
		+ Solver->GetAccumulatedTime() + DeltaSeconds;
	// DeltaSeconds is the physics delta, clamped by the engine; the world's delta is the game frame the planets moved by.
	SKKBShipContact::FSnapshot Snapshot;
	SKKBPlanetContact::Collect(*GetWorld(), DeltaSeconds, GetWorld()->GetDeltaSeconds(), SampleTime,
		PlanetContactState->Tracker, Snapshot);
#if SKKB_PLANET_CONTACT_DEV_TOOLS
	if (SKKBShipContact::IsAlignmentLogEnabled())
	{
		if (const TOptional<SKKBShipContact::FAlignmentReport> Report = PlanetContactState->Alignment.Add(Snapshot))
		{
			UE_LOG(LogSKKBShip, Log, TEXT("%s: planet contact alignment: worst %.3f cm (token %u, %.1f cm/s) over %d comparisons in %.2f s"),
				*GetName(), Report->WorstErrorCm, Report->WorstToken, Report->WorstSpeedCmS, Report->Samples, Report->WindowS);
		}
	}
#endif
	ContactCallback->SetBodies(GetShipNumbers()->GetPlanetContactParams(), MoveTemp(Snapshot), SKKBShipContact::IsBodyStageEnabled());
}

// The ship's single collision sphere, for both stages of the contact callback. RefreshWorldBoundary runs it every Tick,
// so a ship whose body has no usable sphere (no mesh, a box, a scaled-unevenly body) logs "planet contact disabled" at
// Error once, but only in a world whose actors are initialized for play and that has a planet or a star
// (WorldHasStellarBodies). A bare-world spec that initializes its actors and spawns a
// planet or a star next to a ship without a single-sphere body (/Game/Ship/SM_SKKBShipCollision) therefore gets an
// Error, and the automation runner fails it: give such a ship the collision mesh, or expect the error.
bool ASKKBShipPawn::GetCollisionSphere(Chaos::FPhysicsObjectHandle& OutObject, SKKBShipContact::FShipSphere& OutSphere,
	const TCHAR*& OutError) const
{
	const UStaticMesh* Mesh = Body->GetStaticMesh();
	const UBodySetup* Setup = Mesh ? Mesh->GetBodySetup() : nullptr;
	const FVector Scale = Body->GetComponentScale();
	if (!Setup || Setup->AggGeom.GetElementCount() != 1 || Setup->AggGeom.SphereElems.Num() != 1
		|| Setup->CollisionTraceFlag == CTF_UseComplexAsSimple || !Body->IsSimulatingPhysics()
		|| Scale.ContainsNaN() || Scale.X <= 0.0 || !FMath::IsNearlyEqual(Scale.X, Scale.Y) || !FMath::IsNearlyEqual(Scale.X, Scale.Z))
	{
		OutError = TEXT("requires a uniformly scaled simulated body with one simple sphere");
		return false;
	}
	const FKSphereElem& Sphere = Setup->AggGeom.SphereElems[0];
	if (Sphere.GetCollisionEnabled() == ECollisionEnabled::NoCollision || Sphere.GetCollisionEnabled() == ECollisionEnabled::QueryOnly)
	{
		OutError = TEXT("collision sphere has no physics collision");
		return false;
	}
	const double Radius = Sphere.Radius * Scale.X;
	if (Sphere.Center.ContainsNaN() || !FMath::IsFinite(Radius) || Radius < 0.0)
	{
		OutError = TEXT("has an invalid collision sphere");
		return false;
	}
	Chaos::FPhysicsObjectHandle Object = Body->GetPhysicsObjectByName(NAME_None);
	if (!Object)
	{
		OutError = TEXT("could not access the physics body");
		return false;
	}
	OutObject = Object;
	OutSphere.Offset = Sphere.Center * Scale.X;
	OutSphere.RadiusCm = Radius;
	return true;
}

bool ASKKBShipPawn::ShouldPresentBoundaryWarning() const
{
	return bBoundaryWarningActive && SKKBSfx::IsInGameplayView(this);
}

void ASKKBShipPawn::ResetBoundaryWarning()
{
	bBoundaryWarningActive = false;
}

void ASKKBShipPawn::RefreshWorldBoundary()
{
	if (!EnsureContactCallback())
	{
		bBoundaryWarningActive = false;
		return;
	}

	// The ship's sphere: both stages of the contact callback act on it, so the callback has the ship whenever the sphere
	// is usable, with or without a boundary actor.
	Chaos::FPhysicsObjectHandle Object = nullptr;
	SKKBShipContact::FShipSphere Sphere;
	const TCHAR* SphereError = nullptr;
	const bool bHaveSphere = GetCollisionSphere(Object, Sphere, SphereError);
	bool bShipChanged = false;
	if (bHaveSphere)
	{
		bPlanetContactErrorReported = false;
		if (!ContactCallback->MatchesShip(Object, Sphere))
		{
			ContactCallback->SetShip(Object, Sphere);
			bShipChanged = true;
		}
	}
	else
	{
		if (ContactCallback->GetShipObject())
		{
			ContactCallback->ClearShip();
			bShipChanged = true;
		}
		// Only a world with something to touch has anything to lose: a bare ship in a world of its own is not an error,
		// and neither is a world whose actors were never initialized for play (a bare-world spec that only spawns).
		if (!bPlanetContactErrorReported && GetWorld()->AreActorsInitialized() && WorldHasStellarBodies(*GetWorld()))
		{
			UE_LOG(LogSKKBShip, Error, TEXT("%s: planet contact disabled: %s"), *GetName(), SphereError);
			bPlanetContactErrorReported = true;
		}
	}
	if (bShipChanged) ContactCallback->InvalidateContacts();

	const auto DisableBoundary = [this]()
	{
		if (BoundaryVisual) BoundaryVisual->DestroyComponent();
		BoundaryVisual = nullptr;
		bBoundaryWarningActive = false;
		BoundaryOwner.Reset();
		ActiveBoundaryMaterial.Reset();
		if (ContactCallback->HasBoundary())
		{
			ContactCallback->SetBoundary(TOptional<WorldBoundaryMath::FBoundary>());
			ContactCallback->InvalidateContacts();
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
	if (!bHaveSphere)
	{
		ReportInvalid(*FString::Printf(TEXT("world boundary %s"), SphereError));
		DisableBoundary();
		return;
	}
	const WorldBoundaryMath::FBoundary Boundary = BoundaryActor->GetBoundary();
	FVector Centre = Body->GetComponentLocation() + Body->GetComponentQuat().RotateVector(Sphere.Offset);
	FVector Velocity = FVector::ZeroVector;
	if (!WorldBoundaryMath::Constrain(Boundary, Sphere.RadiusCm, Centre, Velocity))
	{
		ReportInvalid(TEXT("invalid world boundary or collision sphere"));
		DisableBoundary();
		return;
	}
	constexpr double HysteresisCm = 2500.0;
	const double EnterCm = USKKBSfxProfile::Get().Contact.BoundaryWarningDistanceM * 100.0;
	const double ClearanceCm = WorldBoundaryMath::DistanceToBoundaryCm(Boundary, GetActorLocation());
	bBoundaryWarningActive = bBoundaryWarningActive && BoundaryOwner.Get() == BoundaryActor
		? ClearanceCm < EnterCm + HysteresisCm
		: ClearanceCm <= EnterCm;

	const TOptional<WorldBoundaryMath::FBoundary> NewBoundary(Boundary);
	const bool bBoundaryChanged = !ContactCallback->MatchesBoundary(NewBoundary) || BoundaryOwner.Get() != BoundaryActor;
	ContactCallback->SetBoundary(NewBoundary);
	if (bBoundaryChanged) ContactCallback->InvalidateContacts();
	if (bBoundaryChanged || bShipChanged || ActiveBoundaryMaterial.Get() != WorldBoundaryMaterial.Get())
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
	OnReset.RemoveDynamic(this, &ASKKBShipPawn::ResetBoundaryWarning);
	if (BoundaryVisual) BoundaryVisual->DestroyComponent();
	BoundaryVisual = nullptr;
	if (ContactCallback || PhysScenePreTickHandle.IsValid())
	{
		if (FPhysScene* Scene = GetWorld()->GetPhysicsScene())
		{
			if (PhysScenePreTickHandle.IsValid())
			{
				Scene->OnPhysScenePreTick.Remove(PhysScenePreTickHandle);
			}
			if (ContactCallback)
			{
				if (Chaos::FPhysicsSolver* Solver = Scene->GetSolver())
				{
					Solver->UnregisterAndFreeSimCallbackObject_External(ContactCallback);
				}
			}
		}
		PhysScenePreTickHandle.Reset();
		ContactCallback = nullptr;
		PlanetContactState.Reset();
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
	// A teleport, a reset or a respawn must not flick the wings or leave a flame behind: the wings go level at once
	// and drop their acceleration history, and the exhaust goes dark at once while its step counter carries on.
	ModelMotion->ResetMotion();
	if (Exhaust)
	{
		Exhaust->ResetExhaust();
	}
	if (DriftBoost)
	{
		DriftBoost->ClearRelease();
	}
	if (DriftCharge)
	{
		DriftCharge->Clear();
	}
	if (GateBubble)
	{
		GateBubble->Clear();
	}
	Super::OnFlightRelocated();
	// The pose is queued by now: a new generation reaches the physics side with it, so no contact or history from before
	// the jump outlives it. The counter lets a delivery loop see that one of its own handlers relocated the ship.
	++PlanetContactRelocations;
	if (!ContactCallback) return;
	ContactCallback->InvalidateContacts();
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
	if (!CargoRing)
	{
		return;
	}
	CargoRing->AttachToComponent(Point, FAttachmentTransformRules::KeepRelativeTransform);
	CargoRing->SetActorRelativeTransform(FTransform::Identity);
	// The ring's lag reads this frame's bank and pitch, so it ticks after the ship.
	CargoRing->AddTickPrerequisiteActor(this);
	OnReset.AddDynamic(CargoRing.Get(), &ACargoRing::RemoveAllCargo);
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

void ASKKBShipPawn::SetHullGlow(const FName Source, const SKKBRewardFx::FHullGlow& SourceGlowNow)
{
	const bool bLit = SourceGlowNow.Rim > 0.f || SourceGlowNow.Flash > 0.f;
	if (bLit)
	{
		HullGlowBySource.Add(Source, SourceGlowNow);
	}
	else if (HullGlowBySource.Remove(Source) == 0)
	{
		return;
	}
	TArray<SKKBRewardFx::FHullGlow> Sources;
	HullGlowBySource.GenerateValueArray(Sources);
	const SKKBRewardFx::FHullGlow Brightest = SKKBRewardFx::MergeHullGlows(Sources);
	const FVector FlashColour(Brightest.FlashColour.R, Brightest.FlashColour.G, Brightest.FlashColour.B);
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
	{
		if (UStaticMeshComponent* Part = GetPartComponent(static_cast<ESKKBShipPart>(Index)))
		{
			// A primitive without data reads 0 in the material, not the parameter's default: the flash colour goes on every part with the glow.
			Part->SetCustomPrimitiveDataVector3(SKKBRewardFx::HullFlashColourDataIndex, FlashColour);
			Part->SetCustomPrimitiveDataFloat(SKKBRewardFx::HullRimDataIndex, Brightest.Rim);
			Part->SetCustomPrimitiveDataFloat(SKKBRewardFx::HullFlashDataIndex, Brightest.Flash);
		}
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
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
	{
		const ESKKBShipPart Part = static_cast<ESKKBShipPart>(Index);
		const FName CopyName = ShadowCopyName(*GetPartComponent(Part));
		Cast<UStaticMeshComponent>(GetDefaultSubobjectByName(CopyName))->SetStaticMesh(GetPartMesh(Part));
	}

	// The glow slots live on the meshes just set: put a dynamic instance on each and write the tuning's intensities.
	// In an editor world this does nothing, so the viewport shows the material instances' preview intensity.
	Glow->ApplyGlow();
	// The exhaust reads the hull mesh just set (it decides eligibility from the M_Thruster slot) and, in play, takes
	// the thruster back from the glow with its own rest/flying rule.
	if (Exhaust)
	{
		Exhaust->RefreshFromShip();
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
	if (DriftCharge)
	{
		DriftCharge->RefreshShape();
	}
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
	DeliverContacts();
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

void ASKKBShipPawn::DeliverContacts()
{
	if (!ContactCallback) return;
	TArray<SKKBShipContact::FBoundaryContact> BoundaryContacts;
	ContactCallback->ConsumeBoundaryContacts(BoundaryContacts);
	for (const SKKBShipContact::FBoundaryContact& Contact : BoundaryContacts)
	{
		if (BoundaryVisual) BoundaryVisual->StartRipple(Contact.Point);
		OnBoundaryImpact.Broadcast(Contact.Point);
		// The boundary is not a body contact, so the ship's OnContact never sees it: the ride takes its hit here.
		// This runs after the rider's step (inside Super::Tick), so the ride handles the hit on its next step.
		if (ExpresswayRider) ExpresswayRider->NotifyHit();
	}

	// Planet and star contacts reach the ride through OnContact like any body contact; no NotifyHit here.
	TArray<PlanetContactMath::FContact> PlanetContacts;
	ContactCallback->ConsumePlanetContacts(PlanetContacts);
	if (PlanetContacts.IsEmpty() || !PlanetContactState) return;
	const TArray<FFlightContactEvent> Events = SKKBPlanetContact::MakeEvents(PlanetContacts, PlanetContactState->Tracker, Body->GetMass());
	const uint32 Relocations = PlanetContactRelocations;
	for (const FFlightContactEvent& Event : Events)
	{
		// A handler that reset or teleported the ship ended the contacts of the batch: they happened before the jump.
		// One that ended the ship's play (EndPlay frees the callback) ended it too.
		if (PlanetContactRelocations != Relocations || !ContactCallback) break;
		// MakeEvents resolved every body before the first handler ran. A handler may have destroyed a later event's planet
		// or star (or rebuilt the stellar system): that body's contact is gone with it, and the batch goes on.
		if (!IsValid(Event.OtherActor) || !IsValid(Event.OtherComponent)) continue;
		ReportContact(Event);
	}
}

#if WITH_DEV_AUTOMATION_TESTS
TArray<SKKBShipContact::FStepTrace> ASKKBShipPawn::GetPlanetContactTraceForTest() const
{
	return ContactCallback ? ContactCallback->GetTraceForTest() : TArray<SKKBShipContact::FStepTrace>();
}

uint32 ASKKBShipPawn::GetPhysicsGenerationForTest() const
{
	return ContactCallback ? ContactCallback->GetPhysicsGeneration() : 0;
}

uint32 ASKKBShipPawn::GetContactGenerationForTest() const
{
	return ContactCallback ? ContactCallback->GetGeneration() : 0;
}

void ASKKBShipPawn::PushPlanetContactsForTest(const TArray<PlanetContactMath::FContact>& Contacts, uint32 Generation)
{
	if (ContactCallback) ContactCallback->PushPlanetContacts(Contacts, Generation);
}

uint32 ASKKBShipPawn::GetPlanetContactTokenForTest(const AActor* Actor) const
{
	const uint32* Token = Actor && PlanetContactState ? PlanetContactState->Tracker.Tokens.Find(TObjectKey<AActor>(Actor)) : nullptr;
	return Token ? *Token : 0;
}
#endif

void ASKKBShipPawn::PickUpCargoInSphere()
{
	if (!CargoRing || CargoRing->IsFull())
	{
		return;
	}
	const float BaseRadiusCm = CargoRing->GetTuning().PickupRadiusCm;
	const float TunedRadiusCm = Progression.IsValid() ? Progression->GetUpgradeValue(EShipUpgrade::PickupRange, BaseRadiusCm) : BaseRadiusCm;
	if (PickupSphere->GetUnscaledSphereRadius() != TunedRadiusCm)
	{
		PickupSphere->SetSphereRadius(TunedRadiusCm);
	}
	const FVector Centre = PickupSphere->GetComponentLocation();
	const double RadiusCm = PickupSphere->GetScaledSphereRadius();
	for (ACargoSourceActor* Source : TActorRange<ACargoSourceActor>(GetWorld()))
	{
		Source->TakeCargoInSphere(Centre, RadiusCm, [this](const FCargoPickup& Pickup) { return CargoRing->PickUp(Pickup); });
		if (CargoRing->IsFull())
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

void ASKKBShipPawn::SetFlowControlled_Implementation(const bool bControlled)
{
	if (bControlled)
	{
		constexpr EFlightInputMask AllPlayerInput = EFlightInputMask::Pitch | EFlightInputMask::Turn | EFlightInputMask::Throttle
			| EFlightInputMask::Afterburner | EFlightInputMask::FreeLook | EFlightInputMask::Handbrake;
		BlockInput(SKKBShipReasons::ViewFlow, static_cast<int32>(AllPlayerInput));
		const FVector BodyVelocityMs = GetFlightVelocity() / FlightCoreMath::CmPerMeter;
		FlowEntrySpeedMs = (BodyVelocityMs - GetTotalCarryVelocity()).Size();
	}
	else
	{
		UnblockInput(SKKBShipReasons::ViewFlow);
		ClearSpeedOverride(SKKBShipReasons::ViewFlow);
	}
}

void ASKKBShipPawn::SetFlowSpeedScale_Implementation(const float Scale)
{
	// The flow's scale is the smooth part; the rate is only high enough for the hold to reach it every step.
	constexpr float FollowScaleRateMs2 = 1000.f;
	SetSpeedOverride(SKKBShipReasons::ViewFlow, FlowEntrySpeedMs * Scale, FollowScaleRateMs2);
}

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
