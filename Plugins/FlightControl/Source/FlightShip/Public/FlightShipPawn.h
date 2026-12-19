#pragma once

#include "CoreMinimal.h"
#include "FlightBodyParams.h"
#include "FlightCameraRoll.h"
#include "FlightCarry.h"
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

	/**
	 * The latest physics step's drift arc rate (FlightDriftMode::TargetArcRateDeg), deg/s, + = right; 0 when the snapshot
	 * belongs to an older flight generation (after ResetTo, before physics steps the new one).
	 */
	double GetDriftArcRateDegS() const;

	/**
	 * The latest physics step's drift side while the drift is healthy (FlightDriftMode::HealthyDriftSide), +1 right
	 * and -1 left, 0 outside a drift, under grip loss or while the slide is broken; 0 when the snapshot belongs to an
	 * older flight generation (after ResetTo, before physics steps the new one).
	 */
	int32 GetDriftSide() const;

	/**
	 * The player's stick as the flight shapes it (dead zone, curve, pitch inversion), from the current Tick and before
	 * any input block: + = turn right, + = nose up. It is set before OnBeforeCommand fires, so a handler reads this
	 * frame's stick, the first frame's included; between Ticks it holds the last Tick's. False before the first Tick.
	 */
	UFUNCTION(BlueprintPure, Category = "Flight")
	bool GetUnblockedStick(float& OutTurn, float& OutPitch) const;

	UFUNCTION(BlueprintPure, Category = "Flight")
	UStaticMeshComponent* GetBody() const { return Body; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	USceneComponent* GetVisualRoot() const { return VisualRoot; }

	UFUNCTION(BlueprintPure, Category = "Flight")
	UStaticMeshComponent* GetVisualMesh() const { return VisualMesh; }

	/** Active tuning: the Tuning asset's values, or the code defaults when none is set. */
	const FFlightBodyParams& GetBodyParams() const;
	const FFlightControlParams& GetControlParams() const;

	/** The active tuning without SetControlScale: the level-0 ship the chase camera and speed effects measure against. */
	const FFlightControlParams& GetUnscaledControlParams() const;

	/**
	 * Multiplies the active tuning's TopSpeed, its AfterburnerMultiplier, and its TurnRate and PitchRate, for every
	 * reader of GetControlParams; 1 leaves a value as the tuning has it. Acceleration and Deceleration follow both speed
	 * scales, DriftMaxSpeed and DriftBoostSpeed follow the top speed scale. The tuning asset is never written.
	 */
	void SetControlScale(float InTopSpeedScale, float InAfterburnerScale, float InTurnScale);

	/** The control tuning flown this frame: the active one with UFlightPlayerSettings applied. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	void GetEffectiveControlParams(FFlightControlParams& OutControl) const;

	/** Test and smoke hook: while enabled, Input replaces the player's input (input blocks still apply). Only the
	 *  Blueprint node is development-only; C++ calls it in every build. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug", meta = (DevelopmentOnly))
	void SetDebugInputOverride(bool bEnabled, const FFlightRawInput& Input);

	const FFlightInputActions& GetInputActions() const { return InputActions; }

	/** Report a contact resolved outside the body physics. */
	void ReportContact(const FFlightContactEvent& Contact);

	/** Every contact on the body: Chaos hits and those given to ReportContact (the game filters damage). */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightContactSignature OnContact;
	/** After ResetTo. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightResetSignature OnReset;
	/** When the afterburner lights or goes out. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightAfterburnerSignature OnAfterburnerChanged;
	/** When the drift starts or ends. */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightDriftSignature OnDriftChanged;
	/** When releasing the handbrake granted a boost, with its charge level (1-3). */
	UPROPERTY(BlueprintAssignable, Category = "Flight|Events") FFlightDriftBoostSignature OnDriftBoost;

	/**
	 * Each Tick, once the stick is read and shaped (GetUnblockedStick is this frame's) and before the frame's levers are
	 * read into its command: the input blocks (BlockInput), the steer biases (SetSteerBias), the carried velocities
	 * (SetCarryVelocity) and the speed override (SetSpeedOverride) a handler sets or clears here all fly in this same
	 * frame's command. It is the one point where gameplay can act on the current frame's stick and flight state
	 * without a frame of lag and without depending on the tick order of its own component. Native only; the argument
	 * is the Tick's delta time, s. The broadcast is a scope like the Tick's own event block: a handler may call ResetTo
	 * or TeleportTo, its notifications (the afterburner going out, OnReset) are sent when the hook returns, and the
	 * Tick ends there instead of writing this frame's command over the relocation (a reset leaves the cleared command
	 * it made; the next Tick flies on). Handlers after the one that relocated the ship see the relocated ship.
	 *
	 * The frame, in order: the raw input is read; the stick is shaped and cached (GetUnblockedStick); OnBeforeCommand;
	 * the input blocks, the pilot's update and the steer bias; the speed override and the carries; the command is
	 * handed to the physics thread, which steps asynchronously; the camera and the telemetry; the afterburner, drift
	 * and reset events.
	 */
	FFlightBeforeCommandDelegate OnBeforeCommand;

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
	 * Asks the physics thread for a carried velocity for Reason: m/s, world, a velocity the flight law never flies.
	 * Each physics step moves it toward TargetMs at up to RateMs2. The law flies the body's velocity minus every
	 * carried velocity, so grip, the caps and the thrust never touch a carry. Reasons add up. Setting a reason that is
	 * already set changes only its target and rate; setting one that is not set gives it a new serial, so a clear
	 * followed by a set is never merged.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight") void SetCarryVelocity(FName Reason, FVector TargetMs, float RateMs2);
	/**
	 * Drops Reason's carried velocity. Its velocity stays with the ship as its own: there is no jolt. Clearing a reason
	 * that is not set changes nothing and logs once per reason at Log verbosity.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight") void ClearCarryVelocity(FName Reason);
	/**
	 * ClearCarryVelocity(Reason), and the speed it leaves above the cap glides down to the cap at
	 * max(GlideRateMs2, Deceleration), m/s^2, with or without thrust; the cap is the flight law's own (afterburner,
	 * handbrake and upgrades included). The glide ends at the cap, under a speed override, or at ResetTo. A rate that
	 * is not finite or not above 0 only clears the carry.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight") void ReleaseCarryVelocity(FName Reason, float GlideRateMs2);
	/**
	 * The carried velocity physics last published for Reason, m/s, world, but only while the reason is set with the
	 * published serial and of the current carry generation; zero otherwise.
	 */
	UFUNCTION(BlueprintPure, Category = "Flight") FVector GetCarryVelocity(FName Reason) const;
	/** The sum of GetCarryVelocity over every set reason. */
	UFUNCTION(BlueprintPure, Category = "Flight") FVector GetTotalCarryVelocity() const;
	/** The target and rate last commanded for Reason; false when it is not set. */
	UFUNCTION(BlueprintPure, Category = "Flight") bool GetCarryTarget(FName Reason, FVector& OutTargetMs, float& OutRateMs2) const;
	/**
	 * Every set reason's published carried velocity and their total, copied from one snapshot under one lock: callers
	 * that combine several carries must use this rather than several getters.
	 */
	UFUNCTION(BlueprintPure, Category = "Flight") void GetCarrySnapshot(TMap<FName, FVector>& OutByReasonMs, FVector& OutTotalMs) const;
	/**
	 * Holds the speed the flight law flies at SpeedMs (m/s), moving toward it at up to RateMs2 (m/s^2). Follows the FOV
	 * override's rules: several reasons can be set at once, the reason set last applies, and setting a reason again
	 * makes it last.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight") void SetSpeedOverride(FName Reason, float SpeedMs, float RateMs2);
	UFUNCTION(BlueprintCallable, Category = "Flight") void ClearSpeedOverride(FName Reason);
	/** The active speed override, the reason set last: m/s and m/s^2. */
	UFUNCTION(BlueprintPure, Category = "Flight") bool GetSpeedOverride(float& OutSpeedMs, float& OutRateMs2) const;

	/**
	 * Adds a steer bias for Reason until ClearSteerBias(Reason): Turn and Pitch (each clamped to [-1, 1]) are added to the
	 * shaped stick every frame, the sum clamped like the stick, + turning right and + pitching the nose up as the stick
	 * does. A non-zero pitch bias turns the level-off off. Input blocks silence the player's input only, never a bias.
	 * Follows the FOV override's rules: several reasons can be set at once, the reason set last applies, and setting a
	 * reason again makes it last.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight") void SetSteerBias(FName Reason, float Turn, float Pitch);
	UFUNCTION(BlueprintCallable, Category = "Flight") void ClearSteerBias(FName Reason);
	/** The active steer bias, the reason set last: Turn and Pitch in [-1, 1]. */
	UFUNCTION(BlueprintPure, Category = "Flight") bool GetSteerBias(float& OutTurn, float& OutPitch) const;

	/**
	 * An extra rotation of the visible model, on top of the model tilt, in the control frame (X the nose, Y the right):
	 * a roll offset turns about the tilted nose. The body, its collision and the camera stay as they are. Holds until set
	 * again; ResetTo sets it back to identity.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight") void SetVisualRotationOffset(const FQuat& ControlFrameOffset);

	/**
	 * Takes the chase camera's inertia away until UnblockCameraInertia(Reason), e.g. while aiming: the camera follows with
	 * the plain lag whatever CameraPositionDamping, and the view's offset from the ship eases back to the centre
	 * (FFlightChaseCamera::bInertiaBlocked). Several reasons can block it at once; blocking a reason again changes nothing.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void BlockCameraInertia(FName Reason);
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void UnblockCameraInertia(FName Reason);
	/** True while any reason blocks the chase camera's inertia. */
	UFUNCTION(BlueprintPure, Category = "Flight|Camera") bool IsCameraInertiaBlocked() const;
	/**
	 * Holds the chase camera's current framing and curve speed until ReleaseCameraFraming(Reason), e.g. while aiming.
	 * Several reasons can hold it at once; holding a reason again changes nothing. Requires the framing curve and chase arm.
	 * Releasing a reason that is not held logs once per reason per process under LogFlightControl.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void HoldCameraFraming(FName Reason);
	UFUNCTION(BlueprintCallable, Category = "Flight|Camera") void ReleaseCameraFraming(FName Reason);
	/** True while any reason holds the chase camera framing. */
	UFUNCTION(BlueprintPure, Category = "Flight|Camera") bool IsCameraFramingHeld() const;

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
	float TopSpeedScale = 1.f;
	float AfterburnerScale = 1.f;
	float TurnScale = 1.f;
	/** What GetControlParams returns while a scale is on. */
	mutable FFlightControlParams ScaledControlParams;
	FFlightPilot Pilot;
	FFlightVisualTilt Tilt;
	FFlightTelemetry Telemetry;
	FFlightLandingDetector Landing;
	/** The drift's step-to-step state, owned by the physics thread; the game thread never reads it directly. */
	FFlightDriftState DriftState;
	/** The flight generation the physics thread's DriftState belongs to; only the physics thread and the link touch it. */
	uint32 DriftStateGeneration = 0;
	/** The carried velocities as the physics thread stepped them, owned by the physics thread; the game thread reads
	 *  the published snapshot instead. */
	TArray<FFlightCarryState> CarryStates;
	/** The carry generation CarryStates belongs to; a command of another generation empties them first. */
	uint32 CarryStateGeneration = 0;
	/** The last glide serial the physics thread armed. */
	uint32 GlideStateSerial = 0;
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
	/** Counts ResetTo and TeleportTo calls; the Tick compares it around OnBeforeCommand to see a relocation in it. */
	uint32 RelocationCount = 0;
	TArray<EResetNotification> PendingResetNotifications;
	FVector PrevVelocity = FVector::ZeroVector;
	double LastHitTime = -1.0e9;
	bool bDebugOverride = false;
	FFlightRawInput DebugInput;
	/** The stick the current (else the last) Tick shaped from the raw input before the blocks; GetUnblockedStick reports it. */
	float UnblockedStickTurn = 0.f;
	float UnblockedStickPitch = 0.f;
	bool bHasUnblockedStick = false;
	/** The missing-Enhanced-Input warning is said once per pawn, however often it is possessed. */
	bool bWarnedNoEnhancedInput = false;
	/** The chase camera's no-chase-arm warning is said once per pawn. */
	bool bWarnedNoChaseArm = false;

	/** Gameplay input blocks by reason; GetBlockedInput is their union. */
	TMap<FName, int32> InputBlocks;

	/** Gameplay FOV overrides by reason, in setting order: the last one is the one that applies. ResetTo and
	 *  TeleportTo keep them, like they keep InputBlocks. */
	TArray<TPair<FName, float>> FOVOverrides;

	/** One reason's speed override: the speed the flight law holds and how fast the speed may move toward it. */
	struct FSpeedOverrideValue
	{
		float SpeedMs = 0.f;
		float RateMs2 = 0.f;
	};

	/** Gameplay carried velocities, one per reason, each with the serial it was set under. Game thread only: Tick
	 *  copies it into FPhysicsCommand.Carries under CommandLock. */
	TArray<FFlightCarryCommand> Carries;
	/** The next serial a reason that is not set takes; a clear followed by a set is never merged with the one before. */
	uint32 NextCarrySerial = 1;
	/** Bumped by ResetTo: the getters ignore snapshots of an older generation, and the physics thread empties its
	 *  carried velocity states when it sees the new one. */
	uint32 CarryGeneration = 0;
	/** ReleaseCarryVelocity's last glide, game thread: Tick copies both into FPhysicsCommand. */
	uint32 GlideSerial = 0;
	float GlideRateMs2 = 0.f;

	/** Gameplay speed overrides by reason, in setting order: the last one is the one that applies. ResetTo and
	 *  TeleportTo keep them, like they keep the FOV overrides. */
	TArray<TPair<FName, FSpeedOverrideValue>> SpeedOverrides;

	/** Gameplay steer biases by reason, in setting order: the last one is the one that applies. X is the turn and Y the
	 *  pitch, each in [-1, 1]. ResetTo and TeleportTo keep them, like they keep the speed overrides. */
	TArray<TPair<FName, FVector2D>> SteerBiases;

	/** SetVisualRotationOffset's rotation, control frame. ResetTo clears it; TeleportTo keeps it. */
	FQuat VisualRotationOffset = FQuat::Identity;

	/** Gameplay camera inertia blocks by reason (BlockCameraInertia). ResetTo and TeleportTo keep them too. */
	TSet<FName> CameraInertiaBlocks;
	TSet<FName> CameraFramingHolds;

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
		/** The carried velocities to fly this step, one per reason (SetCarryVelocity). */
		TArray<FFlightCarryCommand> Carries;
		/** The carry generation the command belongs to; a step of another generation empties the states first. */
		uint32 CarryGeneration = 0;
		/** ReleaseCarryVelocity's glide: a serial the step has not seen arms the drift state's glide at the rate. It
		 *  rides with Carries so the glide never reaches physics before the carry it releases is dropped. */
		uint32 GlideSerial = 0;
		float GlideRateMs2 = 0.f;
		/** True while the handbrake is blocked (GetBlockedInput's mask bit): any release physics sees during the block
		 *  discards the charge instead of boosting. */
		bool bHandbrakeCancelled = false;
		bool bValid = false;
	};
	mutable FCriticalSection CommandLock;
	FPhysicsCommand PhysicsCommand;
	/** The drift's thread hand-off, under CommandLock next to the command: gameplay's requests in, one snapshot out. */
	FFlightDriftRequests DriftRequests;
	/** The drift's thread hand-off, under CommandLock next to the requests: the physics thread's post-step state. */
	FFlightDriftSnapshot DriftSnapshot;

	/** The physics thread's carried velocities, published after each step with their generation for the getters. */
	struct FCarrySnapshot
	{
		uint32 Generation = 0;
		TArray<FFlightCarryState> States;
	};
	FCarrySnapshot CarrySnapshot;

	/** One order's published carried velocity, or zero when the snapshot is of another generation or serial. Callers
	 *  hold CommandLock (they pass the snapshot) and are on the game thread (Carries). */
	static FVector PublishedCarryVelocity(const FCarrySnapshot& Snapshot, uint32 Generation, const FFlightCarryCommand& Order);

	/** The drift spec writes Snapshot and reads Requests under CommandLock; Tick drives the dispatch with no physics. */
	friend class FFlightShipDriftSpec;
	/** The carry spec writes CarrySnapshot and reads PhysicsCommand under CommandLock; Tick drives the dispatch. */
	friend class FFlightShipCarrySpec;
	friend class FSKKBShipFlowControlSpec;
	/** The steer bias spec reads PhysicsCommand under CommandLock after driving Tick. */
	friend class FFlightShipSteerBiasSpec;
	/** The unblocked stick spec reads PhysicsCommand under CommandLock after driving Tick. */
	friend class FFlightShipUnblockedStickSpec;
	/** The before-command spec reads PhysicsCommand under CommandLock after driving Tick. */
	friend class FFlightShipBeforeCommandSpec;
	/** The expressway rider spec reads the glide an exit release armed. */
	friend class FSKKBExpresswayRiderSpec;
};
