#pragma once

#include "CoreMinimal.h"
#include "FlightShipPawn.h"
#include "Flight/Ship/FlightShipQuery.h"
#include "SeikanShipAttachPoints.h"
#include "SeikanShipModuleComponent.h"
#include "SeikanShipTuning.h"
#include "SeikanShipPawn.generated.h"

class ACargoRing;
class ASolarSystemActor;
class UCargoTargetingComponent;
class FWorldBoundaryCallback;
class UMaterialInterface;
class UWorldBoundaryVisualComponent;
class USphereComponent;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class USeikanScoreComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USceneComponent;
class USeikanSpeedFxComponent;

/**
 * The game's ship: the flight plugin's ship with the game's visible transport model and the attach points gameplay
 * reads, plus the distance to the solar system's centre the HUD shows. The attach points come from the table in
 * SeikanShipAttachPoints.cpp: each is placed on the model (its nose, its sides...) plus an offset, and hangs on the
 * body (follows the flight direction) or on the plugin's VisualRoot (also follows the model's bank and extra pitch).
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASeikanShipPawn : public AFlightShipPawn, public IFlightShipQuery
{
	GENERATED_BODY()

public:
	ASeikanShipPawn();

	/** Player 0's ship; nullptr without a world, a player controller, or a Seikan ship as the pawn. */
	UFUNCTION(BlueprintPure, Category = "Ship", meta = (WorldContext = "WorldContextObject"))
	static ASeikanShipPawn* GetPlayerShip(const UObject* WorldContextObject);

	/** The wing tip trails and the speed lines. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USeikanSpeedFxComponent> SpeedFx;

	/**
	 * The game tuning this ship flies with: Tuning when it is a USeikanShipTuning, else USeikanShipTuning's class
	 * defaults (the size and effects numbers; a plain UFlightControlTuning still supplies Body and Control). Never
	 * null.
	 */
	const USeikanShipTuning* GetShipNumbers() const;

	/**
	 * The active tuning pointer: the asset (or plain tuning) Tuning points at, or the USeikanShipTuning class-default
	 * fallback; null when Tuning is unset.
	 */
	const UFlightControlTuning* GetTuning() const { return Tuning; }

	/**
	 * Tuning as something to write, or null when it must not be written: Tuning is unset, is the class-default
	 * fallback, is any other class default or archetype, or is not an asset (a pre-#28 Blueprint's orphan subobject).
	 * seikan.Tune writes this, never a class default and never a package that would be the Blueprint.
	 */
	UFlightControlTuning* GetTuningForEdit() const;

	/** True while Tuning is the USeikanShipTuning class-default fallback (no tuning asset was set). */
	bool IsFlyingClassDefaults() const;

	/**
	 * Restores the class-default fallback when Tuning was cleared at runtime, then applies the numbers again when
	 * Tuning's pointer or its edit version differs from what was applied last, and says whether it applied.
	 * Tick calls it first, before the flight reads this frame's numbers.
	 */
	bool RefreshTuningIfChanged();

	virtual void PostLoad() override;

	/**
	 * ShipModel's transform relative to the visual root: the model mesh's bounds scaled to ModelRadiusM, turned by
	 * ModelYawDeg and centred on the pivot. Identity without a model mesh.
	 */
	FTransform ComputeModelTransform() const;

	/**
	 * The body's uniform scale that makes its collision sphere CollisionRadiusM: the first simple-collision
	 * sphere's radius, else the mesh's bounds sphere, else 1 (and 1 without a positive radius or radius to set).
	 */
	float ComputeBodyScale() const;

	/**
	 * Writes the numbers onto the components: the model's transform, the body's collision scale with the visual
	 * root, the camera and the body-parented attach points compensating for it, and the attach points.
	 * OnConstruction, BeginPlay and Tick (through RefreshTuningIfChanged) call it.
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
	USceneComponent* GetAttachPoint(ESeikanAttachPoint Point) const;

	/** The attach point's world transform; identity when the ship does not have it. */
	UFUNCTION(BlueprintPure, Category = "Ship|Attach Points")
	FTransform GetAttachPointTransform(ESeikanAttachPoint Point) const;

	/** Spawned on the CargoRing attach point when play begins; unset flies without held cargo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TSubclassOf<ACargoRing> CargoRingClass;

	/** Null without a CargoRingClass, or before play begins. */
	UFUNCTION(BlueprintPure, Category = "Cargo")
	ACargoRing* GetCargoRing() const { return CargoRing; }

	/** Free cargo inside this sphere joins the cargo ring. It hangs on the body and keeps a world scale of 1, so its radius is in cm. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo|Pickup")
	TObjectPtr<USphereComponent> PickupSphere;

	/** Draws the pickup sphere, in the editor and in play; seikan.Cargo.ShowPickupSphere 1 also draws it in play. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Pickup|Debug")
	bool bDrawPickupSphere = false;

	/**
	 * The distance from the ship to the solar system's centre, in metres: the first ASolarSystemActor's location, or
	 * the world origin when the level has no solar system.
	 */
	UFUNCTION(BlueprintPure, Category = "Ship")
	float GetDistanceToSystemCentreM() const;

	/** The level's first ASolarSystemActor, cached weakly; null when the level has none. */
	ASolarSystemActor* GetSolarSystem() const;

	UFUNCTION(BlueprintPure, Category = "Ship")
	UStaticMeshComponent* GetShipModel() const { return ShipModel; }

	/**
	 * Where Point sits in the ship's unscaled frame (cm): its anchor on the model plus its table offset and this
	 * ship's nudge. A body-parented component's relative location is this divided by the body's collision scale
	 * (ApplyAttachPoints does that). Reads only the authored properties, so it works on the class defaults too.
	 */
	FVector ComputeAttachPointLocation(ESeikanAttachPoint Point) const;

	/**
	 * The visible model's bounding box in the ship's frame (cm), at rest: ShipModelMesh's bounds through
	 * ComputeModelTransform(). Invalid when there is no model mesh.
	 */
	FBox GetModelBox() const;

	/**
	 * Moves Point by DeltaM metres (X forward, Y right, Z up) on this ship only, for tuning in PIE; nothing is saved.
	 * A mirrored point moves its row's point, with Y negated, so the pair stays symmetric. False when the ship does
	 * not have Point.
	 */
	bool NudgeAttachPoint(ESeikanAttachPoint Point, const FVector& DeltaM);

	/** Point's table row with this ship's nudged offset, ready to paste into the table; empty without a row. */
	FString DescribeAttachPointRow(ESeikanAttachPoint Point) const;

	/**
	 * Adds a gameplay module to the ship. Ignored when it is already registered. A module that joins a ship that
	 * already has an enhanced input component is bound at once, and its contexts are added when a local player is
	 * controlling the ship.
	 */
	void RegisterModule(USeikanShipModuleComponent* Module);

	/** Removes a module from the ship and takes its contexts out of the current local player's subsystem. */
	void UnregisterModule(USeikanShipModuleComponent* Module);

	/** Binds every registered module on Input; SetupPlayerInputComponent calls it after the flight's own bindings. */
	void BindModuleInput(UEnhancedInputComponent* Input);

	/** Every registered module's mapping contexts, in registration order. */
	TArray<FSeikanShipInputContext> GetModuleInputContexts() const;

	/**
	 * True when the enhanced input subsystem of the local player controlling the ship has Context; for probes and
	 * debugging. It reads the ship's current controller's subsystem, so it is always false while the ship is
	 * unpossessed; to check an old controller, query that controller's subsystem.
	 */
	UFUNCTION(BlueprintPure, Category = "Ship|Input")
	bool IsInputContextActive(const UInputMappingContext* Context) const;

	/** The visible transport model. Visual only: no collision and no overlap events. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> ShipModel;

	/** The mesh ShipModel shows; left empty, the model shows nothing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMesh> ShipModelMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "World Boundary")
	TObjectPtr<UMaterialInterface> WorldBoundaryMaterial;

	/**
	 * The score and combo system: it reads this ship's telemetry and flight events, runs the rules and publishes the
	 * results for the HUD and audio. Every Seikan ship has one; nothing has to be set in a Blueprint.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USeikanScoreComponent> ScoreComponent;

	UFUNCTION(BlueprintPure, Category = "Ship")
	USeikanScoreComponent* GetScoreComponent() const { return ScoreComponent; }

	/** The planets framed while aim is held, and their lock. Every Seikan ship has one. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UCargoTargetingComponent> TargetingComponent;

	UCargoTargetingComponent* GetTargetingComponent() const { return TargetingComponent; }

	/**
	 * The plugin ship reports itself without the prototype's control modes (FlightShipQuery): the pause menu hides
	 * its mode, key overlay, invert and sensitivity rows, key table and reset button, and the key overlay stays off.
	 * The plugin owns the flight input instead.
	 */
	virtual bool HasControlModes() const override { return false; }

	/** Only meaningful on a ship with control modes; the modeless ship answers the prototype's Jet for its slot. */
	virtual EShipControlMode GetControlMode() const override { return EShipControlMode::Jet; }

	/** Does nothing: the mode belongs to the plugin's input, not to the prototype's pause menu. */
	virtual void SetControlMode(EShipControlMode Mode) override { }

	/** The delivery director drives the old ship's HUD; this ship does not carry it. */
	virtual bool IsDeliveryHUDActive() const override { return false; }

	/** The plugin ship has no hold-to-respawn (the plugin offers ResetTo, not a key), so there is no progress to show. */
	virtual float GetRespawnProgress() const override { return 0.f; }

protected:
	virtual void OnFlightRelocated() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

private:
	FWorldBoundaryCallback* BoundaryCallback = nullptr;
	void RefreshWorldBoundary();
	bool bBoundaryErrorReported = false;
	TWeakObjectPtr<ASolarSystemActor> BoundarySystem;
	TWeakObjectPtr<UMaterialInterface> ActiveBoundaryMaterial;
	UPROPERTY(Transient) TObjectPtr<UWorldBoundaryVisualComponent> BoundaryVisual;

	void SpawnCargoRing();

	/** Hands every free cargo inside PickupSphere to the cargo ring, until the ring is full. */
	void PickUpCargoInSphere();

#if !UE_BUILD_SHIPPING
	/** Debug keys: '=' adds one cargo, '-' removes the last one. */
	void DebugAddCargo();
	void DebugRemoveLastCargo();
#endif

	/**
	 * On a game-world instance (not a CDO or an archetype), points an empty Tuning at the USeikanShipTuning class
	 * defaults, so the plugin reads the game's numbers rather than its own; and says once per ship when Tuning is
	 * not a USeikanShipTuning. The pointer must not be written outside a game world: it would be saved into an asset
	 * or a level.
	 */
	void ResolveTuningFallback();

	/** The current controller's enhanced input subsystem, or null when no local player is controlling the ship. */
	UEnhancedInputLocalPlayerSubsystem* GetLocalPlayerInputSubsystem() const;

	/** Writes every attach point's location; construction and the nudges call it. */
	void ApplyAttachPoints();

	/** Draws every attach point's axes and name for one frame (seikan.ShowAttachPoints). */
	void DrawAttachPoints() const;

	/** This ship's tuning nudges in metres, by table row point (seikan.NudgeAttachPoint); never saved. */
	TMap<ESeikanAttachPoint, FVector> AttachPointNudgesM;

	/** The modules registered on this ship. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USeikanShipModuleComponent>> Modules;

	UPROPERTY(Transient)
	TObjectPtr<ACargoRing> CargoRing;

	/** The system actor the last GetSolarSystem() found; weak, so a streamed-out actor is looked up again. */
	mutable TWeakObjectPtr<ASolarSystemActor> CachedSolarSystem;

	/** Said once per ship: the body mesh has no simple sphere, so the collision's numbers do not match the hull. */
	mutable bool bWarnedNoCollisionSphere = false;

	/** What ApplyShipTuning last applied, so Tick notices a swapped asset or an edit (GetEditVersion). */
	TWeakObjectPtr<UFlightControlTuning> AppliedTuning;
	uint32 AppliedEditVersion = 0;

	/** Said once per ship: Tuning was empty, so it flies the USeikanShipTuning class defaults. */
	bool bWarnedNoTuning = false;

	/** Said once per ship: Tuning is set but is not a USeikanShipTuning, so size and effects are the class defaults. */
	bool bWarnedNotASeikanTuning = false;
};
