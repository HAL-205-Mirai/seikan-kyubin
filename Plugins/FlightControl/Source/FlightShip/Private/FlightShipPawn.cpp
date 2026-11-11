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
#include "FlightChaseArmComponent.h"
#include "FlightChaseCamera.h"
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

	SpringArm = CreateDefaultSubobject<UFlightChaseArmComponent>(TEXT("SpringArm"));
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

void AFlightShipPawn::BlockCameraInertia(FName Reason)
{
	CameraInertiaBlocks.Add(Reason);
}

void AFlightShipPawn::UnblockCameraInertia(FName Reason)
{
	if (CameraInertiaBlocks.Remove(Reason) == 0)
	{
		// As for ClearFOVOverride: an unknown reason is usually a typo, said once per reason per process.
		static TSet<FName> LoggedUnblocks;
		if (!LoggedUnblocks.Contains(Reason))
		{
			LoggedUnblocks.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("UnblockCameraInertia: no camera inertia block for reason '%s'"), *Reason.ToString());
		}
	}
}

bool AFlightShipPawn::IsCameraInertiaBlocked() const
{
	return !CameraInertiaBlocks.IsEmpty();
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
	const FFlightRawInput RawUnblocked = ReadRawInput();
	const FFlightRawInput Raw = ApplyInputBlocks(RawUnblocked);
	// A release while the handbrake is blocked is the block's work, not the player's: the drift law treats it as
	// cancelled and discards the charge without a boost. Cancelled is read off the block mask, not the raw input's
	// held-then-dropped edge, because the flag must survive every game tick until physics reads it: a later tick
	// that sees only the released button would overwrite a raw-edge flag with false before physics consumed it, and
	// physics would pay the blocked handbrake's charge out as a player release.
	const bool bHandbrakeCancelled = (GetBlockedInput() & static_cast<int32>(EFlightInputMask::Handbrake)) != 0;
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
		PhysicsCommand.bHandbrakeCancelled = bHandbrakeCancelled;
		PhysicsCommand.bValid = true;
	}
	// The camera hangs on the body, so the model tilt never moves it. Its roll follows the body's actual world yaw
	// rate (the stick's amount understates it in a drift); the spring arm keeps the free look's own rotation, so the
	// roll is always about the axis the view looks along, and the model's tilt never reaches it.
	CameraRoll.Update(Body->GetPhysicsAngularVelocityInDegrees().Z, DeltaSeconds, C);
	ApplyFlightCamera(DeltaSeconds, P, C, Pilot.FreeLook.Rotation, Pilot.bAfterburner);
	// Only the visual root tilts: the body keeps the physics attitude.
	const FQuat VisualRotation = Tilt.MeshRotation(P);
	if (!VisualRoot->GetRelativeRotation().Quaternion().Equals(VisualRotation, UE_KINDA_SMALL_NUMBER))
	{
		VisualRoot->SetRelativeRotation(VisualRotation);
	}
	// The drift's snapshot arrives under the lock; the reporter (game thread alone) plays it into the frame's
	// telemetry and queued events. Events and telemetry run at most one frame behind the physics, by the link's
	// design.
	FFlightDriftSnapshot SnapCopy;
	{
		FScopeLock Lock(&CommandLock);
		SnapCopy = DriftSnapshot;
	}
	TArray<FFlightDriftEvent> DriftEvents;
	DriftReporter.Collect(SnapCopy, DriftEvents);
	UpdateTelemetry(DeltaSeconds, Cmd, P, C);
	// The tick's writes are all done; the broadcasts go last and in order, so a handler resetting or teleporting the
	// ship leaves a settled ship. The afterburner's change first, then the drift edges and the one boost the batch
	// carried. The generation is read before the first broadcast: ResetTo from inside any of these handlers bumps
	// the reporter's generation, and the rest of the frame's queued events are stale then (the reset closed what
	// gameplay saw) and are not sent. The whole block is one broadcast scope: a reset from a handler queues its
	// notifications until the block is over, so every listener of the event being sent still gets it first.
	EnterBroadcast();
	const uint32 DispatchedGeneration = DriftReporter.Generation;
	if (bAfterburnerChanged)
	{
		OnAfterburnerChanged.Broadcast(bAfterburnerLit);
	}
	for (const FFlightDriftEvent& Event : DriftEvents)
	{
		if (DriftReporter.Generation != DispatchedGeneration)
		{
			break;
		}
		if (Event.bIsBoost)
		{
			OnDriftBoost.Broadcast(Event.Charge);
		}
		else
		{
			bDriftBroadcast = Event.bDrifting;
			OnDriftChanged.Broadcast(Event.bDrifting);
		}
	}
	LeaveBroadcast();
}

void AFlightShipPawn::AsyncPhysicsTickActor(float DeltaTime, float SimTime)
{
	// Deliberately not calling Super: it only forwards to a Blueprint event, which should not run on the physics thread.
	FBodyInstanceAsyncPhysicsTickHandle Handle = Body->GetBodyInstanceAsyncPhysicsTickHandle();
	FPhysicsCommand Cmd;
	{
		// Atomic on purpose: a ResetTo between the command copy and the generation adoption would fly the stale
		// pre-reset command into a freshly reset state, and the no-physics spec cannot exercise that race.
		FScopeLock Lock(&CommandLock);
		Cmd = PhysicsCommand;
		if (Cmd.bValid && Handle)
		{
			FlightDriftLink::BeginStep(DriftState, DriftStateGeneration, DriftRequests);
		}
	}
	if (!Cmd.bValid || !Handle)
	{
		return;
	}
	const FQuat MeshWorld = Handle->R();
	const FQuat ControlWorld = FlightCoreMath::ControlToWorld(MeshWorld, Cmd.BodyParams);
	const FVector LinearAccel = FlightControlMath::LinearAccelWorld(DriftState, ControlWorld, Handle->V(), Cmd.Command, Cmd.bHandbrakeCancelled, Cmd.ControlParams, DeltaTime);
	const FVector AngularAccel = FlightControlMath::AngularAccelWorld(ControlWorld, Handle->W(), Cmd.Command, Cmd.ControlParams);

	// Each law works in accelerations; scale by mass and inertia once, here.
	Handle->AddForce(LinearAccel * Handle->M());
	const FQuat InertiaWorld = MeshWorld * Handle->RotationOfMass();
	Handle->AddTorque(FlightCoreMath::TorqueForAngularAccel(InertiaWorld, FVector(Handle->I()), AngularAccel));
	// After the law, under the lock: publish the post-step drift state with its generation for the game thread.
	{
		FScopeLock Lock(&CommandLock);
		FlightDriftLink::EndStep(DriftState, DriftStateGeneration, DriftSnapshot);
	}
}

void AFlightShipPawn::ResetTo(const FTransform& Where)
{
	SetActorLocationAndRotation(Where.GetLocation(), Where.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	OnFlightRelocated();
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
	// parameters stay) so no thrust or stick outlives the reset. The flight generation changes with it: the physics
	// thread zeroes the drift state on its next step, and the reporter drops the old generation's unseen events.
	uint32 NewGeneration = 0;
	{
		FScopeLock Lock(&CommandLock);
		PhysicsCommand.Command = FFlightCommand();
		PhysicsCommand.bHandbrakeCancelled = false;
		NewGeneration = FlightDriftLink::RequestReset(DriftRequests);
	}
	Tilt.Reset();
	// The visible model shows the body again at once; Tick keeps it level from here.
	VisualRoot->SetRelativeRotation(FQuat::Identity);
	// The flight's camera roll ends with the flight: the camera is level at once, and the readout says so from here.
	CameraRoll.Reset();
	Telemetry.bHandbrake = false;
	Telemetry.bDrifting = false;
	Telemetry.DriftCharge = 0.f;
	Telemetry.SlipDeg = 0.f;
	Telemetry.BoostRemaining = 0.f;
	Telemetry.BoostPower = 0.f;
	Telemetry.CameraRollDeg = 0.f;
	Camera->SetRelativeRotation(FRotator::ZeroRotator);
	// The reporter starts the new generation's bookkeeping clean; what gameplay was told is bDriftBroadcast's, not
	// the reporter's cursor, so a reset from inside a Tick's dispatch closes a drift whose closing event was still
	// queued.
	DriftReporter.Reset(NewGeneration);
	const bool bReportedDrifting = bDriftBroadcast;
	bDriftBroadcast = false;
	// Everything above is done at once; the notifications go out at once only from outside a broadcast (see
	// EnterBroadcast), otherwise the outermost broadcast sends them in this order when it closes. An afterburner that
	// was lit goes out as part of the reset, before OnReset, so its handlers see a settled ship; a drifting gameplay
	// timer closes the same way, with the drift gone from the readout too.
	EnterBroadcast();
	if (bAfterburnerLit)
	{
		bAfterburnerLit = false;
		PendingResetNotifications.Add(EResetNotification::AfterburnerOut);
	}
	if (bReportedDrifting)
	{
		PendingResetNotifications.Add(EResetNotification::DriftOff);
	}
	PendingResetNotifications.Add(EResetNotification::Reset);
	LeaveBroadcast();
}

void AFlightShipPawn::EnterBroadcast()
{
	++BroadcastDepth;
}

void AFlightShipPawn::LeaveBroadcast()
{
	if (--BroadcastDepth > 0)
	{
		return;
	}
	// The outermost broadcast is over: send what the resets inside it queued, in order. The flush is itself inside a
	// scope, so a reset a flushed handler asks for queues behind the rest, and the loop runs until nothing is left.
	++BroadcastDepth;
	for (int32 Index = 0; Index < PendingResetNotifications.Num(); ++Index)
	{
		switch (PendingResetNotifications[Index])
		{
		case EResetNotification::AfterburnerOut:
			OnAfterburnerChanged.Broadcast(false);
			break;
		case EResetNotification::DriftOff:
			OnDriftChanged.Broadcast(false);
			break;
		case EResetNotification::Reset:
			OnReset.Broadcast();
			break;
		}
	}
	PendingResetNotifications.Reset();
	--BroadcastDepth;
}

void AFlightShipPawn::TeleportTo(const FTransform& Where)
{
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	SetActorLocationAndRotation(Where.GetLocation(), Where.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	// A teleport leaves whatever state the game chose to keep: only the move is this function's business.
	Body->SetPhysicsLinearVelocity(Velocity);
	OnFlightRelocated();
	// The hit law measures from the velocity the ship has after the warp; the trajectory into the warp would be fake.
	PrevVelocity = Velocity;
	// Same camera snap as ResetTo: a warp is not a flight the camera should lag behind.
	bCameraSnapPending = true;
	SpringArm->bEnableCameraLag = false;
	SpringArm->bEnableCameraRotationLag = false;
	// The warp ends a flight's roll: the camera is level at once, in the readout from here. The drift state, and
	// every event flight would have made, stay untouched.
	CameraRoll.Reset();
	Telemetry.CameraRollDeg = 0.f;
	Camera->SetRelativeRotation(FRotator::ZeroRotator);
}

void AFlightShipPawn::AddVelocityImpulse(const FVector& DeltaVelocityMs)
{
	// bVelChange: DeltaVelocityMs is a speed change in m/s, so the body's mass does not scale it.
	Body->AddImpulse(DeltaVelocityMs * FlightCoreMath::CmPerMeter, NAME_None, /*bVelChange*/ true);
}

void AFlightShipPawn::SuspendGrip(float Seconds)
{
	// Shared with the impact's timer: the physics thread keeps the larger of the two waitings (the link merges by
	// max, and ignores what is not a finite positive number of seconds).
	FScopeLock Lock(&CommandLock);
	FlightDriftLink::RequestGripLoss(DriftRequests, Seconds);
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

void AFlightShipPawn::ApplyFlightCamera(float DeltaSeconds, const FFlightBodyParams& P, const FFlightControlParams& C, const FQuat& FreeLook, bool bAfterburner)
{
	SpringArm->SetRelativeRotation(FlightLookMath::ArmRotation(FreeLook, P.MeshYawOffsetDeg));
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
	// The chase camera (bChaseCamera) flies in the arm's own post-physics tick; the arm takes this tick's tuning and
	// free look here. Its FOV widens with the speed rather than with the lit afterburner.
	UFlightChaseArmComponent* ChaseArm = Cast<UFlightChaseArmComponent>(SpringArm);
	const bool bChase = C.bChaseCamera && ChaseArm;
	if (ChaseArm)
	{
		ChaseArm->SetChase(bChase, P, C, FreeLook);
		ChaseArm->SetInertiaBlocked(IsCameraInertiaBlocked());
	}
	else if (C.bChaseCamera && !bWarnedNoChaseArm)
	{
		// A subclass that swapped the arm's class cannot chase: say so once per pawn rather than fly the spring arm silently.
		bWarnedNoChaseArm = true;
		UE_LOG(LogFlightControl, Warning, TEXT("%s: bChaseCamera is set, but the SpringArm is a %s, not a UFlightChaseArmComponent; the ship keeps the spring arm."),
			*GetName(), *GetNameSafe(SpringArm ? SpringArm->GetClass() : nullptr));
	}
	if (bChase)
	{
		const double SpeedMs = Body->GetPhysicsLinearVelocity().Size() / FlightCoreMath::CmPerMeter;
		Camera->SetFieldOfView(FFlightChaseCamera::UpdateFOV(Camera->FieldOfView, SpeedMs, DeltaSeconds, C, OverrideFOV));
	}
	else
	{
		Camera->SetFieldOfView(FlightLookMath::UpdateFOV(Camera->FieldOfView, bAfterburner, DeltaSeconds, C, OverrideFOV));
	}
	// The camera's roll is its own relative roll. FRotator roll + is clockwise looking forward, i.e. the camera's
	// right side down for a right turn — the same sense as CameraRollDeg; it is FlightVisualTilt's quaternion form
	// that negates there. The spec's world-space check pins the sign, and ResetTo and TeleportTo set the roll level.
	// With the free look turned, the roll banks the picture the way the ship banks (#52): in full looking forward,
	// not at all looking straight across, up or down, and the other way looking back. Centred it is the whole roll.
	Camera->SetRelativeRotation(FRotator(0.0, 0.0, CameraRoll.RollDeg * FlightLookMath::CameraRollShare(FreeLook)));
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
	Telemetry.FreeLookOffset = Pilot.FreeLook.Offset;
	Telemetry.MaxPitchRateDeg = C.PitchRate;
	Telemetry.VisualRollDeg = Tilt.RollDeg;
	Telemetry.VisualPitchDeg = Tilt.PitchDeg;
	// The drift's side is the reporter's: the replayed snapshot's state, at most one frame behind the physics. The
	// handbrake is the shaped command's (the input blocks already took their share).
	Telemetry.bHandbrake = Cmd.bHandbrake;
	Telemetry.bDrifting = DriftReporter.bDrifting;
	Telemetry.DriftCharge = DriftReporter.Charge;
	Telemetry.BoostRemaining = DriftReporter.BoostRemaining;
	Telemetry.BoostPower = DriftReporter.BoostPower;
	Telemetry.CameraRollDeg = CameraRoll.RollDeg;
	// The slip is the velocity's angle against the flight's nose, in degrees; under 0.1 m/s the readout is 0.
	Telemetry.SlipDeg = 0.f;
	if (Telemetry.SpeedMs >= 0.1f)
	{
		const float CosSlip = static_cast<float>(FVector::DotProduct(Velocity, GetFlightForward())) / (Telemetry.SpeedMs * FlightCoreMath::CmPerMeter);
		Telemetry.SlipDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(CosSlip, -1.f, 1.f)));
	}
	if (const UFlightPlayerSettings* Settings = GetPlayerSettings())
	{
		Telemetry.ActiveDevice = Settings->GetActiveDevice();
	}
	PrevVelocity = Velocity;
}

void AFlightShipPawn::OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	// This impact costs grip: the drift law runs without it for ContactGripLossSeconds, sharing one timer over the
	// thread hand-off with SuspendGrip's calls. Said before the broadcast, before a handler teleports the ship away.
	{
		FScopeLock Lock(&CommandLock);
		FlightDriftLink::RequestGripLoss(DriftRequests, GetControlParams().ContactGripLossSeconds);
	}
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
	// The contact is a broadcast scope like the tick's: a handler's ResetTo queues its notifications until the
	// contact has reached every listener, so a listener bound later hears the hit before the reset caused by it.
	EnterBroadcast();
	OnContact.Broadcast(Contact);
	LeaveBroadcast();
}
