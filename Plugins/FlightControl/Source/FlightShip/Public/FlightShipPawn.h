#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightCameraRoll.h"
#include "FlightContact.h"
#include "FlightControlParams.h"
#include "FlightControlTuning.h"
#include "FlightDriftLink.h"
#include "FlightDriftState.h"
#include "FlightInput.h"
#include "FlightInputActions.h"
#include "FlightPilot.h"
#include "FlightShipEvents.h"
#include "FlightTelemetry.h"
#include "FlightVisualTilt.h"
#include "GameFramework/Pawn.h"
#include "FlightShipPawn.generated.h"

class UCameraComponent;
class UPhysicalMaterial;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UFlightPlayerSettings;

/**
 * A ship flown by the flight laws (ported from the Jet4 prototype): the left stick turns flat and pitches with the
 * wings held level, the trigger thrusts, and the visual root tilts with the stick for show. The body is the simulated,
 * collidable root and is hidden in game; VisualRoot (child of the body) carries the visible model: VisualMesh copies
 * the body's mesh by default, or a game hangs its own meshes under VisualRoot. The camera hangs on the body. Make a
 * Blueprint child to set the body mesh, the tuning and the input assets.
 */
UCLASS(Blueprintable)
class FLIGHTSHIP_API AFlightShipPawn : public APawn
{
	GENERATED_BODY()

public:
	AFlightShipPawn();

	UFUNCTION(BlueprintPure, Category = "Flight")
	FFlightTelemetry GetTelemetry() const { return Telemetry; }

	/** The control frame's nose in world space (the mesh yawed by MeshYawOffsetDeg). */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FVector GetFlightForward() const;

	/** The physics body's linear velocity, cm/s, world. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	FVector GetFlightVelocity() const;

	UFUNCTION(BlueprintPure, Category = "Flight")
	UStaticMeshComponent* GetBody() const { return Body; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	USceneComponent* GetVisualRoot() const { return VisualRoot; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	UStaticMeshComponent* GetVisualMesh() const { return VisualMesh; }

	/** Active tuning: the Tuning asset's values, or the code defaults when none is set. */
	const FFlightBodyParams& GetBodyParams() const;
	const FFlightControlParams& GetControlParams() const;

	/** The control tuning flown this frame: the active one with UFlightPlayerSettings applied. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	void GetEffectiveControlParams(FFlightControlParams& OutControl) const;

	/** Test and smoke hook: while enabled, Input replaces the player's input (input blocks still apply). Only the
	 *  Blueprint node is development-only; C++ calls it in every build. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug", meta = (DevelopmentOnly))
	void SetDebugInputOverride(bool bEnabled, const FFlightRawInput& Input);

	const FFlightInputActions& GetInputActions() const { return InputActions; }

	/** Every hit on the body (the game filters what counts as damage). */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightContactSignature OnContact;
	/** After ResetTo. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightResetSignature OnReset;
	/** When the afterburner lights or goes out. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightAfterburnerSignature OnAfterburnerChanged;
	/** When the drift starts or ends. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightDriftSignature OnDriftChanged;
	/** When releasing the handbrake granted a boost, with its charge (0-1). */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightDriftBoostSignature OnDriftBoost;

	/** Puts the ship at Where, at rest: no linear or angular velocity, thrust and afterburner off, view centred, model level; then OnReset. */
	UFUNCTION(BlueprintCallable, Category = "Flight") void ResetTo(const FTransform& Where);
	/** Keeps AActor's own TeleportTo overloads visible beside the flight one below. */
	using APawn::TeleportTo;
	/** Moves the ship to Where keeping its world velocity (warps, level streaming). */
	UFUNCTION(BlueprintCallable, Category = "Flight") void TeleportTo(const FTransform& Where);
	/** Changes the body's velocity by DeltaVelocityMs (m/s, world) at once, whatever its mass. */
	UFUNCTION(BlueprintCallable, Category = "Flight") void AddVelocityImpulse(const FVector& DeltaVelocityMs);
	/** Silences Mask's inputs for Reason until UnblockInput(Reason); blocking the same Reason again replaces its mask. */
	UFUNCTION(BlueprintCallable, Category = "Flight") void BlockInput(FName Reason, UPARAM(meta = (Bitmask, BitmaskEnum = "/Script/FlightShip.EFlightInputMask")) int32 Mask);
	UFUNCTION(BlueprintCallable, Category = "Flight") void UnblockInput(FName Reason);
	/** Asks the physics thread for at least Seconds of lost grip (knockback, a bounce, ice): shares the impact's timer. */
	UFUNCTION(BlueprintCallable, Category = "Flight") void SuspendGrip(float Seconds);
	/** The union of every reason's mask. */
	UFUNCTION(BlueprintPure, Category = "Flight") int32 GetBlockedInput() const;

	/**
	 * Eases the view toward FOVDeg (deg, horizontal, the unit of UCameraComponent::FieldOfView) until
	 * ClearFOVOverride(Reason). Several reasons can be set at once: the one set last is the active one, and setting a
	 * reason again makes it the last.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void SetFOVOverride(FName Reason, float FOVDeg);
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void ClearFOVOverride(FName Reason);
	/**
	 * True while any reason's override is active. OutFOVDeg is the value of the reason set last, the one the view eases
	 * toward (deg, horizontal, before the limits' clamp).
	 */
	UFUNCTION(BlueprintPure, Category = "Flight|Camera") bool GetFOVOverride(float& OutFOVDeg) const;

	/**
	 * Takes the chase camera's inertia away until UnblockCameraInertia(Reason), e.g. while aiming: the camera follows with
	 * the plain lag whatever CameraPositionDamping, and the view's offset from the ship eases back to the centre
	 * (FFlightChaseCamera::bInertiaBlocked). Several reasons can block it at once; blocking a reason again changes nothing.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void BlockCameraInertia(FName Reason);
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void UnblockCameraInertia(FName Reason);
	/** True while any reason blocks the chase camera's inertia. */
	UFUNCTION(BlueprintPure, Category = "Flight|Camera") bool IsCameraInertiaBlocked() const;

protected:
	virtual void OnFlightRelocated() {}
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;
	virtual void AsyncPhysicsTickActor(float DeltaTime, float SimTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	/** The camera's arm, a UFlightChaseArmComponent: the engine's spring arm, or the chase camera with bChaseCamera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	/** The body's mesh (collision and mass); its nose direction is the tuning's MeshYawOffsetDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	TObjectPtr<UStaticMesh> BodyMesh;

	/** True: VisualMesh shows the body's mesh and materials. False: VisualMesh stays empty and the game hangs its own model under VisualRoot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	bool bVisualCopiesBody = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	TObjectPtr<UFlightControlTuning> Tuning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FFlightInputActions InputActions;

	/** Priority of the flight's mapping context; a game's own contexts go above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	int32 InputMappingPriority = 0;

private:
	UFUNCTION()
	void OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	const UFlightPlayerSettings* GetPlayerSettings() const;
	FFlightRawInput ReadRawInput() const;
	/** Silences the fields the gameplay blocks mask (BlockInput): the union of every reason's mask. */
	FFlightRawInput ApplyInputBlocks(FFlightRawInput Raw) const;
	void ApplyCameraParams(const FFlightBodyParams& P, const FFlightControlParams& C);
	void ApplyFlightCamera(float DeltaSeconds, const FFlightBodyParams& P, const FFlightControlParams& C, const FQuat& FreeLook, bool bAfterburner);
	void UpdateTelemetry(float DeltaSeconds, const FFlightCommand& Cmd, const FFlightBodyParams& P, const FFlightControlParams& C);

	/** What a ResetTo tells gameplay, in the order it is told. */
	enum class EResetNotification : uint8 { AfterburnerOut, DriftOff, Reset };
	/** A multicast cannot be cut short, so a reset inside an event broadcast does its state work at once but queues its
	 *  notifications; the outermost broadcast sends them when it closes (the flush is a broadcast too). */
	void EnterBroadcast();
	void LeaveBroadcast();

	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> PhysMaterial;

	FFlightBodyParams DefaultBodyParams;
	FFlightControlParams DefaultControlParams;
	FFlightPilot Pilot;
	FFlightVisualTilt Tilt;
	FFlightTelemetry Telemetry;
	FFlightLandingDetector Landing;
	/** The drift's step-to-step state, owned by the physics thread; the game thread never reads it directly. */
	FFlightDriftState DriftState;
	/** The flight generation the physics thread's DriftState belongs to; only the physics thread and the link touch it. */
	uint32 DriftStateGeneration = 0;
	/** The camera's roll: eased from the body's world yaw rate, shown by the camera component's relative roll. The plugin
	 *  owns that component's whole relative rotation (it is set every tick), so a ship that wants a camera pitch or yaw
	 *  sets it on the spring arm. */
	FFlightCameraRoll CameraRoll;
	/** The drift's reported side: plays each snapshot into the frame's drift and boost events and this frame's telemetry. */
	FFlightDriftReporter DriftReporter;
	/** The drift state gameplay has been told: set just before each OnDriftChanged, so a reset closes what it saw. */
	bool bDriftBroadcast = false;
	/** The event broadcasts running now (Tick's, ResetTo's and OnContact's), and the reset notifications waiting for them to end. */
	int32 BroadcastDepth = 0;
	TArray<EResetNotification> PendingResetNotifications;
	FVector PrevVelocity = FVector::ZeroVector;
	double LastHitTime = -1.0e9;
	bool bDebugOverride = false;
	FFlightRawInput DebugInput;
	/** The missing-Enhanced-Input warning is said once per pawn, however often it is possessed. */
	bool bWarnedNoEnhancedInput = false;
	/** The chase camera's no-chase-arm warning is said once per pawn. */
	bool bWarnedNoChaseArm = false;

	/** Gameplay input blocks by reason; GetBlockedInput is their union. */
	TMap<FName, int32> InputBlocks;

	/** Gameplay FOV overrides by reason, in setting order: the last one is the one that applies. ResetTo and
	 *  TeleportTo keep them, like they keep InputBlocks. */
	TArray<TPair<FName, float>> FOVOverrides;

	/** Gameplay camera inertia blocks by reason (BlockCameraInertia). ResetTo and TeleportTo keep them too. */
	TSet<FName> CameraInertiaBlocks;

	/** The afterburner state the last tick reported: OnAfterburnerChanged fires when it changes. */
	bool bAfterburnerLit = false;

	/** Set by ResetTo and TeleportTo: the next camera update drops the spring arm's lag so it snaps to the new pose
	 *  in that frame instead of sweeping across the map. */
	bool bCameraSnapPending = false;

	/** Game thread -> physics thread hand-off, read once per physics step. */
	struct FPhysicsCommand
	{
		FFlightBodyParams BodyParams;
		FFlightControlParams ControlParams;
		FFlightCommand Command;
		/** True while the handbrake is blocked (GetBlockedInput's mask bit): any release physics sees during the block
		 *  discards the charge instead of boosting. */
		bool bHandbrakeCancelled = false;
		bool bValid = false;
	};
	FCriticalSection CommandLock;
	FPhysicsCommand PhysicsCommand;
	/** The drift's thread hand-off, under CommandLock next to the command: gameplay's requests in, one snapshot out. */
	FFlightDriftRequests DriftRequests;
	/** The drift's thread hand-off, under CommandLock next to the requests: the physics thread's post-step state. */
	FFlightDriftSnapshot DriftSnapshot;

	/** The drift spec writes Snapshot and reads Requests under CommandLock; Tick drives the dispatch with no physics. */
	friend class FFlightShipDriftSpec;
};
