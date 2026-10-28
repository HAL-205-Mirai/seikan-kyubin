#include "Flight/Ship/ShipPawn.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Flight/Ship/ShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Flight/Control/FlightMath.h"
#include "Flight/Control/FlightTuning.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Telemetry/FlightReadout.h"
#include "Flight/Telemetry/MiniGaugeMath.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Flight/Ship/ShipBoostComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Flight/UI/WarpStreakWidget.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

AShipPawn::AShipPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bAsyncPhysicsTickEnabled = true;

	BoostComponent = CreateDefaultSubobject<UShipBoostComponent>(
		TEXT("BoostComponent")
	);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
    CosmeticHull=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CosmeticHull"));
    CosmeticHull->SetupAttachment(Mesh);
    CosmeticHull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CosmeticHull->SetGenerateOverlapEvents(false);
    CosmeticHull->SetCanEverAffectNavigation(false);
    CosmeticHull->SetCastShadow(false);
    CosmeticHull->SetVisibility(false);


	ChargeEffect = CreateDefaultSubobject<UNiagaraComponent>(
		TEXT("ChargeEffect"));
	ChargeEffect->SetupAttachment(Mesh);
	ChargeEffect->SetAutoActivate(false);

	BoostEffect = CreateDefaultSubobject<UNiagaraComponent>(
		TEXT("BoostEffect"));
	BoostEffect->SetupAttachment(Mesh);
	BoostEffect->SetAutoActivate(false);

	ChargeFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("ChargeFlash"));

	ChargeFlash->SetupAttachment(Mesh);
	ChargeFlash->SetIntensity(0.0f);
	ChargeFlash->SetAttenuationRadius(1500.0f);
	ChargeFlash->SetLightColor(FLinearColor(0.2f, 0.6f, 1.0f));
	ChargeFlash->SetCastShadows(false);


	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Mesh->BodyInstance.bSimulatePhysics = true;
	Mesh->BodyInstance.bEnableGravity = false; // gravity comes from FShipFlightParams
	Mesh->BodyInstance.bUseCCD = true;
	Mesh->BodyInstance.LinearDamping = 0.f;
	Mesh->BodyInstance.AngularDamping = 0.f; // the rate controller owns rotation
	Mesh->SetNotifyRigidBodyCollision(true);
	Mesh->SetUseCCD(true);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Mesh);
	SpringArm->PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SpringArm->AddTickPrerequisiteActor(this);
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bInheritPitch = true;
	SpringArm->bInheritYaw = true;
	SpringArm->bInheritRoll = true;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->bDoCollisionTest = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;
    WarpTunnel=CreateDefaultSubobject<UParticleSystemComponent>(TEXT("PolygonWarpTunnel"));
    WarpTunnel->SetupAttachment(Camera);
    WarpTunnel->SetAutoActivate(false);WarpTunnel->bAutoDestroy=false;
    WarpTunnel->SetCollisionEnabled(ECollisionEnabled::NoCollision);WarpTunnel->SetGenerateOverlapEvents(false);
    WarpTunnel->SetCastShadow(false);WarpTunnel->SetOnlyOwnerSee(true);WarpTunnel->SetVisibility(false);
    WarpTunnel->PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    WarpTunnel->AddTickPrerequisiteComponent(SpringArm);
    static ConstructorHelpers::FObjectFinder<UParticleSystem> TunnelAsset(TEXT("/Game/PolygonSciFiSpace/FX/FX_WarpTunnel.FX_WarpTunnel"));
    PolygonWarpTunnelAsset=TunnelAsset.Object;WarpTunnel->SetTemplate(PolygonWarpTunnelAsset);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	// Mini gauge cubes, in EThrustCube order.
	static const TCHAR* CubeNames[] = {
		TEXT("ThrustCubeForward"), TEXT("ThrustCubeBack"), TEXT("ThrustCubeRight"),
		TEXT("ThrustCubeLeft"), TEXT("ThrustCubeUp"), TEXT("ThrustCubeDown"),
	};
	static_assert(UE_ARRAY_COUNT(CubeNames) == MiniGaugeMath::NumCubes, "one name per EThrustCube");
	auto MakeCube = [this](const FName Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Cube = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Cube->SetupAttachment(Parent);
		Cube->SetStaticMesh(CubeMesh.Object);
		Cube->SetCollisionEnabled(ECollisionEnabled::NoCollision); // visual only: no mass, no contacts
		Cube->SetGenerateOverlapEvents(false);
		return Cube;
	};
	MiniGauge = CreateDefaultSubobject<USceneComponent>(TEXT("MiniGauge"));
	MiniGauge->SetupAttachment(Camera);
	for (const TCHAR* CubeName : CubeNames)
	{
		UStaticMeshComponent* Cube = MakeCube(FName(FString(TEXT("Mini")) + CubeName), MiniGauge);
		Cube->SetCastShadow(false); // a screen-space gauge must not shadow the world
		MiniCubes.Add(Cube);
	}

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ChargeAsset(TEXT("/Game/FX/NS_WarpCharge.NS_WarpCharge"));
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> TailAsset(TEXT("/Game/FX/NS_WarpTail.NS_WarpTail"));
	ChargeEffect->SetAsset(ChargeAsset.Object);
	BoostEffect->SetAsset(TailAsset.Object);
	ApplyCameraParams(DefaultParams);
}

const FShipFlightParams& AShipPawn::GetParams() const
{
	return Tuning ? Tuning->Params : DefaultParams;
}

const FJetControlParams& AShipPawn::GetJetParams() const
{
	return Tuning ? Tuning->JetParams : DefaultJetParams;
}

const FDriveControlParams& AShipPawn::GetDriveParams() const
{
	return Tuning ? Tuning->DriveParams : DefaultDriveParams;
}

void AShipPawn::SetControlMode(EShipControlMode NewMode)
{
	if (NewMode == ControlMode)
	{
		return;
	}
	if (bWarpRequested) ToggleWarp();
	ControlMode = NewMode;
	if (UsesJetEnergyModel(ControlMode))
	{
		JetPilot.Enter(Mesh->GetPhysicsLinearVelocity(), FlightMath::ControlToWorld(GetActorQuat(), GetParams()), GetJetParams());
	}
	else
	{
		JetPilot.Exit();
	}
	ApplyMappingContexts();
}

void AShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SpawnTransform = Transform; // where the game mode spawns the ship: its PlayerStart
	if (ShipMesh && Mesh->GetStaticMesh() != ShipMesh)
	{
		Mesh->SetStaticMesh(ShipMesh);
	}
	RefreshCosmeticHull();
	ApplyCameraParams(GetParams());
}

void AShipPawn::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ControlMode = DefaultControlMode;
	SpawnTransform = GetActorTransform(); // a ship placed in the level (construction does not re-run for it in PIE)
}

void AShipPawn::BeginPlay()
{
	Super::BeginPlay();
    RefreshCosmeticHull();
    ConfigureWarpTunnel();
	UE_LOG(LogTemp, Warning, TEXT("BOOST_CODE_LOADED"));
    HullHealth=MaxHullHealth;
    BaseUpgradeFuelCapacity=FMath::Max(MaxShipFuel,1.0f);
    ShipFuel=FMath::Max(MaxShipFuel,1.0f);
    bThrustAudioWasActive=false;
    bAfterburnerAudioWasActive=false;
    BaseCameraTransform=Camera->GetRelativeTransform();
    BaseCameraTargetOffset=SpringArm->TargetOffset;
    ThrusterBurstAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_ThrusterBurst.S_ThrusterBurst"));
    WarpAudio=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_ThrusterPowerUp.S_ThrusterPowerUp"));
    if (USoundBase* Hum=LoadObject<USoundBase>(nullptr,TEXT("/Game/Delivery/Audio/S_ShipHum.S_ShipHum")))
        EngineAudio=UGameplayStatics::SpawnSound2D(this,Hum,0.16f,0.8f,0.0f,nullptr,false,true);

	const FShipFlightParams& P = GetParams();

	// Created before first use, so the Chaos material picks these values up lazily.
	PhysMaterial = NewObject<UPhysicalMaterial>(this, TEXT("ShipPhysicalMaterial"), RF_Transient);
	PhysMaterial->Friction = P.Friction;
	PhysMaterial->Restitution = P.Restitution;
	Mesh->SetPhysMaterialOverride(PhysMaterial);

	Mesh->OnComponentHit.AddDynamic(this, &AShipPawn::OnMeshHit);
	ApplyCameraParams(P);
}

void AShipPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopWarpTunnel();
	if (IsValid(WarpPlayback)) WarpPlayback->Stop();
    if (EngineAudio) EngineAudio->Stop();
	if (WarpStreaks) WarpStreaks->RemoveFromParent();
	Super::EndPlay(EndPlayReason);
}

void AShipPawn::SetDeliveryOrbit(bool bEnabled, FVector Position, FVector Velocity, FVector Center)
{
	if (bEnabled != bDeliveryOrbit)
    {

        // Preserve the actual player's view and ship size at the transition.
        if (bEnabled) {
            DeliveryEntryCameraTransform=Camera->GetComponentTransform();
            DeliveryEntryCameraFOV=Camera->FieldOfView;
            Camera->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
        } else {
            Camera->AttachToComponent(SpringArm,FAttachmentTransformRules::KeepRelativeTransform,USpringArmComponent::SocketName);
            Camera->SetRelativeTransform(BaseCameraTransform);
        }
        RegisterAllActorTickFunctions(true,false);
        Mesh->WakeAllRigidBodies();
        if (bEnabled) { bAutoNavigation=false;bEmergencyStopHeld=false;bWarpButtonHeld=false;bButtonCharge=false;JetPilot.Throttle=0.0f; JetPilot.bAfterburner=false; }
    }
	bDeliveryOrbit = bEnabled;
    if (bEnabled) bWarpArrivalBraking=false;
	DeliveryPosition = Position;
    DeliveryCameraAnchor=Position;
	DeliveryVelocity = Velocity;
	DeliveryCenter = Center;
    DeliveryFacingPoint=Center;
	if (bEnabled)
	{
        StopWarpTunnel();
		bAutoNavigation=false;bEmergencyStopHeld=false;bWarpButtonHeld=false;bButtonCharge=false;
	bWarpRequested = false;
        if (IsValid(WarpPlayback)) WarpPlayback->FadeOut(0.15f,0.0f);
		WarpBlend = 0.0f;
		BoostComponent->bIsCharging = false;
		ChargeEffect->Deactivate();
		BoostEffect->Deactivate();
	}
}

void AShipPawn::UpdateImpactShake(float Dt)
{
    ImpactShakeRemaining=FMath::Max(0.0f,ImpactShakeRemaining-Dt);
    FTransform Pose=BaseCameraTransform;
    if (ImpactShakeRemaining>0.0f)
    {
        const float Elapsed=0.75f-ImpactShakeRemaining;
        const float Envelope=FMath::Min(Elapsed/0.035f,1.0f)*FMath::Square(ImpactShakeRemaining/0.75f);
        const float Strength=Envelope*ImpactShakeIntensity*ImpactShakeStrength;
        const float T=GetWorld()->GetTimeSeconds();
        Pose.AddToTranslation(FVector(FMath::Sin(T*153.0f)*7.0f,FMath::Sin(T*119.0f)*14.0f,FMath::Sin(T*137.0f)*10.0f)*Strength);
        const FRotator Rotation(FMath::Sin(T*113.0f)*8.0f*Strength,FMath::Sin(T*97.0f)*7.0f*Strength,FMath::Sin(T*127.0f)*6.0f*Strength);
        Pose.SetRotation(BaseCameraTransform.GetRotation()*Rotation.Quaternion());
    }
    if (bUseWarpCameraShake && bWarpRequested && !BoostComponent->bIsCharging && !bDeliveryOrbit && !bWarpArrivalBraking) {
        const float Strength=FMath::Clamp(WarpShakeStrength,0.0f,2.0f)*WarpBlend;
        const float T=GetWorld()->GetTimeSeconds();
        // Small additive vibration only; no roll, no camera orbit or steering input changes.
        Pose.AddToTranslation(FVector(FMath::Sin(T*61.0f)*.6f,FMath::Sin(T*73.0f),FMath::Sin(T*83.0f)*1.2f)*Strength);
        const FRotator Vibration(FMath::Sin(T*67.0f)*.09f*Strength,FMath::Sin(T*79.0f)*.06f*Strength,0);
        Pose.SetRotation(Pose.GetRotation()*Vibration.Quaternion());
    }
    if (EnvironmentShake>0) {
        const float T=GetWorld()->GetTimeSeconds(),S=EnvironmentShake;
        Pose.AddToTranslation(FVector(0,FMath::Sin(T*79)*22,FMath::Sin(T*97)*17)*S);
        Pose.SetRotation(Pose.GetRotation()*FRotator(FMath::Sin(T*71)*2*S,FMath::Sin(T*83)*1.5f*S,FMath::Sin(T*63)*S).Quaternion());
    }
    if (bDeliveryOrbit) Camera->SetWorldTransform(Pose.GetRelativeTransform(BaseCameraTransform)*DeliveryEntryCameraTransform);
    else Camera->SetRelativeTransform(Pose);
}

void AShipPawn::RespawnNow()
{
    StopWarpTunnel();
    bAutoNavigation=false;bEmergencyStopHeld=false;bWarpButtonHeld=false;bButtonCharge=false;
    GamepadViewOffset=FVector2D::ZeroVector;
    bWarpArrivalBraking=false;
    ShipFuel=FMath::Clamp(FMath::Max(ShipFuel,15.0f),0.0f,MaxShipFuel);
	SetDeliveryOrbit(false,FVector::ZeroVector,FVector::ZeroVector,FVector::ZeroVector);
    HullHealth=MaxHullHealth;
    bThrustAudioWasActive=false;
    bAfterburnerAudioWasActive=false;
    LastHullDamageTime=-1000.0f;
    ImpactShakeRemaining=0.0f;
    Camera->SetRelativeTransform(BaseCameraTransform);
	SetActorLocationAndRotation(SpawnTransform.GetLocation(), SpawnTransform.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	Mesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Mesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	PrevVelocity = FVector::ZeroVector; // no fake impact from the jump in velocity
	// At rest: the throttle follows the zero forward speed, the afterburner is off and the free look centred.
	JetPilot.Enter(FVector::ZeroVector, FlightMath::ControlToWorld(GetActorQuat(), GetParams()), GetJetParams());

	bWarpRequested = false;
        if (IsValid(WarpPlayback)) WarpPlayback->FadeOut(0.15f,0.0f);
	WarpBlend = 0.0f;
	WarpChargeElapsed = 0.0f;
	if (WarpStreaks) WarpStreaks->Amount = 0.0f;
	WarpTimeRemaining = 0.0f;
	WarpAcceleration = 0.0f;

	BoostComponent->bIsCharging = false;
	BoostComponent->CurrentCharge = 0.0f;

	ChargeEffect->Deactivate();
	BoostEffect->Deactivate();

	{
		FScopeLock Lock(&CommandLock);
		Command.WarpAcceleration = 0.0f;
		Command.WarpBlend = 0.0f;
        Command.bWarpArrivalBrake=false;
        Command.bEmergencyStop=false;Command.bAutoNavigation=false;
	}
    bFullChargeFlashed = false;
    ChargeFlash->SetIntensity(0.0f);
    ChargeFOVOffset = 0.0f;
    ApplyCameraParams(GetParams());
}

void AShipPawn::SetPartsUpgrades(int32 Engine,int32 Fuel,int32 Cannon)
{
    const int PreviousEngine=EngineUpgradeLevel,PreviousFuel=FuelTankUpgradeLevel,PreviousCannon=CannonUpgradeLevel;
    EngineUpgradeLevel=FMath::Clamp(Engine,0,3);FuelTankUpgradeLevel=FMath::Clamp(Fuel,0,3);
    if (Cannon>=0) CannonUpgradeLevel=FMath::Clamp(Cannon,0,3);
    const float PreviousCapacity=MaxShipFuel;
    MaxShipFuel=BaseUpgradeFuelCapacity*(1.0f+.5f*FuelTankUpgradeLevel);
    ShipFuel=FMath::Clamp(ShipFuel+FMath::Max(0.0f,MaxShipFuel-PreviousCapacity),0.0f,MaxShipFuel);
    if (PreviousEngine!=EngineUpgradeLevel || PreviousFuel!=FuelTankUpgradeLevel || PreviousCannon!=CannonUpgradeLevel) RefreshUpgradeAppearance();
}

void AShipPawn::GetEffectiveParams(FShipFlightParams& OutParams, FJetControlParams& OutJetParams, FDriveControlParams& OutDriveParams) const
{
	OutParams = GetParams();
	OutJetParams = GetJetParams();
	OutDriveParams = GetDriveParams();
	const APlayerController* PC = Cast<APlayerController>(Controller);
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (const UFlightInputSettings* Settings = LocalPlayer ? LocalPlayer->GetSubsystem<UFlightInputSettings>() : nullptr)
	{
		Settings->ApplyToTuning(OutParams, OutJetParams, OutDriveParams);
	}
    const float EngineMultiplier=1.0f+.2f*FMath::Clamp(EngineUpgradeLevel,0,3);
    OutParams.ForwardAccel*=EngineMultiplier;
    OutJetParams.MaxThrustAccel*=EngineMultiplier;
    OutDriveParams.StickThrustAccel*=EngineMultiplier;
}

void AShipPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
    if (bSessionFrozen) { FScopeLock Lock(&CommandLock);Command.bSessionFrozen=true;Mesh->SetPhysicsLinearVelocity(FVector::ZeroVector);Mesh->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);return; }
    const APlayerController* BrakePC=Cast<APlayerController>(Controller);
    bComfortBraking=!bDeliveryOrbit && (bBrakeInputOverride || (BrakePC && BrakePC->IsInputKeyDown(EKeys::B)));
    if (bComfortBraking && bWarpRequested) ToggleWarp();

	if (bWarpRequested && BoostComponent->bIsCharging)
	{
		WarpChargeElapsed += DeltaSeconds;
		if (WarpChargeElapsed >= FMath::Max(BoostComponent->CurrentTime, 0.001f) && (!bAutoNavigation || NavigationAlignDot>0.97f)) ReleaseWarp();
	}
	const bool bCruising = bWarpRequested && !BoostComponent->bIsCharging;
	WarpBlend = FMath::FInterpConstantTo(WarpBlend, bCruising ? 1.0f : 0.0f, DeltaSeconds, bCruising ? 0.5f : 0.4f);
	if (WarpBlend <= 0.0f && !bWarpRequested) BoostEffect->Deactivate();
	if (IsLocallyControlled() && !WarpStreaks && bUseWarpStreaks)
	{
		if (APlayerController* PC = Cast<APlayerController>(Controller))
		{
			WarpStreaks = CreateWidget<UWarpStreakWidget>(PC);
			WarpStreaks->AddToViewport(1);
			WarpStreaks->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	if (WarpStreaks) WarpStreaks->Amount = bUseWarpStreaks && bCruising ? WarpBlend : 0.0f;
	Camera->PostProcessSettings.bOverride_SceneFringeIntensity = true;
	Camera->PostProcessSettings.SceneFringeIntensity = bUsePolygonWarpTunnel ? 0.0f : WarpBlend * 3.0f;
    UpdateWarpTunnelVisual();

    if (BoostComponent->bIsCharging)
    {
        const float Percent = FMath::Clamp(
            BoostComponent->CurrentCharge / FMath::Max(BoostComponent->CurrentTime, 0.001f),
            0.0f, 1.0f);
        ChargeEffect->SetVariableFloat(TEXT("User.ChargePercent"), Percent);
        if (Percent >= 0.99f && !bFullChargeFlashed)
        {
            bFullChargeFlashed = true;
            ChargeFlash->SetIntensity(50000.0f);
        }
    }
    // Fade the charge flash independently of the input key.
    ChargeFlash->SetIntensity(FMath::FInterpTo(
        ChargeFlash->Intensity, 0.0f, DeltaSeconds, 8.0f));

	FShipFlightParams P;
	FJetControlParams J;
	FDriveControlParams D;
	GetEffectiveParams(P, J, D);
	if (RespawnHold.Update(IsRespawnKeyHeld(), DeltaSeconds))
	{
		RespawnNow();
	}
	FShipInput Shaped;
	FJetCommand Jet;
	FDriveCommand Drive;
    FDriveRawInput DriveRaw;
    bArcadeGamepadActive=false;
	if (!bDeliveryOrbit && ControlMode == EShipControlMode::Jet)
	{
		Jet = JetPilot.Update(ReadJetRawInput(), DeltaSeconds, P, J);
		Shaped.bAutoLevel = Jet.bAutoLevel;
	}
	else if (!bDeliveryOrbit && ControlMode == EShipControlMode::Drive)
	{
        DriveRaw=ReadDriveRawInput();
        if (bMiningAimInputCaptured) { DriveRaw.Throttle=0;DriveRaw.Move.Y=0;DriveRaw.bAfterburner=false; }
        bArcadeGamepadActive=DriveRaw.bArcadeGamepad;
        Jet=JetPilot.Update(DriveMath::JetInput(DriveRaw),DeltaSeconds,P,J);
        Drive=DriveMath::ShapeInput(DriveRaw,P);
        if (bArcadeGamepadActive) {
            JetPilot.Throttle=0;JetPilot.bAfterburner=false;Jet=FJetCommand();
            Drive.Thrust=DriveRaw.Throttle>0.05f ? DriveRaw.Throttle : 0;
            Drive.Aim=FVector2D::ZeroVector;
        }
	}
	else if (!bDeliveryOrbit)
	{
		Shaped = OuterWildsMath::ShapeInput(ReadRawInput(), P);
	}
    if (bMiningAimInputCaptured) { JetPilot.Throttle=0;JetPilot.bAfterburner=false;Jet.Throttle=0;Jet.bAfterburner=false;Drive.Thrust=0;Shaped.Vertical=0; }
	if (bComfortBraking)
    {
        JetPilot.Throttle=0.0f; JetPilot.bAfterburner=false;
        Jet.Throttle=0.0f; Jet.bAfterburner=false;
    }
    UpdateNavigation(DeltaSeconds,Shaped,Jet,Drive);
    UpdateFuelAndArrival(DeltaSeconds,Shaped,Jet,Drive);
    if (bEmergencyStopHeld && EnvironmentAcceleration.IsNearlyZero()) {
        Shaped=FShipInput();Jet=FJetCommand();Drive=FDriveCommand();
        JetPilot.Throttle=0;JetPilot.bAfterburner=false;
        Mesh->SetPhysicsLinearVelocity(FVector::ZeroVector);Mesh->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    }
    Shaped.bGravity = bGravityEnabled && !bEmergencyStopHeld;
	{
		FScopeLock Lock(&CommandLock);
        Command.bSessionFrozen=bSessionFrozen;
        Command.EnvironmentAcceleration=EnvironmentAcceleration;
        Command.EnvironmentControlScale=EnvironmentControlScale;
        Command.bArcadeGamepad=bArcadeGamepadActive;
        Command.GamepadAcceleration=FMath::Clamp(GamepadAccelerationMs,1.0f,200.0f)*100;
        Command.GamepadDeceleration=FMath::Clamp(GamepadDecelerationMs,1.0f,300.0f)*100;
        Command.GamepadMaxSpeed=FMath::Clamp(GamepadMaxSpeedMs,5.0f,300.0f)*100;
        Command.bEmergencyStop=bEmergencyStopHeld;
        Command.bAutoNavigation=bAutoNavigation;
        Command.NavigationDirection=NavigationDirection;
        Command.NavigationSpeedLimit=NavigationSpeedLimit;
        Command.NavigationNormalSpeed=NavigationNormalSpeed;
		Command.Mode = ControlMode;
		Command.Input = Shaped;
		Command.Params = P;
		Command.Jet = Jet;
		Command.JetParams = J;
		Command.Drive = Drive;
		Command.DriveParams = D;
		Command.WarpAcceleration = 0.0f;
		Command.WarpBlend = WarpBlend;
		Command.WarpSpeed = FMath::Max(WarpSpeedMs * 100.0f, WarpCruiseSpeed);
		Command.CruiseSpeed = WarpCruiseSpeed;
        Command.bWarpArrivalBrake=bWarpArrivalBraking;
        Command.WarpStopPoint=WarpStopPoint;
        Command.ArrivalDeceleration=FMath::Max(ArrivalDecelerationMs,100.0f)*100.0f;
        Command.bComfortBrake=bComfortBraking;
        Command.BrakeDeceleration=FMath::Max(bWarpArrivalBraking ? ArrivalDecelerationMs : BrakeDecelerationMs,10.0f)*100.0f;
        Command.bDeliveryOrbit = bDeliveryOrbit;
		Command.DeliveryPosition = DeliveryPosition;
		Command.DeliveryVelocity = DeliveryVelocity;
        Command.DeliveryFacingPoint = DeliveryFacingPoint;
		Command.SceneCenter = SceneCenter;
		Command.SceneRadius = SceneRadius;
		Command.bValid = true;
	}
	if (UsesJetEnergyModel(ControlMode))
	{
		ApplyJetCamera(DeltaSeconds, P, J);
	}
	else
	{
		ApplyCameraParams(P);
	}
    UpdateGamepadCamera(DeltaSeconds,DriveRaw);
	if (!bDeliveryOrbit)
	{
        SpringArm->TargetOffset=BaseCameraTargetOffset;
		SpringArm->bEnableCameraLag = true;
		SpringArm->bEnableCameraRotationLag = true;
		SpringArm->CameraLagSpeed = FMath::Lerp(12.0f,30.0f,WarpBlend);
        SpringArm->CameraLagMaxDistance = 300.0f;
        SpringArm->TargetArmLength *= FMath::Lerp(1.0f,0.8f,WarpBlend);
		SpringArm->CameraRotationLagSpeed = 10.0f;
		SpringArm->bUseCameraLagSubstepping = true;
		SpringArm->CameraLagMaxTimeStep = 1.0f / 120.0f;
	}
    float TargetOffset = 0.0f;
    if (WarpBlend > 0.0f)
    {
        TargetOffset = 12.0f * WarpBlend;
    }
    else if (BoostComponent->bIsCharging)
    {
        const float Percent = FMath::Clamp(
            BoostComponent->CurrentCharge / FMath::Max(BoostComponent->CurrentTime, 0.001f),
            0.0f, 1.0f);
        TargetOffset = Percent * 8.0f;
    }
    ChargeFOVOffset = FMath::FInterpTo(ChargeFOVOffset, TargetOffset, DeltaSeconds, 5.0f);
    Camera->SetFieldOfView(bDeliveryOrbit ? DeliveryEntryCameraFOV : FMath::Clamp(BaseFlightFOV + ChargeFOVOffset, 5.0f, 150.0f));

	UpdateTelemetry(DeltaSeconds, Shaped, P);
	UpdateMiniGauge(P);
    const bool bThrustActive=!bDeliveryOrbit && !bComfortBraking && WarpBlend<0.1f && (UsesJetEnergyModel(ControlMode) ? Telemetry.Throttle>0.05f : Telemetry.ThrustInput.SizeSquared()>0.01f);
    UpdateUpgradeExhausts(bThrustActive || (!bDeliveryOrbit && Drive.Thrust>.05f) || (bWarpRequested && !bDeliveryOrbit));
    const bool bAfterburnerActive=bThrustActive && Telemetry.bAfterburner;
    if (((bThrustActive && !bThrustAudioWasActive) || (bAfterburnerActive && !bAfterburnerAudioWasActive)) && GetWorld()->GetTimeSeconds()-LastThrusterAudioTime>1.0f)
    {
        if (ThrusterBurstAudio) UGameplayStatics::PlaySound2D(this,ThrusterBurstAudio,bAfterburnerActive ? 0.65f : 0.4f,bAfterburnerActive ? 1.1f : 1.0f);
        LastThrusterAudioTime=GetWorld()->GetTimeSeconds();
    }
    bThrustAudioWasActive=bThrustActive;
    bAfterburnerAudioWasActive=bAfterburnerActive;
	DrawReadout(P);
	UpdateImpactShake(DeltaSeconds);
    if (EngineAudio)
    {
        const float Speed=Mesh->GetPhysicsLinearVelocity().Size()/100.0f;
        EngineAudio->SetVolumeMultiplier(FMath::Lerp(0.16f,0.42f,FMath::Clamp(Speed/100.0f,0.0f,1.0f)));
        EngineAudio->SetPitchMultiplier(FMath::Lerp(0.8f,1.25f,FMath::Clamp(Speed/100.0f,0.0f,1.0f)));
    }
}

void AShipPawn::DrawReadout(const FShipFlightParams& P) const
{
	if (!GEngine || !IsLocallyControlled())
	{
		return;
	}
	const TArray<FReadoutLine> Lines = (P.bShowReadout && !bDeliveryOrbit && !bDeliveryHUDActive) ? FlightReadout::Build(Telemetry, P, GetJetParams()) : TArray<FReadoutLine>();
	for (const int32 Key : FlightReadout::Keys())
	{
		if (!Lines.ContainsByPredicate([Key](const FReadoutLine& Line) { return Line.Key == Key; }))
		{
			GEngine->RemoveOnScreenDebugMessage(Key);
		}
	}
	// On-screen messages stack newest on top, so add bottom-up to read top-down.
	for (int32 Index = Lines.Num() - 1; Index >= 0; --Index)
	{
		GEngine->AddOnScreenDebugMessage(Lines[Index].Key, 0.f, Lines[Index].Color, Lines[Index].Text);
	}
}

void AShipPawn::UpdateMiniGauge(const FShipFlightParams& P)
{
	// Jet and Drive only thrust along the nose, so the six-direction gauge has nothing to show.
	const bool bShow = P.bShowMiniGauge && ControlMode == EShipControlMode::OuterWilds;
	MiniGauge->SetVisibility(bShow, true);
	if (!bShow)
	{
		return;
	}
	float Aspect = 16.f / 9.f;
	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		int32 Width = 0, Height = 0;
		PC->GetViewportSize(Width, Height);
		if (Width > 0 && Height > 0)
		{
			Aspect = static_cast<float>(Width) / Height;
		}
	}
	MiniGauge->SetRelativeLocationAndRotation(MiniGaugeMath::Anchor(Camera->FieldOfView, Aspect, P), MiniGaugeMath::Rotation(P));
	for (int32 Index = 0; Index < MiniCubes.Num(); ++Index)
	{
		const EThrustCube Cube = static_cast<EThrustCube>(Index);
		const float Length = MiniGaugeMath::CubeLength(Cube, Telemetry.ThrustInput, P);
		MiniCubes[Index]->SetRelativeTransform(MiniGaugeMath::CubeTransform(Cube, Length, P));
	}
}

void AShipPawn::AsyncPhysicsTickActor(float DeltaTime, float SimTime)
{
	// Deliberately not calling Super: it only forwards to a Blueprint event, which should not run on the physics thread.
	FPhysicsCommand Cmd;
	{
		FScopeLock Lock(&CommandLock);
		Cmd = Command;
	}
	FBodyInstanceAsyncPhysicsTickHandle Body = Mesh->GetBodyInstanceAsyncPhysicsTickHandle();
	if (!Cmd.bValid || !Body)
	{
		return;
	}

	const FQuat MeshWorld = Body->R();
	const FQuat ControlWorld = FlightMath::ControlToWorld(MeshWorld, Cmd.Params);

    if (Cmd.bSessionFrozen) { Body->SetV(FVector::ZeroVector);Body->SetW(FVector::ZeroVector);return; }
    if (Cmd.bEmergencyStop && Cmd.EnvironmentAcceleration.IsNearlyZero() && !Cmd.bDeliveryOrbit) { Body->SetV(FVector::ZeroVector);Body->SetW(FVector::ZeroVector);return; }
	if (Cmd.bDeliveryOrbit)
	{
		const FVector Accel = ((Cmd.DeliveryPosition - Body->X()) * 12.0 + (Cmd.DeliveryVelocity - Body->V()) * 7.0).GetClampedToMaxSize(30000.0);
		Body->AddForce(Accel * Body->M());
		const FQuat DesiredControl=(Cmd.DeliveryFacingPoint-Body->X()).GetSafeNormal().Rotation().Quaternion();
		FQuat Error = DesiredControl * ControlWorld.Inverse();
		if (Error.W < 0.0) Error = FQuat(-Error.X, -Error.Y, -Error.Z, -Error.W);
		FVector Axis; float Angle;
		Error.ToAxisAndAngle(Axis, Angle);
		const FVector Angular = Axis * Angle * 8.0 - Body->W() * 5.0;
		const FQuat InertiaWorld = MeshWorld * Body->RotationOfMass();
		Body->AddTorque(FlightMath::TorqueForAngularAccel(InertiaWorld, FVector(Body->I()), Angular.GetClampedToMaxSize(12.0)));
		return;
	}
	// Both control laws work in accelerations; scale by mass and inertia once, here.
	FVector LinearAccel;
	FVector AngularAccel;
	if (Cmd.Mode == EShipControlMode::Jet)
	{
		const FVector Velocity = Body->V();
		LinearAccel = JetMath::LinearAccelWorld(ControlWorld, Velocity, Cmd.Input.bGravity, Cmd.Jet, Cmd.JetParams, Cmd.Params, DeltaTime);
		AngularAccel = JetMath::AngularAccelWorld(ControlWorld, Body->W(), Velocity.Size() / FlightMath::CmPerMeter, Cmd.Jet, Cmd.JetParams);
	}
	else if (Cmd.Mode == EShipControlMode::Drive)
	{
		LinearAccel = DriveMath::LinearAccelWorld(ControlWorld, Body->V(), Cmd.Input.bGravity, Cmd.Jet, Cmd.Drive, Cmd.JetParams, Cmd.DriveParams, Cmd.Params, DeltaTime);
		AngularAccel = DriveMath::AngularAccelWorld(ControlWorld, Body->W(), Cmd.Drive, Cmd.DriveParams, Cmd.JetParams);
	}
	else
	{
		LinearAccel = OuterWildsMath::LinearAccelWorld(ControlWorld, Body->V(), Cmd.Input, Cmd.Params);
		AngularAccel = OuterWildsMath::AngularAccelWorld(ControlWorld, Body->W(), Cmd.Input, Cmd.Params);
	}
    if (Cmd.bArcadeGamepad && !Cmd.bAutoNavigation) {
        const FVector Desired=ControlWorld.GetForwardVector()*Cmd.GamepadMaxSpeed*FMath::Clamp(Cmd.Drive.Thrust,0.0f,1.0f);
        const float Limit=Desired.SizeSquared()>Body->V().SizeSquared() ? Cmd.GamepadAcceleration : Cmd.GamepadDeceleration;
        LinearAccel=((Desired-Body->V())/FMath::Max(DeltaTime,0.001f)).GetClampedToMaxSize(Limit);
    }
    if (Cmd.bAutoNavigation && !Cmd.bWarpArrivalBrake) {
        FQuat Desired=FRotationMatrix::MakeFromXZ(Cmd.NavigationDirection,FVector::UpVector).ToQuat();
        FQuat Error=Desired*ControlWorld.Inverse();if (Error.W<0) Error=FQuat(-Error.X,-Error.Y,-Error.Z,-Error.W);
        FVector Axis;float Angle;Error.ToAxisAndAngle(Axis,Angle);
        const FVector AngularTarget=Axis*FMath::Min(Angle*2.5f,1.2f);
        AngularAccel=((AngularTarget-Body->W())*5.0).GetClampedToMaxSize(4.0);
        const float Alignment=FMath::Clamp(static_cast<float>(FVector::DotProduct(ControlWorld.GetForwardVector(),Cmd.NavigationDirection)),0.0f,1.0f);
        const FVector Target=ControlWorld.GetForwardVector()*FMath::Min(Cmd.NavigationNormalSpeed,Cmd.NavigationSpeedLimit)*Alignment*Alignment;
        LinearAccel=((Target-Body->V())*3.0).GetClampedToMaxSize(4000.0);
    }
	if (Cmd.WarpBlend > 0.0f)
	{
		const float Blend = FMath::SmoothStep(0.0f, 1.0f, Cmd.WarpBlend);
        float Speed=FMath::Lerp(Cmd.CruiseSpeed,Cmd.WarpSpeed,Blend);
        if (Cmd.bAutoNavigation) Speed=FMath::Min(Speed,Cmd.NavigationSpeedLimit);
        FVector Target=ControlWorld.GetForwardVector()*Speed;
        if (Cmd.SceneRadius > 0.0f)
        {
            const FVector Relative=Body->X()-Cmd.SceneCenter;
            const FVector Outward=Relative.GetSafeNormal();
            const double Remaining=FMath::Max(0.0,Cmd.SceneRadius*0.90-Relative.Size());
            const double Allowed=FMath::Sqrt(2.0*20000.0*Remaining);
            const double Requested=FVector::DotProduct(Target,Outward);
            if (Requested>Allowed) Target-=Outward*(Requested-Allowed);
        }
		// Rate-limited velocity controller replaces aerodynamic drag during warp.
		LinearAccel = ((Target - Body->V()) * FMath::Min(8.0f, 1.0f / FMath::Max(DeltaTime, 0.001f))).GetClampedToMaxSize(100000.0f);
	}
    if (Cmd.bWarpArrivalBrake)
    {
        const FVector ToStop=Cmd.WarpStopPoint-Body->X();
        const double Distance=ToStop.Size();
        // Reserve half the available braking authority for velocity tracking and late frame updates.
        const double Speed=FMath::Min(FMath::Sqrt(Cmd.ArrivalDeceleration*Distance),Distance*3.0);
        const FVector Desired=ToStop.GetSafeNormal()*Speed;
        LinearAccel=((Desired-Body->V())*8.0).GetClampedToMaxSize(Cmd.ArrivalDeceleration);
    }
	if (Cmd.SceneRadius > 0.0f)
    {
        const FVector Relative=Body->X()-Cmd.SceneCenter;
        const double Penetration=Relative.Size()-Cmd.SceneRadius*0.90;
        if (Penetration>0.0)
        {
            const FVector Outward=Relative.GetSafeNormal();
            const double Speed=FMath::Max(0.0,FVector::DotProduct(Body->V(),Outward));
            LinearAccel-=Outward*FMath::Min(100000.0,Penetration*4.0+Speed*8.0);
        }
    }
    if (Cmd.bComfortBrake)
    {
        const FVector Velocity=Body->V();
        const double Decel=FMath::Min(static_cast<double>(Cmd.BrakeDeceleration),Velocity.Size()/FMath::Max(DeltaTime,0.001f));
        LinearAccel=-Velocity.GetSafeNormal()*Decel;
    }
    LinearAccel=LinearAccel*Cmd.EnvironmentControlScale+Cmd.EnvironmentAcceleration;
    AngularAccel*=Cmd.EnvironmentControlScale;
    Body->AddForce(LinearAccel * Body->M());
	const FQuat InertiaWorld = MeshWorld * Body->RotationOfMass();
	Body->AddTorque(FlightMath::TorqueForAngularAccel(InertiaWorld, FVector(Body->I()), AngularAccel));
}

void AShipPawn::ApplyCameraParams(const FShipFlightParams& P)
{
	SpringArm->SetRelativeRotation(FRotator(0.0, P.MeshYawOffsetDeg, 0.0));
	SpringArm->TargetArmLength = P.ArmLength * FlightMath::CmPerMeter;
	SpringArm->SocketOffset = FVector(0.0, 0.0, P.CameraHeight * FlightMath::CmPerMeter);
	SpringArm->ProbeSize = P.CameraProbeRadius * FlightMath::CmPerMeter;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->bDoCollisionTest = true;
	BaseFlightFOV = P.CameraFOV;
	Camera->SetFieldOfView(BaseFlightFOV);
}

void AShipPawn::ApplyJetCamera(float DeltaSeconds, const FShipFlightParams& P, const FJetControlParams& J)
{
	SpringArm->SetRelativeRotation(JetMath::ArmRotation(JetPilot.FreeLookOffset, P.MeshYawOffsetDeg));
	SpringArm->TargetArmLength = J.ArmLength * FlightMath::CmPerMeter;
	SpringArm->SocketOffset = FVector(0.0, 0.0, J.CameraHeight * FlightMath::CmPerMeter);
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = J.CameraLagSpeed;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = J.CameraRotationLagSpeed;
	SpringArm->bDoCollisionTest = J.bCameraCollisionTest;
	BaseFlightFOV = JetMath::UpdateFOV(BaseFlightFOV, JetPilot.bAfterburner, DeltaSeconds, J);
	Camera->SetFieldOfView(BaseFlightFOV);
}

void AShipPawn::UpdateTelemetry(float DeltaSeconds, const FShipInput& Shaped, const FShipFlightParams& P)
{
	const FVector Velocity = Mesh->GetPhysicsLinearVelocity();
	ShipTelemetry::SplitVelocity(Velocity, Telemetry.SpeedMs, Telemetry.HSpeedMs, Telemetry.VSpeedMs);

	FHitResult Ground;
	const FVector Start = GetActorLocation();
	const FVector End = Start - FVector(0.0, 0.0, P.AltitudeTraceRange * FlightMath::CmPerMeter);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipAltitude), false, this);
	Telemetry.bHasGround = GetWorld()->LineTraceSingleByChannel(Ground, Start, End, ECC_Visibility, Query);
	Telemetry.AltitudeM = Telemetry.bHasGround ? ShipTelemetry::AltitudeFromTrace(Ground.Distance, P) : 0.f;

	const FQuat ControlWorld = FlightMath::ControlToWorld(GetActorQuat(), P);
	FlightMath::PitchRollDeg(ControlWorld, Telemetry.PitchDeg, Telemetry.RollDeg);
	Telemetry.RatesDeg = FlightMath::AngVelToPilotRates(ControlWorld.UnrotateVector(Mesh->GetPhysicsAngularVelocityInRadians()));

	const bool bContact = ShipContact::IsInContact(GetWorld()->GetTimeSeconds() - LastHitTime, Telemetry.bHasGround, Telemetry.AltitudeM, P);
	const float AngularSpeedDeg = static_cast<float>(Mesh->GetPhysicsAngularVelocityInDegrees().Size());
	Telemetry.bLanded = Landing.Update(bContact, Telemetry.SpeedMs, AngularSpeedDeg, DeltaSeconds, P);
	Telemetry.bAutoLevel = Shaped.bAutoLevel;
	Telemetry.bBraking = Shaped.bBrake;
	Telemetry.bGravityOn = Shaped.bGravity;
	Telemetry.ThrustInput = Shaped.bBrake
		? OuterWildsMath::ThrustInputForAccel(ControlWorld.UnrotateVector(
			OuterWildsMath::BrakeAccelWorld(ControlWorld, Velocity / FlightMath::CmPerMeter, Shaped.bGravity, P)), P)
		: FVector(Shaped.Translate.Y, Shaped.Translate.X, Shaped.Vertical);
	Telemetry.Mode = ControlMode;
	Telemetry.Throttle = JetPilot.Throttle;
	Telemetry.bAfterburner = UsesJetEnergyModel(ControlMode) && JetPilot.bAfterburner;
	Telemetry.bFreeLook = ControlMode == EShipControlMode::Jet && JetPilot.bFreeLook;
	Telemetry.FreeLookOffset = JetPilot.FreeLookOffset;
	Telemetry.MaxPitchRateDeg = static_cast<float>(JetMath::MaxPilotRates(Telemetry.SpeedMs, GetJetParams()).Y);

	PrevVelocity = Velocity;
}

void AShipPawn::OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	LastHitTime = GetWorld()->GetTimeSeconds();
    const bool bAsteroid=OtherActor && (OtherActor->ActorHasTag(TEXT("Asteroid")) || OtherActor->GetClass()->GetName().Contains(TEXT("Asteroid")));
    if (bAsteroid)
    {
        ++AsteroidCollisionCount;
        const float PreviousSpeed=ShipContact::ImpactSpeedMs(PrevVelocity,Hit.ImpactNormal,GetActorLocation(),Hit.ImpactPoint);
        const float ImpulseSpeed=NormalImpulse.Size()/FMath::Max(Mesh->GetMass(),1.0f)/100.0f;
        const float ImpactSpeed=FMath::Max(PreviousSpeed,ImpulseSpeed);
        if (HullHealth>0.0f && ImpactSpeed>=3.0f && LastHitTime-LastHullDamageTime>=1.0f)
        {
            LastHullDamageTime=LastHitTime;
            const float Damage=FMath::Min(HullHealth,FMath::Clamp((ImpactSpeed-3.0f)*0.8f,5.0f,60.0f));
            HullHealth=FMath::Max(0.0f,HullHealth-Damage);
            OnHullDamaged.Broadcast(Damage);
            ImpactShakeIntensity=FMath::Clamp(ImpactSpeed/25.0f,0.6f,1.8f);
            ImpactShakeRemaining=0.75f;
            if (HullHealth<=0.0f)
            {
                FTimerHandle Handle;
                GetWorldTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(this,[this] { if (HullHealth<=0.0f) RespawnNow(); }),1.0f,false);
            }
        }
    }
	const float Speed = ShipContact::ImpactSpeedMs(PrevVelocity, Hit.ImpactNormal, GetActorLocation(), Hit.ImpactPoint);
	if (ShipContact::IsRecordableImpact(Speed, GetParams()))
	{
		Telemetry.LastImpactMs = Speed;
		Telemetry.bHasImpact = true;
	}
}



void AShipPawn::ToggleWarp()
{
    if (bDeliveryOrbit || bWarpArrivalBraking) return;
    if (bWarpRequested || WarpBlend>0.0f)
    {
        ReturnToNormalFlight();
        return;
    }
    bButtonCharge=false;StartCharging();
}

void AShipPawn::StartCharging()
{
    if (bWarpRequested || WarpBlend>0.0f || bWarpArrivalBraking || bDeliveryOrbit || bEmergencyStopHeld || bFlightControlsBlocked || bDeliveryAimInputCaptured) return;
    if (ShipFuel<8.0f) { WarpInfo=TEXT("LOW FUEL | Need 8 fuel to engage warp. Refill at station."); WarpInfoUntil=GetWorld()->GetTimeSeconds()+4.0f; return; }
    const FVector Toward=(bAutoNavigation ? NavigationCenter : WarpDestinationCenter)-GetActorLocation();
    const FVector Nose=FlightMath::ControlToWorld(GetActorQuat(),GetParams()).GetForwardVector();
    if ((bAutoNavigation || bWarpDestinationEnabled) && Toward.Size()<(bAutoNavigation ? NavigationRadius : WarpDestinationRadius)+2000.0f && FVector::DotProduct(Nose,Toward.GetSafeNormal())>0.1f)
    { WarpInfo=TEXT("DESTINATION TOO CLOSE | Use normal thrust or press E."); WarpInfoUntil=GetWorld()->GetTimeSeconds()+3.0f; return; }
    bWarpRequested = true;
    if (WarpAudio) WarpPlayback=UGameplayStatics::SpawnSound2D(this,WarpAudio,0.45f);
	WarpChargeElapsed = 0.0f;
	WarpCruiseSpeed = FMath::Min(static_cast<float>(Mesh->GetPhysicsLinearVelocity().Size()), GetJetParams().LevelTopSpeed * 100.0f);
	BoostComponent->StartCharging();
	bFullChargeFlashed = false;
	ChargeFlash->SetIntensity(0.0f);
	ChargeEffect->SetVariableFloat(TEXT("User.ChargePercent"), 0.0f);
	ChargeEffect->Activate(true);
}

void AShipPawn::ReleaseWarp()
{
	if (!bWarpRequested || !BoostComponent->bIsCharging) return;
	if (IsValid(WarpPlayback)) WarpPlayback->FadeOut(0.15f,0.0f);
    if (ThrusterBurstAudio) WarpPlayback=UGameplayStatics::SpawnSound2D(this,ThrusterBurstAudio,0.65f);
    BoostComponent->ReleaseWarp();
	ChargeEffect->Deactivate();
    if (!bUsePolygonWarpTunnel) BoostEffect->Activate(true);
    UpdateWarpTunnelVisual();
	ChargeFlash->SetIntensity(50000.0f);
}

















void AShipPawn::RefreshCosmeticHull()
{
    if (!Mesh || !CosmeticHull) return;
    const bool Enabled=CosmeticShipMesh && Mesh->GetStaticMesh();
    Mesh->SetVisibility(!Enabled,false);
    CosmeticHull->SetVisibility(Enabled,false);
    if (!Enabled) return;
    CosmeticHull->SetStaticMesh(CosmeticShipMesh);
    const FBox Old=Mesh->GetStaticMesh()->GetBoundingBox();
    const FBox New=CosmeticShipMesh->GetBoundingBox();
    const FVector OldSize=Old.GetSize(), NewSize=New.GetSize();
    const float Scale=CosmeticSizeMultiplier*FMath::Max(OldSize.X,OldSize.Y)/FMath::Max(1.0,FMath::Max(NewSize.X,NewSize.Y));
    const FQuat Rotation=FRotator(0,CosmeticYawOffset,0).Quaternion();
    CosmeticHull->SetRelativeTransform(FTransform(Rotation,Old.GetCenter()-Rotation.RotateVector(New.GetCenter()*Scale),FVector(Scale)));
}
