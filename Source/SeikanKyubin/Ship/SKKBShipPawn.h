#pragma once

#include "CoreMinimal.h"
#include "Chaos/PhysicsObject.h"
#include "FlightShipPawn.h"
#include "SKKBShipAttachPoints.h"
#include "SKKBShipModuleComponent.h"
#include "SKKBShipTuning.h"
#include "Progression/SKKBRewardFx.h"
#include "ViewFlowInterfaces.h"
#include "SKKBShipPawn.generated.h"

class ACargoRing;
class AStellarSystemActor;
class AWorldBoundaryActor;
class UCargoHoldComponent;
class UCarriedCargoVisualComponent;
class UCargoHandoverFxComponent;
class UCargoHandoverMotionComponent;
class UCargoTargetingComponent;
class FPhysScene_Chaos;
class FSKKBShipContactCallback;
struct FSKKBPlanetContactGameState;
class UMaterialInterface;
class UWorldBoundaryVisualComponent;
class USphereComponent;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class USKKBScoreComponent;
class USKKBShipSfxComponent;
class USKKBExhaustFlameComponent;
class USKKBDriftBoostComponent;
class USKKBDriftChargeComponent;
class USKKBGateBubbleComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USceneComponent;
class USKKBShipGlowComponent;
class USKKBShipModelMotionComponent;
class USKKBSpeedFxComponent;
class USKKBTunnelFxComponent;
class USKKBExpresswayRiderComponent;
class USKKBShipLightRigComponent;
namespace SKKBShipContact
{
struct FShipSphere;
struct FStepTrace;
}
namespace PlanetContactMath { struct FContact; }

/**
 * The visible model's parts: the hull (ShipModel) and the four meshes that hang on its sockets. A part with no mesh
 * is hidden and left out of the model's bounds; the hull is the model itself.
 */
UENUM()
enum class ESKKBShipPart : uint8
{
	/** The hull, ShipModel. */
	Hull,
	/** The pilot's left wing, on the hull's WingLeft socket. */
	WingLeft,
	/** The pilot's right wing, on the hull's WingRight socket. */
	WingRight,
	/** The radar's turning base, on the hull's DishBase socket. */
	DishBase,
	/** The radar dish, on the dish base's Dish socket. */
	Dish,

	Count UMETA(Hidden)
};

/** Fires for each contact of the ship with the world boundary, with the contact point. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnShipBoundaryImpact, const FVector& /*Point*/);

/**
 * The game's ship: the flight plugin's ship with the game's visible scout model and the attach points gameplay
 * reads, plus the distance to the solar system's centre the HUD shows. The attach points come from the table in
 * SKKBShipAttachPoints.cpp: each is placed on the model (its nose, its sides...) plus an offset, and hangs on the
 * body (follows the flight direction), on the plugin's VisualRoot (also follows the model's bank and extra pitch) or
 * on a wing (follows its swing too).
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASKKBShipPawn : public AFlightShipPawn, public IViewFlowControllable
{
	GENERATED_BODY()

public:
	ASKKBShipPawn();

	/** The view flow takes the ship over: every player input blocked, the pitch levelled off, the speed left to SetFlowSpeedScale. */
	virtual void SetFlowControlled_Implementation(bool bControlled) override;

	/** Holds the ship's own speed at Scale times its value when the flow took it over. */
	virtual void SetFlowSpeedScale_Implementation(float Scale) override;

	/** Player 0's ship; nullptr without a world, a player controller, or an SKKB ship as the pawn. */
	UFUNCTION(BlueprintPure, Category = "Ship", meta = (WorldContext = "WorldContextObject"))
	static ASKKBShipPawn* GetPlayerShip(const UObject* WorldContextObject);

	/** ResetTo the transform the ship had at BeginPlay: its spawn, where each round starts. */
	void ResetToSpawn();

	bool ShouldPresentBoundaryWarning() const;

	FOnShipBoundaryImpact OnBoundaryImpact;

	/** The wing tip trails and the speed lines. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBSpeedFxComponent> SpeedFx;

	/** The streaks and the vignette while the camera is inside an expressway's tunnel. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBTunnelFxComponent> TunnelFx;

	/**
	 * The expressway ride: each frame, inside the ship's Tick (from OnBeforeCommand, after the stick is shaped and
	 * before the command is built), it decides whether an expressway holds the ship and applies the flow, the pull, the
	 * hit recovery and the input block to the flight's levers.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBExpresswayRiderComponent> ExpresswayRider;

	/**
	 * The scout model's own motion: the wings swing with the model's inertia and the radar turns. It ticks in the
	 * post-physics group, after this ship's tick, and the speed effects tick after it, so the trails sample this
	 * frame's wing tips. OnFlightRelocated resets it at once.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBShipModelMotionComponent> ModelMotion;

	/**
	 * The scout's exhaust (Candidate H): the flame pieces, root glow, nozzle glow, sparkles and light, made only on a
	 * hull whose mesh has an M_Thruster slot, and the thruster plate's colour and intensity while it flies.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBExhaustFlameComponent> Exhaust;

	/** Keeps the last drift boost release while it accelerates the ship; the exhaust flame asks it for its tint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBDriftBoostComponent> DriftBoost;

	/** The sphere with a windward airflow that surrounds the ship while a drift charges, and the explosion events of its level ups and releases. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBDriftChargeComponent> DriftCharge;

	/** The gate shot's bubble: the film and lens quads around the ship from the launch hand-over to the end of the pop. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBGateBubbleComponent> GateBubble;

	/**
	 * The scout's glow slots: one dynamic material instance per slot, lit with the tuning's Glow intensities whenever
	 * ApplyShipTuning runs. A template or an editor-world ship is left alone.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBShipGlowComponent> Glow;

	/** The ship's own key, fill and rim, which light the model only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBShipLightRigComponent> LightRig;

	/**
	 * The game tuning this ship flies with: Tuning when it is a USKKBShipTuning, else USKKBShipTuning's class
	 * defaults (the size, motion, glow and effects numbers; a plain UFlightControlTuning still supplies Body and
	 * Control). Never null.
	 */
	const USKKBShipTuning* GetShipNumbers() const;

	/**
	 * The active tuning pointer: the asset (or plain tuning) Tuning points at, or the USKKBShipTuning class-default
	 * fallback; null when Tuning is unset.
	 */
	const UFlightControlTuning* GetTuning() const { return Tuning; }

	/**
	 * Tuning as something to write, or null when it must not be written: Tuning is unset, is the class-default
	 * fallback, is any other class default or archetype, or is not an asset (a pre-#28 Blueprint's orphan subobject).
	 * skkb.Tune writes this, never a class default and never a package that would be the Blueprint.
	 */
	UFlightControlTuning* GetTuningForEdit() const;

	/** True while Tuning is the USKKBShipTuning class-default fallback (no tuning asset was set). */
	bool IsFlyingClassDefaults() const;

	/**
	 * Restores the class-default fallback when Tuning was cleared at runtime, then applies the numbers again when
	 * Tuning's pointer or its edit version differs from what was applied last, and says whether it applied.
	 * Tick calls it first, before the flight reads this frame's numbers.
	 */
	bool RefreshTuningIfChanged();

	virtual void PostLoad() override;

	/** The socket names the parts hang on: WingLeft, WingRight and DishBase on the hull mesh, Dish on the dish base mesh. */
	static const FName WingLeft;
	static const FName WingRight;
	static const FName DishBase;
	static const FName Dish;

	/** The component that shows Part; Hull is ShipModel. */
	UStaticMeshComponent* GetPartComponent(ESKKBShipPart Part) const;

	/**
	 * Sets what Source lights the hull with: the rim, the flash and the flash colour that M_SKKBScoutSurface reads from the
	 * primitive data of every part (the rim is always gold). The hull shows the largest rim and the largest flash over all
	 * sources, the flash in the colour of the source with the strongest flash; a source with both values 0 is dropped.
	 */
	void SetHullGlow(FName Source, const SKKBRewardFx::FHullGlow& SourceGlowNow);

	/** The mesh Part shows, as authored (ShipModelMesh for the hull); an empty part has none. */
	UStaticMesh* GetPartMesh(ESKKBShipPart Part) const;

	/**
	 * Part's transform in the hull mesh's own frame (cm) at rest: its socket chain read from the meshes, identity for
	 * the hull. A missing socket, or an empty hull for a part, is the parent's origin. CDO-safe.
	 */
	FTransform ComputePartRestTransformInHull(ESKKBShipPart Part) const;

	/** Part's transform relative to the visual root at rest: ComputePartRestTransformInHull(Part) * ComputeModelTransform(). */
	FTransform ComputePartRestTransform(ESKKBShipPart Part) const;

	/**
	 * Hull plus every part with a mesh, at rest, in the hull mesh's frame: the FBoxSphereBounds union in the order
	 * hull, WingLeft, WingRight, DishBase, Dish, seeded from the first mesh present. Hull only: exactly the hull
	 * mesh's bounds. Reads mesh properties and mesh sockets only, so it works on the CDO before construction has
	 * assigned any component mesh. The dish uses the dish base mesh's socket when that mesh is set, else the dish
	 * base's origin.
	 */
	FBoxSphereBounds ComputeModelLocalBounds() const;

	/**
	 * Where Point actually hangs: Body on the body, Visual on the visual root, WingLeft/WingRight on that wing
	 * component when its mesh is set, else on the visual root. Reads the authored meshes, so it answers on the CDO too.
	 */
	USceneComponent* ResolveAttachParent(ESKKBAttachPoint Point) const;

	/**
	 * ShipModel's transform relative to the visual root: the whole model's bounds scaled to ModelRadiusM, turned by
	 * ModelYawDeg and centred on the pivot. The model is whatever has bounds (the hull and every part with a mesh),
	 * so an empty hull with a part on it still gets a size; identity when nothing has bounds.
	 */
	FTransform ComputeModelTransform() const;

	/**
	 * The body's uniform scale that makes its collision sphere CollisionRadiusM: the first simple-collision
	 * sphere's radius, else the mesh's bounds sphere, else 1 (and 1 without a positive radius or radius to set).
	 */
	float ComputeBodyScale() const;

	/**
	 * Writes the numbers onto the components: the model's transform, the body's collision scale with the visual
	 * root, the camera and the body-parented attach points compensating for it, the attach points, and the glow's
	 * intensities. A model transform, a part rest transform or a wing mesh's bounds that changed drops both wings'
	 * acceleration history, so a live size, yaw, socket or mesh edit does not read as a swing. OnConstruction,
	 * BeginPlay and Tick (through RefreshTuningIfChanged) call it.
	 *
	 * The actor's scale is owned by CollisionRadiusM: the body is the root, so a scale on the spawn transform or on
	 * a placed ship is replaced by the collision scale.
	 */
	void ApplyShipTuning();

	/**
	 * The attach point's component, found by its name among the ship's default subobjects; null for Count or a point
	 * the table does not make. Nothing maps points to components in saved data, so adding or reordering points
	 * never needs a Blueprint resave.
	 */
	UFUNCTION(BlueprintPure, Category = "Ship|Attach Points")
	USceneComponent* GetAttachPoint(ESKKBAttachPoint Point) const;

	/** The attach point's world transform; identity when the ship does not have it. */
	UFUNCTION(BlueprintPure, Category = "Ship|Attach Points")
	FTransform GetAttachPointTransform(ESKKBAttachPoint Point) const;

	/** Spawned on the CargoRing attach point when play begins; unset flies without held cargo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TSubclassOf<ACargoRing> CargoRingClass;

	/** Null without a CargoRingClass, or before play begins. */
	UFUNCTION(BlueprintPure, Category = "Cargo")
	ACargoRing* GetCargoRing() const { return CargoRing; }

	/** Free cargo inside this sphere joins the cargo ring. It hangs on the body and keeps a world scale of 1, so its radius is in cm. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo|Pickup")
	TObjectPtr<USphereComponent> PickupSphere;

	/** Draws the pickup sphere, in the editor and in play; skkb.Cargo.ShowPickupSphere 1 also draws it in play. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Pickup|Debug")
	bool bDrawPickupSphere = false;

	/**
	 * The distance from the ship to the nearest stellar system's centre, in metres, or to the world origin when the
	 * level has no stellar system.
	 */
	UFUNCTION(BlueprintPure, Category = "Ship")
	float GetDistanceToSystemCentreM() const;

	/** The stellar system whose actor is closest to the ship; null when the level has none. */
	AStellarSystemActor* GetNearestStellarSystem() const;

	UFUNCTION(BlueprintPure, Category = "Ship")
	UStaticMeshComponent* GetShipModel() const { return ShipModel; }

	/**
	 * Where Point sits in the ship's unscaled frame (cm): its anchor on the model plus its table offset and this
	 * ship's nudge. A body-parented component's relative location is this divided by the body's collision scale
	 * (ApplyAttachPoints does that). Reads only the authored properties, so it works on the class defaults too.
	 */
	FVector ComputeAttachPointLocation(ESKKBAttachPoint Point) const;

	/**
	 * The whole model's bounding box in the ship's frame (cm), at rest: ComputeModelLocalBounds() through
	 * ComputeModelTransform(). Invalid when nothing has bounds (no hull and no part with a mesh).
	 */
	FBox GetModelBox() const;

	/**
	 * Moves Point by DeltaM metres (X forward, Y right, Z up) on this ship only, for tuning in PIE; nothing is saved.
	 * A mirrored point moves its row's point, with Y negated, so the pair stays symmetric. False when the ship does
	 * not have Point.
	 */
	bool NudgeAttachPoint(ESKKBAttachPoint Point, const FVector& DeltaM);

	/** Point's table row with this ship's nudged offset, ready to paste into the table; empty without a row. */
	FString DescribeAttachPointRow(ESKKBAttachPoint Point) const;

	/**
	 * Adds a gameplay module to the ship. Ignored when it is already registered. A module that joins a ship that
	 * already has an enhanced input component is bound at once, and its contexts are added when a local player is
	 * controlling the ship.
	 */
	void RegisterModule(USKKBShipModuleComponent* Module);

	/** Removes a module from the ship and takes its contexts out of the current local player's subsystem. */
	void UnregisterModule(USKKBShipModuleComponent* Module);

	/** Binds every registered module on Input; SetupPlayerInputComponent calls it after the flight's own bindings. */
	void BindModuleInput(UEnhancedInputComponent* Input);

	/** Every registered module's mapping contexts, in registration order. */
	TArray<FSKKBShipInputContext> GetModuleInputContexts() const;

	/**
	 * True when the enhanced input subsystem of the local player controlling the ship has Context; for probes and
	 * debugging. It reads the ship's current controller's subsystem, so it is always false while the ship is
	 * unpossessed; to check an old controller, query that controller's subsystem.
	 */
	UFUNCTION(BlueprintPure, Category = "Ship|Input")
	bool IsInputContextActive(const UInputMappingContext* Context) const;

	/** The visible scout model. Visual only: no collision and no overlap events. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipModel;

	/** The mesh ShipModel shows; left empty, the model shows nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipModelMesh;

	/** The pilot's left wing, hanging on the hull's WingLeft socket. Visual only: no collision and no overlap events. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipWingLeft;

	/** The pilot's right wing, hanging on the hull's WingRight socket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipWingRight;

	/** The radar's turning base, hanging on the hull's DishBase socket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipDishBase;

	/** The radar dish, hanging on the dish base's Dish socket. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipDish;

	/** The mesh ShipWingLeft shows; left empty, the wing is hidden and out of the model's bounds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipWingLeftMesh;

	/** The mesh ShipWingRight shows; left empty, the wing is hidden and out of the model's bounds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipWingRightMesh;

	/** The mesh ShipDishBase shows; left empty, the base is hidden and out of the model's bounds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipDishBaseMesh;

	/** The mesh ShipDish shows; left empty, the dish is hidden and out of the model's bounds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipDishMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Boundary")
	TObjectPtr<UMaterialInterface> WorldBoundaryMaterial;

	/**
	 * The score and combo system: it reads this ship's telemetry and flight events, runs the rules and publishes the
	 * results for the HUD and audio. Every SKKB ship has one; nothing has to be set in a Blueprint.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USKKBScoreComponent> ScoreComponent;

	UFUNCTION(BlueprintPure, Category = "Ship")
	USKKBScoreComponent* GetScoreComponent() const { return ScoreComponent; }

	/** The planets framed while aim is held, and their lock. Every SKKB ship has one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UCargoTargetingComponent> TargetingComponent;

	UCargoTargetingComponent* GetTargetingComponent() const { return TargetingComponent; }

	/** The delivery cargo this ship carries. Every SKKB ship has one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoHoldComponent> CargoHold;

	UCargoHoldComponent* GetCargoHold() const { return CargoHold; }

	/** Shows the cargo the hold carries on the ship. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCarriedCargoVisualComponent> CarriedCargoVisual;

	/** Spins the model and moves the carried cargo between the ship and a planet's surface on a pickup or a delivery. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoHandoverMotionComponent> CargoHandoverMotion;

	/** Plays the handover motion's Niagara effects on the motion's events. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoHandoverFxComponent> CargoHandoverFx;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	TObjectPtr<USKKBShipSfxComponent> ShipSfx;

#if WITH_DEV_AUTOMATION_TESTS
	// Test seams of the planet and star contact (SKKB.Ship.ContactWiring and the PIE specs). They read the wiring or feed
	// it as the physics side would; nothing else uses them.
	FSKKBShipContactCallback* GetContactCallbackForTest() const { return ContactCallback; }
	/** A copy of the last 512 steps the physics side kept under skkb.PlanetContact.Trace 1. */
	TArray<SKKBShipContact::FStepTrace> GetPlanetContactTraceForTest() const;
	/** The contact generation the physics side last applied. Tests wait on it instead of a frame count. */
	uint32 GetPhysicsGenerationForTest() const;
	/** The contact generation of this side: what a delivered contact's tag has to match. */
	uint32 GetContactGenerationForTest() const;
	/** Queues Contacts as the physics side would after a step under Generation. */
	void PushPlanetContactsForTest(const TArray<PlanetContactMath::FContact>& Contacts, uint32 Generation);
	/** The token the contact wiring gave Actor at its last sample; 0 for an actor it has not sampled. */
	uint32 GetPlanetContactTokenForTest(const AActor* Actor) const;
#endif

protected:
	virtual void OnFlightRelocated() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

private:
	/** The speed when the view flow took the ship over, m/s; SetFlowSpeedScale scales it. */
	float FlowEntrySpeedMs = 0.f;

	FTransform SpawnTransform;

	/** The one physics callback: planets and stars first, then the world boundary. Made in BeginPlay, freed in EndPlay. */
	FSKKBShipContactCallback* ContactCallback = nullptr;
	/** The game side of the planet contact: the body tokens the physics side's contacts are matched to. Made with the callback. */
	TSharedPtr<FSKKBPlanetContactGameState> PlanetContactState;
	FDelegateHandle PhysScenePreTickHandle;
	/** Counts OnFlightRelocated calls, so a delivery loop can see that a handler relocated the ship. */
	uint32 PlanetContactRelocations = 0;
	/** Said once per failure: the ship's sphere cannot be given to the contact callback. */
	bool bPlanetContactErrorReported = false;

	/** Creates the callback and binds the physics pre-tick; false while the world has no physics solver. */
	bool EnsureContactCallback();
	/** The ship's physics object and its single collision sphere (cm); false, with the reason, when it has no usable one. */
	bool GetCollisionSphere(Chaos::FPhysicsObjectHandle& OutObject, SKKBShipContact::FShipSphere& OutSphere,
		const TCHAR*& OutError) const;
	/** Samples the planets and stars for the physics thread; bound to the physics scene's pre-tick. */
	void HandlePhysScenePreTick(FPhysScene_Chaos* Scene, float DeltaSeconds);
	/** Turns the contacts the physics thread queued into OnContact events, boundary contacts into ripples. */
	void DeliverContacts();

	void RefreshWorldBoundary();
	UFUNCTION() void ResetBoundaryWarning();
	bool bBoundaryWarningActive = false;
	bool bBoundaryErrorReported = false;
	TWeakObjectPtr<AWorldBoundaryActor> BoundaryOwner;
	TWeakObjectPtr<UMaterialInterface> ActiveBoundaryMaterial;
	UPROPERTY(Transient) TObjectPtr<UWorldBoundaryVisualComponent> BoundaryVisual;

	void SpawnCargoRing();

	/** Hands every free cargo inside PickupSphere to the cargo ring, until the ring is full. */
	void PickUpCargoInSphere();

	/** Takes the round's speed and turn upgrades from the game state's progression. */
	void ApplyProgression();
	TWeakObjectPtr<class USKKBProgressionComponent> Progression;

#if !UE_BUILD_SHIPPING
	/** Debug keys: '=' adds one cargo, '-' removes the last one. */
	void DebugAddCargo();
	void DebugRemoveLastCargo();
#endif

	/**
	 * On a game-world instance (not a CDO or an archetype), points an empty Tuning at the USKKBShipTuning class
	 * defaults, so the plugin reads the game's numbers rather than its own; and says once per ship when Tuning is
	 * not a USKKBShipTuning. The pointer must not be written outside a game world: it would be saved into an asset
	 * or a level.
	 */
	void ResolveTuningFallback();

	/** The current controller's enhanced input subsystem, or null when no local player is controlling the ship. */
	UEnhancedInputLocalPlayerSubsystem* GetLocalPlayerInputSubsystem() const;

	/**
	 * Reconciles every attach point's parent with ResolveAttachParent, then writes its location and rest rotation;
	 * construction and the nudges call it.
	 */
	void ApplyAttachPoints();

	/** Socket's transform in Mesh's own frame, or identity when the mesh or the socket is missing. */
	static FTransform FindSocketTransform(const UStaticMesh* Mesh, FName Socket);

	/** Says once per ship when Part has a mesh but its parent mesh has no socket for it. */
	void WarnIfPartSocketMissing(ESKKBShipPart Part);

	/** Draws every attach point's axes and name for one frame (skkb.ShowAttachPoints). */
	void DrawAttachPoints() const;

	/** This ship's tuning nudges in metres, by table row point (skkb.NudgeAttachPoint); never saved. */
	TMap<ESKKBAttachPoint, FVector> AttachPointNudgesM;

	/** The modules registered on this ship. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USKKBShipModuleComponent>> Modules;

	UPROPERTY(Transient)
	TObjectPtr<ACargoRing> CargoRing;

	/** Said once per ship: the body mesh has no simple sphere, so the collision's numbers do not match the hull. */
	mutable bool bWarnedNoCollisionSphere = false;

	/** Said once per ship: a part with a mesh has no socket on its parent mesh, so it sits at the parent's origin. */
	bool bWarnedMissingPartSocket = false;

	/** What ApplyShipTuning last applied, so Tick notices a swapped asset or an edit (GetEditVersion). */
	TWeakObjectPtr<UFlightControlTuning> AppliedTuning;
	uint32 AppliedEditVersion = 0;

	/** The model transform ApplyShipTuning last wrote, so a live size, yaw or mesh edit can drop the wings' measurement. */
	FTransform AppliedModelTransform = FTransform::Identity;
	bool bHasAppliedModelTransform = false;

	/**
	 * The part rest transforms ApplyShipTuning last wrote, one per ESKKBShipPart, so a swapped mesh or a socket
	 * edit drops the wings' measurement.
	 */
	TArray<FTransform> AppliedPartRestTransforms;

	/**
	 * The wings' reference points at rest in the visual root's frame (cm) ApplyShipTuning last wrote, so a wing
	 * mesh's own bounds change drops the wings' measurement too.
	 */
	FVector AppliedWingReferencePointsCm[2] = { FVector::ZeroVector, FVector::ZeroVector };

	/** What each source lights the hull with now, by source. */
	TMap<FName, SKKBRewardFx::FHullGlow> HullGlowBySource;

	/** Said once per ship: Tuning was empty, so it flies the USKKBShipTuning class defaults. */
	bool bWarnedNoTuning = false;

	/** Said once per ship: Tuning is set but is not a USKKBShipTuning, so size and effects are the class defaults. */
	bool bWarnedNotASKKBTuning = false;
};
