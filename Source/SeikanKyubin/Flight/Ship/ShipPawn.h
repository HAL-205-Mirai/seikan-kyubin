#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/Drive/DriveControlMath.h"
#include "Flight/Control/Jet/JetControlMath.h"
#include "Flight/Control/Jet/JetPilot.h"
#include "Flight/Control/OuterWilds/OuterWildsControlMath.h"
#include "Flight/Control/ShipControlMode.h"
#include "Flight/Control/ShipFlightParams.h"
#include "Flight/Input/ShipInputActions.h"
#include "Flight/Ship/FlightShipQuery.h"
#include "Flight/Ship/RespawnHold.h"
#include "Flight/Telemetry/ShipContact.h"
#include "Flight/Telemetry/ShipTelemetry.h"
#include "GameFramework/Pawn.h"
#include "ShipPawn.generated.h"

class UCameraComponent;
class UParticleSystem;
class UParticleSystemComponent;
class UAudioComponent;
class USoundBase;
class UShipBoostComponent;
class UFlightTuning;
class UPhysicalMaterial;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UNiagaraComponent;
class UPointLightComponent;
class UWarpStreakWidget;

/**
 * The player ship: one simulated rigid body seen through a tail camera, flown from the async physics tick
 * by one of three control laws: Outer Wilds (six-direction thrust), Jet (FCS_Jet keys, Battlefield 6-style
 * energy model) or Drive (left stick drives and turns flat, right stick aims the nose, on the Jet energy model).
 * The pause menu switches between them.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FShipHullDamageEvent,float,Damage);

UCLASS()
class SEIKANKYUBIN_API AShipPawn : public APawn, public IFlightShipQuery
{
	GENERATED_BODY()

public:
    bool bDeliveryAimInputCaptured=false;
    UPROPERTY(BlueprintReadOnly,Category="Flight|Input") bool bMiningAimInputCaptured=false;

	AShipPawn();
    UPROPERTY(BlueprintReadOnly,Category="Flight|Upgrades") int32 EngineUpgradeLevel=0;
    UPROPERTY(BlueprintReadOnly,Category="Flight|Upgrades") int32 FuelTankUpgradeLevel=0;
    UFUNCTION(BlueprintCallable,Category="Flight|Upgrades") void SetPartsUpgrades(int32 Engine,int32 Fuel,int32 Cannon=-1);
    UPROPERTY(BlueprintReadOnly,Category="Flight|Upgrades") int32 CannonUpgradeLevel=0;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Flight|Upgrades") TArray<TObjectPtr<UStaticMeshComponent>> UpgradeVisualParts;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> UpgradeExhausts;
    void RefreshUpgradeAppearance();
    UFUNCTION(BlueprintPure,Category="Flight|Upgrades") FVector GetCannonMuzzlePoint(float Side=1) const;
    void UpdateUpgradeExhausts(bool Active);
    float BaseUpgradeFuelCapacity=100;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flight|Fuel") float MaxShipFuel=100.0f;
    UPROPERTY(BlueprintReadOnly, Category="Flight|Fuel") float ShipFuel=100.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Fuel") float FlightFuelBurn=0.4f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Fuel") float WarpFuelBurn=4.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Fuel") float FuelEfficiency=1.0f;
    UFUNCTION(BlueprintPure, Category="Flight|Fuel") float GetShipFuelPercent() const { return FMath::Clamp(ShipFuel/FMath::Max(MaxShipFuel,1.0f),0.0f,1.0f); }
    UFUNCTION(BlueprintCallable, Category="Flight|Fuel") float RefuelShip(float Amount=-1.0f);
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Flight|Warp Visual") bool bUsePolygonWarpTunnel=true;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Flight|Warp Visual") TObjectPtr<UParticleSystem> PolygonWarpTunnelAsset;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flight|Warp Visual") TObjectPtr<UParticleSystemComponent> WarpTunnel;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight|Warp Visual") float WarpTunnelScale=8;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight|Warp Visual") FVector WarpTunnelOffset=FVector(-40000,0,0);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight|Warp Visual") FRotator WarpTunnelRotation=FRotator(-90,0,0);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight|Warp Visual") bool bUseWarpStreaks=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight|Warp Visual") bool bUseWarpCameraShake=true;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight|Warp Visual",meta=(ClampMin="0",ClampMax="2")) float WarpShakeStrength=0.75f;
    void ConfigureWarpTunnel();
    void UpdateWarpTunnelVisual();
    void StopWarpTunnel();
    UFUNCTION(BlueprintPure, Category="Flight|Warp") bool IsWarpRequested() const { return bWarpRequested; }
    UPROPERTY(BlueprintReadOnly, Category="Flight|Warp") bool bWarpArrivalBraking=false;
    UPROPERTY(BlueprintReadOnly, Category="Flight|Warp") int32 WarpArrivalCount=0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Warp") float ArrivalDecelerationMs=1000.0f;
    UFUNCTION(BlueprintCallable, Category="Flight|Warp") void SetWarpDestination(FVector Center,float ArrivalRadius,bool bEnabled);
    UFUNCTION(BlueprintPure, Category="Flight|Warp") FString GetWarpStatus() const;
    UFUNCTION(BlueprintPure, Category="Flight|Warp") FVector GetWarpArrivalPoint() const { return WarpStopPoint; }

    UPROPERTY(BlueprintAssignable, Category="Flight|Hull") FShipHullDamageEvent OnHullDamaged;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Delivery", meta=(ClampMin="0.05")) float DeliveryOrbitScale=1.4f;
    UPROPERTY(BlueprintReadOnly, Category="Flight") bool bComfortBraking=false;
    UPROPERTY(BlueprintReadOnly, Category="Delivery") bool bDeliveryHUDActive=false; // the delivery director drives the HUD: IFlightShipQuery::IsDeliveryHUDActive
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flight", meta=(ClampMin="10")) float BrakeDecelerationMs=160.0f;
    UFUNCTION(BlueprintCallable, Category="Flight|Debug") void SetBrakeInputOverride(bool bHeld) { bBrakeInputOverride=bHeld; }
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flight|Hull") float MaxHullHealth = 100.0f;
	UPROPERTY(BlueprintReadOnly, Category="Flight|Hull") float HullHealth = 100.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Hull") float ImpactShakeStrength = 1.25f;
	UPROPERTY(BlueprintReadOnly, Category="Flight|Hull") float LastHullDamageTime = -1000.0f;
	UPROPERTY(BlueprintReadOnly, Category="Flight|Hull") int32 AsteroidCollisionCount = 0;
	UFUNCTION(BlueprintPure, Category="Flight|Hull") float GetImpactShakeRemaining() const { return ImpactShakeRemaining; }

	UFUNCTION(BlueprintCallable, Category = "Flight")
	FShipTelemetry GetTelemetry() const { return Telemetry; }

	/** Test hook: while enabled, Input replaces the player's input. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug")
	void SetDebugInputOverride(bool bEnabled, const FShipRawInput& Input);

	/** Test hook: while enabled, Input replaces the player's Jet-mode input. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug")
	void SetJetDebugInputOverride(bool bEnabled, const FJetRawInput& Input);

	/** Test hook: while enabled, Input replaces the player's Drive-mode input. */
	UFUNCTION(BlueprintCallable, Category = "Flight|Debug")
	void SetDriveDebugInputOverride(bool bEnabled, const FDriveRawInput& Input);

	/** The prototype's control modes exist on this ship, so the pause menu shows them and switches them. */
	virtual bool HasControlModes() const override { return true; }

	/** The delivery director drives the HUD while it drives the ship (bDeliveryHUDActive). */
	virtual bool IsDeliveryHUDActive() const override { return bDeliveryHUDActive; }

	/** Switches the control law, keeping position, velocity and attitude. Selecting the active mode does nothing. */
	UFUNCTION(BlueprintCallable, Category = "Flight")
	virtual void SetControlMode(EShipControlMode NewMode) override;

	UFUNCTION(BlueprintPure, Category = "Flight")
	virtual EShipControlMode GetControlMode() const override { return ControlMode; }

	UFUNCTION(BlueprintCallable, Category = "Flight")
	void SetGravityEnabled(bool bEnabled) { bGravityEnabled = bEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Flight")
	bool IsGravityEnabled() const { return bGravityEnabled; }

	/**
	 * Sends the ship back to where it spawned, at rest: no linear or angular velocity, Jet throttle and afterburner
	 * off, free look centred. The control mode and the gravity switch stay as they are. Holding the respawn key for
	 * FRespawnHold::HoldSeconds calls it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Flight")
	void RespawnNow();

	/** How far the respawn key's hold has come, 0..1 (0 while it is up), for the key overlay's progress bar. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	virtual float GetRespawnProgress() const override { return RespawnHold.GetProgress(); }

	/** Active tuning: the Tuning asset's values, or the code defaults when none is set. */
	const FShipFlightParams& GetParams() const;

	/** Active Jet tuning: the Tuning asset's JetParams, or the code defaults when none is set. */
	const FJetControlParams& GetJetParams() const;

	/** Active Drive tuning: the Tuning asset's DriveParams, or the code defaults when none is set. */
	const FDriveControlParams& GetDriveParams() const;

	/** The tuning the flight laws use this frame: the active tuning with the player's settings (invert, mouse sensitivity) applied. */
	UFUNCTION(BlueprintPure, Category = "Flight")
	void GetEffectiveParams(FShipFlightParams& OutParams, FJetControlParams& OutJetParams, FDriveControlParams& OutDriveParams) const;

	const FShipInputActions& GetInputActions() const { return InputActions; }
	const FJetInputActions& GetJetInputActions() const { return JetInputActions; }
	const FDriveInputActions& GetDriveInputActions() const { return DriveInputActions; }

	UFUNCTION(BlueprintCallable, Category = "Flight|Warp")
	void ToggleWarp();

	UFUNCTION(BlueprintPure, Category = "Flight|Warp")
	float GetWarpAmount() const { return WarpBlend; }

	void StartCharging();
	UFUNCTION(BlueprintCallable, Category="Delivery")
	void SetDeliveryOrbit(bool bEnabled, FVector Position, FVector Velocity, FVector Center);
	UFUNCTION(BlueprintPure, Category="Delivery")
	bool IsInDeliveryOrbit() const { return bDeliveryOrbit; }
    void SetDeliveryFacingPoint(FVector Point) { DeliveryFacingPoint=Point; }
    void SetDeliveryCameraAnchor(FVector Position,float PlanetRadius=0) { DeliveryCameraAnchor=Position; DeliveryCameraPlanetRadius=PlanetRadius; }
	void SetSceneBounds(FVector Center, float Radius) { SceneCenter=Center; SceneRadius=Radius; }
	FVector SceneCenter=FVector::ZeroVector;
	float SceneRadius=0.0f;
	void ReleaseWarp();



    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gamepad Prototype", meta=(ClampMin="1",ClampMax="200")) float GamepadAccelerationMs=35;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gamepad Prototype", meta=(ClampMin="1",ClampMax="300")) float GamepadDecelerationMs=60;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gamepad Prototype", meta=(ClampMin="5",ClampMax="300")) float GamepadMaxSpeedMs=100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gamepad Prototype", meta=(ClampMin="10",ClampMax="360")) float GamepadViewSpeedDeg=100;
    UFUNCTION(BlueprintPure, Category="Gamepad Prototype") FVector GetFlightForward() const;
    UFUNCTION(BlueprintPure, Category="Gamepad Prototype") FVector2D GetGamepadViewOffset() const { return GamepadViewOffset; }
    UFUNCTION(BlueprintPure, Category="Gamepad Prototype") bool IsArcadeGamepadActive() const { return bArcadeGamepadActive; }
    UFUNCTION(BlueprintCallable, Category="Flight|Navigation") void SetWarpButtonHeld(bool Held);
    UFUNCTION(BlueprintCallable, Category="Flight|Navigation") void SetEmergencyStopHeld(bool Held);
    UFUNCTION(BlueprintCallable, Category="Flight|Navigation") void ToggleNavigation();
    UFUNCTION(BlueprintCallable, Category="Flight|Navigation") void SetNavigationDestination(FVector Center,float Radius,bool Enabled);
    UFUNCTION(BlueprintPure, Category="Flight|Navigation") bool IsAutoNavigating() const { return bAutoNavigation; }
    UFUNCTION(BlueprintPure, Category="Flight|Navigation") FVector GetNavigationDirection() const { return NavigationDirection; }
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Navigation") float NavigationCruiseSpeedMs=35.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight|Navigation") float ArrivalExitSpeedMs=12.0f;
    UPROPERTY(Transient, BlueprintReadWrite, Category="Flight|Navigation") bool bFlightControlsBlocked=false;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Environment") float EnvironmentControlScale=1;
    UPROPERTY(Transient,BlueprintReadOnly,Category="Environment") float EnvironmentShake=0;
    bool bSessionFrozen=false;
    FVector EnvironmentAcceleration=FVector::ZeroVector;
    void SetNavigationObstacles(const TArray<FVector>& Centers,const TArray<float>& Radii) { NavigationObstacleCenters=Centers;NavigationObstacleRadii=Radii; }
    void WarpButtonPressed() { SetWarpButtonHeld(true); }
    void WarpButtonReleased() { SetWarpButtonHeld(false); }
    void EmergencyPressed() { SetEmergencyStopHeld(true); }
    void EmergencyReleased() { SetEmergencyStopHeld(false); }
    void ReturnToNormalFlight(float SpeedMs=-1.0f,bool StopNavigation=false);
    void UpdateGamepadCamera(float Dt,const FDriveRawInput& Raw);
    void FireForwardCargo();
    void SelectConstantCargo();
    void SelectAcceleratingCargo();
    bool bArcadeGamepadActive=false;
    FVector2D GamepadViewOffset=FVector2D::ZeroVector;
    void UpdateNavigation(float Dt,const FShipInput& Input,const FJetCommand& Jet,const FDriveCommand& Drive);
    bool bWarpButtonHeld=false;
    bool bButtonCharge=false;
    bool bEmergencyStopHeld=false;
    bool bAutoNavigation=false;
    bool bNavigationDestinationEnabled=false;
    bool bNavigationAvoiding=false;
    FVector NavigationCenter=FVector::ZeroVector;
    float NavigationRadius=0;
    FVector NavigationDirection=FVector::ForwardVector;
    float NavigationSpeedLimit=120000;
    float NavigationNormalSpeed=3500;
    float NavigationAlignDot=1;
    TArray<FVector> NavigationObstacleCenters;
    TArray<float> NavigationObstacleRadii;

protected:
	UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") TObjectPtr<UAudioComponent> EngineAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") TObjectPtr<USoundBase> WarpAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") TObjectPtr<USoundBase> ThrusterBurstAudio;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") TObjectPtr<UAudioComponent> WarpPlayback;
    bool bThrustAudioWasActive=false;
    bool bAfterburnerAudioWasActive=false;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Audio") float LastThrusterAudioTime=-1000.0f;
    bool bBrakeInputOverride=false;
    FTransform BaseCameraTransform;
    FTransform DeliveryEntryCameraTransform;
    float DeliveryEntryCameraFOV=90;
    FVector BaseCameraTargetOffset=FVector::ZeroVector;
    FVector DeliveryCameraAnchor=FVector::ZeroVector;
    float DeliveryCameraPlanetRadius=0;
	float ImpactShakeRemaining = 0.0f;
	float ImpactShakeIntensity = 0.0f;
	void UpdateImpactShake(float DeltaSeconds);
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;
	virtual void AsyncPhysicsTickActor(float DeltaTime, float SimTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boost")
	TObjectPtr<UShipBoostComponent> BoostComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	/** Miniature copy of the six thrust cubes, fixed in the lower-left of the camera view. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> MiniGauge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TArray<TObjectPtr<UStaticMeshComponent>> MiniCubes;

	/** Hull mesh; its nose direction is described by the tuning's MeshYawOffsetDeg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	TObjectPtr<UStaticMesh> ShipMesh;

    // Cosmetic replacement leaves the original Chaos body and control basis intact.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UStaticMesh> CosmeticShipMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance", meta=(ClampMin="0.2",ClampMax="3")) float CosmeticSizeMultiplier=1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") float CosmeticYawOffset=0.0f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UStaticMeshComponent> CosmeticHull;
    void RefreshCosmeticHull();


	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	TObjectPtr<UFlightTuning> Tuning;

	/** Control mode at spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	EShipControlMode DefaultControlMode = EShipControlMode::Drive;

	/** Input action and mapping context assets; assigned on BP_Ship. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FShipInputActions InputActions;

	/** Jet-mode input assets (IMC_Jet); assigned on BP_Ship. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FJetInputActions JetInputActions;

	/** Drive-mode input assets (IMC_Drive); assigned on BP_Ship. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FDriveInputActions DriveInputActions;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraComponent> ChargeEffect;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraComponent> BoostEffect;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UPointLightComponent> ChargeFlash;

private:
	UFUNCTION()
	void OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

    void UpdateFuelAndArrival(float Dt,FShipInput& Input,FJetCommand& Jet,FDriveCommand& Drive);
    void BeginWarpStop(FVector StopPoint,bool bAutomatic,const FString& Status);
    FVector WarpDestinationCenter=FVector::ZeroVector;
    FVector WarpStopPoint=FVector::ZeroVector;
    float WarpDestinationRadius=0.0f;
    bool bWarpDestinationEnabled=false;
    bool bAutomaticWarpStop=false;
    float WarpInfoUntil=0.0f;
    FString WarpInfo;
    void ToggleGravity() { bGravityEnabled = !bGravityEnabled; }
	FShipRawInput ReadRawInput() const;
	FJetRawInput ReadJetRawInput() const;
	FDriveRawInput ReadDriveRawInput() const;
	/** True while the respawn key is held (the action is mapped in every mode's context). */
	bool IsRespawnKeyHeld() const;
	/** Adds the active mode's mapping context and removes the others'. */
	void ApplyMappingContexts();
	void ApplyCameraParams(const FShipFlightParams& P);
	void ApplyJetCamera(float DeltaSeconds, const FShipFlightParams& P, const FJetControlParams& J);
	void UpdateTelemetry(float DeltaSeconds, const FShipInput& Shaped, const FShipFlightParams& P);
	void UpdateMiniGauge(const FShipFlightParams& P);
	void DrawReadout(const FShipFlightParams& P) const;

	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> PhysMaterial;

	FShipFlightParams DefaultParams;
	FJetControlParams DefaultJetParams;
	FDriveControlParams DefaultDriveParams;
	EShipControlMode ControlMode = EShipControlMode::Drive;
	FJetPilot JetPilot;
	FRespawnHold RespawnHold;
	/** Where the ship spawned (its PlayerStart); recorded when its components are initialised. */
	FTransform SpawnTransform;
	FShipTelemetry Telemetry;
	FLandingDetector Landing;
	FVector PrevVelocity = FVector::ZeroVector;
	double LastHitTime = -1.0e9;
	bool bGravityEnabled = true;
	bool bDebugOverride = false;
	FShipRawInput DebugInput;
	bool bJetDebugOverride = false;
	FJetRawInput JetDebugInput;
	bool bDriveDebugOverride = false;
	FDriveRawInput DriveDebugInput;

	/** Game thread -> physics thread hand-off, read once per physics step. */
	struct FPhysicsCommand
	{
		EShipControlMode Mode = EShipControlMode::OuterWilds;
		FShipInput Input;
		FShipFlightParams Params;
		FJetCommand Jet;
		FJetControlParams JetParams;
		FDriveCommand Drive;
		FDriveControlParams DriveParams;
		bool bValid = false;
        bool bArcadeGamepad=false;
        float GamepadAcceleration=3500,GamepadDeceleration=6000,GamepadMaxSpeed=10000;
        bool bEmergencyStop=false;
        bool bAutoNavigation=false;
        FVector NavigationDirection=FVector::ForwardVector;
        float NavigationSpeedLimit=120000;
        float NavigationNormalSpeed=3500;
        bool bWarpArrivalBrake=false;
        FVector WarpStopPoint=FVector::ZeroVector;
        float ArrivalDeceleration=100000.0f;
        bool bSessionFrozen=false;
        FVector EnvironmentAcceleration=FVector::ZeroVector;
        float EnvironmentControlScale=1;
        bool bComfortBrake=false;
        float BrakeDeceleration=16000.0f;
		bool bDeliveryOrbit = false;
		FVector DeliveryPosition = FVector::ZeroVector;
		FVector DeliveryVelocity = FVector::ZeroVector;
    FVector DeliveryFacingPoint = FVector::ZeroVector;

		float WarpAcceleration = 0.0f;
		float WarpBlend = 0.0f;
		float WarpSpeed = 0.0f;
		FVector SceneCenter=FVector::ZeroVector;
		float SceneRadius=0.0f;
		float CruiseSpeed = 0.0f;

	};
		bool bDeliveryOrbit = false;
	FVector DeliveryPosition = FVector::ZeroVector;
	FVector DeliveryVelocity = FVector::ZeroVector;
    FVector DeliveryFacingPoint = FVector::ZeroVector;
	FVector DeliveryCenter = FVector::ZeroVector;
	FCriticalSection CommandLock;
	FPhysicsCommand Command;



	UPROPERTY(EditAnywhere, Category = "Flight|Warp", meta = (ClampMin = "100"))
	float WarpSpeedMs = 1200.0f;
	UPROPERTY(Transient)
	TObjectPtr<UWarpStreakWidget> WarpStreaks;
	bool bWarpRequested = false;
	float WarpBlend = 0.0f;
	float WarpChargeElapsed = 0.0f;
	float WarpCruiseSpeed = 0.0f;
	float WarpTimeRemaining = 0.0f;
	float WarpAcceleration = 0.0f;

	bool bFullChargeFlashed = false;

	float BaseFlightFOV = 90.0f;
	float ChargeFOVOffset = 0.0f;


};








