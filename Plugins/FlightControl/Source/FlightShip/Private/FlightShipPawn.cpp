#include "FlightShipPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/EngineTypes.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "FlightControlMath.h"
#include "FlightCoreMath.h"
#include "FlightLookMath.h"
#include "FlightPlayerSettings.h"
#include "FlightShipConfig.h"
#include "FlightShipEvents.h"
#include "FlightShipLog.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/ScopeLock.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"

AFlightShipPawn::AFlightShipPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	bAsyncPhysicsTickEnabled = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Body->BodyInstance.bSimulatePhysics = true;
	Body->BodyInstance.bEnableGravity = false; // the flight law never pulls the ship down; the engine must not either
	Body->BodyInstance.bUseCCD = true;
	Body->BodyInstance.LinearDamping = 0.f;
	Body->BodyInstance.AngularDamping = 0.f; // the rate controller owns rotation
	Body->SetNotifyRigidBodyCollision(true);
	// Only the body is hidden in game (not its children): the visual root shows the model in its place, so the
	// collision and the physics stay the body's.
	Body->SetHiddenInGame(true);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Body);

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(VisualRoot);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // visual only: no mass, no contacts
	VisualMesh->SetGenerateOverlapEvents(false);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Body);
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bInheritPitch = true;
	SpringArm->bInheritYaw = true;
	SpringArm->bInheritRoll = true;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->bDoCollisionTest = DefaultControlParams.bCameraCollisionTest;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	ApplyCameraParams(DefaultBodyParams, DefaultControlParams);
}

const FFlightBodyParams& AFlightShipPawn::GetBodyParams() const
{
	return Tuning ? Tuning->Body : DefaultBodyParams;
}

const FFlightControlParams& AFlightShipPawn::GetControlParams() const
{
	return Tuning ? Tuning->Control : DefaultControlParams;
}

void AFlightShipPawn::GetEffectiveControlParams(FFlightControlParams& OutControl) const
{
	OutControl = GetControlParams();
	if (const UFlightPlayerSettings* Settings = GetPlayerSettings())
	{
		Settings->ApplyTo(OutControl);
	}
}

FVector AFlightShipPawn::GetFlightForward() const
{
	return FlightCoreMath::ControlToWorld(GetActorQuat(), GetBodyParams()).GetForwardVector();
}

FVector AFlightShipPawn::GetFlightVelocity() const
{
	return Body->GetPhysicsLinearVelocity();
}

void AFlightShipPawn::SetFOVOverride(FName Reason, float FOVDeg)
{
	// One value per reason: setting the same reason again updates it and makes it the last one, so it wins.
	FOVOverrides.RemoveAll([Reason](const TPair<FName, float>& Override) { return Override.Key == Reason; });
	FOVOverrides.Emplace(Reason, FOVDeg);
}

void AFlightShipPawn::ClearFOVOverride(FName Reason)
{
	if (FOVOverrides.RemoveAll([Reason](const TPair<FName, float>& Override) { return Override.Key == Reason; }) == 0)
	{
		// Usually a typo in the reason: say which clear found nothing, once per reason per process, so a clear that runs
		// every frame does not flood the log (as for the project config problems in BeginPlay).
		static TSet<FName> LoggedClears;
		if (!LoggedClears.Contains(Reason))
		{
			LoggedClears.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("ClearFOVOverride: no FOV override for reason '%s'"), *Reason.ToString());
		}
	}
}

bool AFlightShipPawn::GetFOVOverride(float& OutFOVDeg) const
{
	if (FOVOverrides.IsEmpty())
	{
		return false;
	}
	OutFOVDeg = FOVOverrides.Last().Value;
	return true;
}

const UFlightPlayerSettings* AFlightShipPawn::GetPlayerSettings() const
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UFlightPlayerSettings>() : nullptr;
}

void AFlightShipPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMesh && Body->GetStaticMesh() != BodyMesh)
	{
		Body->SetStaticMesh(BodyMesh);
	}
	// The visible ship shows the body's mesh and materials; only the visual root's transform sets it apart (the model
	// tilt). A game that brings its own model leaves VisualMesh empty and hangs its meshes under VisualRoot.
	if (bVisualCopiesBody)
	{
		VisualMesh->EmptyOverrideMaterials();
		VisualMesh->SetStaticMesh(Body->GetStaticMesh());
		for (int32 Index = 0; Index < Body->GetNumMaterials(); ++Index)
		{
			VisualMesh->SetMaterial(Index, Body->GetMaterial(Index));
		}
	}
	else
	{
		VisualMesh->SetStaticMesh(nullptr);
	}
	ApplyCameraParams(GetBodyParams(), GetControlParams());
}

void AFlightShipPawn::BeginPlay()
{
	Super::BeginPlay();
	const FFlightBodyParams& P = GetBodyParams();

	// Created before first use, so the Chaos material picks these values up lazily.
	PhysMaterial = NewObject<UPhysicalMaterial>(this, TEXT("ShipPhysicalMaterial"), RF_Transient);
	PhysMaterial->Friction = P.Friction;
	PhysMaterial->Restitution = P.Restitution;
	Body->SetPhysMaterialOverride(PhysMaterial);

	Body->OnComponentHit.AddDynamic(this, &AFlightShipPawn::OnMeshHit);
	// A ship placed in the level keeps whatever its Blueprint was compiled with; apply the active tuning's camera here
	// too, so its arm, collision test and FOV are not stale.
	ApplyCameraParams(P, GetControlParams());

	// The project settings the ship cannot fly (or keep rebound keys) without. Said once per process per problem, so a
	// level full of ships reports each one once.
	static TSet<FString> LoggedProblems;
	for (const FString& Problem : FlightShipConfig::FindProjectConfigProblems())
	{
		if (!LoggedProblems.Contains(Problem))
		{
			LoggedProblems.Add(Problem);
			UE_LOG(LogFlightControl, Error, TEXT("%s"), *Problem);
		}
	}
}

void AFlightShipPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FFlightBodyParams& P = GetBodyParams();
	FFlightControlParams C;
	GetEffectiveControlParams(C);

	// The gameplay input blocks silence the player's input and the debug override alike, so they sit after the read.
	const FFlightRawInput Raw = ApplyInputBlocks(ReadRawInput());
	const FFlightCommand Cmd = Pilot.Update(Raw, DeltaSeconds, P, C);
	// Latch the change here, but say it at the end of the tick: a handler that resets or teleports the ship must not
	// have this tick's command and tilt written back over what it set.
	const bool bAfterburnerChanged = Pilot.bAfterburner != bAfterburnerLit;
	if (bAfterburnerChanged)
	{
		bAfterburnerLit = Pilot.bAfterburner;
	}
	float BodyPitchDeg = 0.f;
	float BodyRollDeg = 0.f;
	FlightCoreMath::PitchRollDeg(FlightCoreMath::ControlToWorld(GetActorQuat(), P), BodyPitchDeg, BodyRollDeg);
	Tilt.Update(Cmd, BodyPitchDeg, DeltaSeconds, C);
	{
		FScopeLock Lock(&CommandLock);
		PhysicsCommand.BodyParams = P;
		PhysicsCommand.ControlParams = C;
		PhysicsCommand.Command = Cmd;
		PhysicsCommand.bValid = true;
	}
	// The camera hangs on the body, so the model tilt never moves it.
	ApplyFlightCamera(DeltaSeconds, P, C, Pilot.FreeLookOffset, Pilot.bAfterburner);
	// Only the visual root tilts: the body keeps the physics attitude.
	const FQuat VisualRotation = Tilt.MeshRotation(P);
	if (!VisualRoot->GetRelativeRotation().Quaternion().Equals(VisualRotation, UE_KINDA_SMALL_NUMBER))
	{
		VisualRoot->SetRelativeRotation(VisualRotation);
	}
	UpdateTelemetry(DeltaSeconds, Cmd, P, C);
	if (bAfterburnerChanged)
	{
		OnAfterburnerChanged.Broadcast(bAfterburnerLit);
	}
}

void AFlightShipPawn::AsyncPhysicsTickActor(float DeltaTime, float SimTime)
{
	// Deliberately not calling Super: it only forwards to a Blueprint event, which should not run on the physics thread.
	FPhysicsCommand Cmd;
	{
		FScopeLock Lock(&CommandLock);
		Cmd = PhysicsCommand;
	}
	FBodyInstanceAsyncPhysicsTickHandle Handle = Body->GetBodyInstanceAsyncPhysicsTickHandle();
	if (!Cmd.bValid || !Handle)
	{
		return;
	}

	const FQuat MeshWorld = Handle->R();
	const FQuat ControlWorld = FlightCoreMath::ControlToWorld(MeshWorld, Cmd.BodyParams);
	const FVector LinearAccel = FlightControlMath::LinearAccelWorld(DriftState, ControlWorld, Handle->V(), Cmd.Command, false, Cmd.ControlParams, DeltaTime);
	const FVector AngularAccel = FlightControlMath::AngularAccelWorld(ControlWorld, Handle->W(), Cmd.Command, Cmd.ControlParams);

	// Each law works in accelerations; scale by mass and inertia once, here.
	Handle->AddForce(LinearAccel * Handle->M());
	const FQuat InertiaWorld = MeshWorld * Handle->RotationOfMass();
	Handle->AddTorque(FlightCoreMath::TorqueForAngularAccel(InertiaWorld, FVector(Handle->I()), AngularAccel));
}

void AFlightShipPawn::ResetTo(const FTransform& Where)
{
	SetActorLocationAndRotation(Where.GetLocation(), Where.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	PrevVelocity = FVector::ZeroVector; // no fake impact from the jump in velocity
	// Nothing the ship was touching survives the reset: no contact, impact or landing state from before it.
	LastHitTime = -1.0e9;
	Telemetry.bHasImpact = false;
	Telemetry.LastImpactMs = 0.f;
	// Handlers of the broadcasts below see a settled ship, not the state the last tick measured.
	Telemetry.Throttle = 0.f;
	Telemetry.bAfterburner = false;
	Telemetry.bLanded = false;
	Landing = FFlightLandingDetector();
	// The camera follows the jump without lag this frame: the spring arm ticks after this actor, so it snaps to the new
	// pose instead of sweeping to it. Tick turns the lag back on.
	bCameraSnapPending = true;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	// At rest: thrust and afterburner off, the free look centred and the model level.
	Pilot.Reset();
	// A physics step can still fly the command stored before the jump until the next Tick: clear the command (the
	// parameters stay) so no thrust or stick outlives the reset.
	{
		FScopeLock Lock(&CommandLock);
		PhysicsCommand.Command = FFlightCommand();
	}
	Tilt.Reset();
	// The visible model shows the body again at once; Tick keeps it level from here.
	VisualRoot->SetRelativeRotation(FQuat::Identity);
	// An afterburner that was lit goes out as part of the reset, before OnReset, so its handlers see a settled ship.
	if (bAfterburnerLit)
	{
		bAfterburnerLit = false;
		OnAfterburnerChanged.Broadcast(false);
	}
	OnReset.Broadcast();
}

void AFlightShipPawn::TeleportTo(const FTransform& Where)
{
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	SetActorLocationAndRotation(Where.GetLocation(), Where.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	// A teleport leaves whatever state the game chose to keep: only the move is this function's business.
	Body->SetPhysicsLinearVelocity(Velocity);
	// The hit law measures from the velocity the ship has after the warp; the trajectory into the warp would be fake.
	PrevVelocity = Velocity;
	// Same camera snap as ResetTo: a warp is not a flight the camera should lag behind.
	bCameraSnapPending = true;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
}

void AFlightShipPawn::AddVelocityImpulse(const FVector& DeltaVelocityMs)
{
	// bVelChange: DeltaVelocityMs is a speed change in m/s, so the body's mass does not scale it.
	Body->AddImpulse(DeltaVelocityMs * FlightCoreMath::CmPerMeter, NAME_None, /*bVelChange*/ true);
}

void AFlightShipPawn::ApplyCameraParams(const FFlightBodyParams& P, const FFlightControlParams& C)
{
	SpringArm->SetRelativeRotation(FRotator(0.0, P.MeshYawOffsetDeg, 0.0));
	SpringArm->TargetArmLength = C.ArmLength * FlightCoreMath::CmPerMeter;
	SpringArm->SocketOffset = FVector(0.0, 0.0, C.CameraHeight * FlightCoreMath::CmPerMeter);
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->bDoCollisionTest = C.bCameraCollisionTest;
	Camera->SetFieldOfView(C.BaseFOV);
}

void AFlightShipPawn::ApplyFlightCamera(float DeltaSeconds, const FFlightBodyParams& P, const FFlightControlParams& C, const FVector2D& FreeLookOffset, bool bAfterburner)
{
	SpringArm->SetRelativeRotation(FlightLookMath::ArmRotation(FreeLookOffset, P.MeshYawOffsetDeg));
	SpringArm->TargetArmLength = C.ArmLength * FlightCoreMath::CmPerMeter;
	SpringArm->SocketOffset = FVector(0.0, 0.0, C.CameraHeight * FlightCoreMath::CmPerMeter);
	// The probe follows the tuning every frame too, so CameraProbeRadius can be edited while flying.
	SpringArm->ProbeSize = P.CameraProbeRadius * FlightCoreMath::CmPerMeter;
	// Lag is the camera's normal behaviour in flight; the frame after a reset or teleport drops it so the arm snaps to
	// the new pose. The arm ticks after its owner, so these values reach that tick in the same frame.
	SpringArm->bEnableCameraLag = !bCameraSnapPending;
	SpringArm->CameraLagSpeed = C.CameraLagSpeed;
	SpringArm->bEnableCameraRotationLag = !bCameraSnapPending;
	SpringArm->CameraRotationLagSpeed = C.CameraRotationLagSpeed;
	SpringArm->bDoCollisionTest = C.bCameraCollisionTest;
	// The last override set is the active one; without any, the FOV follows the flight's own rule.
	TOptional<float> OverrideFOV;
	if (!FOVOverrides.IsEmpty())
	{
		OverrideFOV = FOVOverrides.Last().Value;
	}
	Camera->SetFieldOfView(FlightLookMath::UpdateFOV(Camera->FieldOfView, bAfterburner, DeltaSeconds, C, OverrideFOV));
	bCameraSnapPending = false;
}

void AFlightShipPawn::UpdateTelemetry(float DeltaSeconds, const FFlightCommand& Cmd, const FFlightBodyParams& P, const FFlightControlParams& C)
{
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	FlightTelemetry::SplitVelocity(Velocity, Telemetry.SpeedMs, Telemetry.HSpeedMs, Telemetry.VSpeedMs);

	FHitResult Ground;
	const FVector Start = GetActorLocation();
	const FVector End = Start - FVector(0.0, 0.0, P.AltitudeTraceRange * FlightCoreMath::CmPerMeter);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ShipAltitude), false, this);
	Telemetry.bHasGround = GetWorld()->LineTraceSingleByChannel(Ground, Start, End, ECC_Visibility, Query);
	Telemetry.AltitudeM = Telemetry.bHasGround ? FlightTelemetry::AltitudeFromTrace(Ground.Distance, P) : 0.f;

	const FQuat ControlWorld = FlightCoreMath::ControlToWorld(GetActorQuat(), P);
	FlightCoreMath::PitchRollDeg(ControlWorld, Telemetry.PitchDeg, Telemetry.RollDeg);
	Telemetry.HeadingDeg = FlightTelemetry::HeadingDeg(GetFlightForward(), Telemetry.HeadingDeg);
	Telemetry.RatesDeg = FlightCoreMath::AngVelToPilotRates(ControlWorld.UnrotateVector(Body->GetPhysicsAngularVelocityInRadians()));

	const bool bContact = FlightContact::IsInContact(GetWorld()->GetTimeSeconds() - LastHitTime, Telemetry.bHasGround, Telemetry.AltitudeM, P);
	const float AngularSpeedDeg = static_cast<float>(Body->GetPhysicsAngularVelocityInDegrees().Size());
	Telemetry.bLanded = Landing.Update(bContact, Telemetry.SpeedMs, AngularSpeedDeg, DeltaSeconds, P);
	Telemetry.bAutoLevel = Cmd.bAutoLevel;
	Telemetry.Throttle = Pilot.Thrust;
	Telemetry.bAfterburner = Pilot.bAfterburner;
	Telemetry.bFreeLook = Pilot.bFreeLook;
	Telemetry.FreeLookOffset = Pilot.FreeLookOffset;
	Telemetry.MaxPitchRateDeg = C.PitchRate;
	Telemetry.VisualRollDeg = Tilt.RollDeg;
	Telemetry.VisualPitchDeg = Tilt.PitchDeg;
	if (const UFlightPlayerSettings* Settings = GetPlayerSettings())
	{
		Telemetry.ActiveDevice = Settings->GetActiveDevice();
	}
	PrevVelocity = Velocity;
}

void AFlightShipPawn::OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	LastHitTime = GetWorld()->GetTimeSeconds();
	const float Speed = FlightContact::ImpactSpeedMs(PrevVelocity, Hit.ImpactNormal, GetActorLocation(), Hit.ImpactPoint);
	if (FlightContact::IsRecordableImpact(Speed, GetBodyParams()))
	{
		Telemetry.LastImpactMs = Speed;
		Telemetry.bHasImpact = true;
	}
	// Every hit is reported to the game; what counts as damage is the game's rule, not the flight's.
	FFlightContactEvent Contact;
	Contact.ImpactSpeedMs = Speed;
	Contact.ImpactPoint = Hit.ImpactPoint;
	Contact.ImpactNormal = Hit.ImpactNormal;
	Contact.NormalImpulse = NormalImpulse;
	Contact.OtherActor = OtherActor;
	Contact.OtherComponent = OtherComponent;
	OnContact.Broadcast(Contact);
}
