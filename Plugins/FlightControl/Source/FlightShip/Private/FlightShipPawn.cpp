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
#include "FlightDriftMode.h"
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

const FFlightControlParams& AFlightShipPawn::GetUnscaledControlParams() const
{
	return Tuning ? Tuning->Control : DefaultControlParams;
}

namespace
{
	/** A cap at x.5 m/s makes the shown whole speed flip at the cap; the tolerance keeps 69.000001 at 69. */
	float RoundUpToWholeMs(const float SpeedMs)
	{
		return FMath::CeilToFloat(SpeedMs - 0.01f);
	}

	void RoundSpeedCapsUpToWholeMs(FFlightControlParams& C)
	{
		const float BoostCap = RoundUpToWholeMs(C.TopSpeed * C.AfterburnerMultiplier);
		C.TopSpeed = RoundUpToWholeMs(C.TopSpeed);
		if (C.TopSpeed > 0.f)
		{
			C.AfterburnerMultiplier = BoostCap / C.TopSpeed;
		}
		C.DriftMaxSpeed = RoundUpToWholeMs(C.DriftMaxSpeed);
		C.DriftBoostSpeed = RoundUpToWholeMs(C.DriftBoostSpeed);
	}
}

const FFlightControlParams& AFlightShipPawn::GetControlParams() const
{
	const FFlightControlParams& Base = GetUnscaledControlParams();
	if (TopSpeedScale == 1.f && AfterburnerScale == 1.f && TurnScale == 1.f)
	{
		return Base;
	}
	// ponytail: copied on every call while a scale is on, so a live tuning edit still shows; cache it if a profile shows the copy.
	ScaledControlParams = Base;
	ScaledControlParams.TopSpeed *= TopSpeedScale;
	ScaledControlParams.AfterburnerMultiplier *= AfterburnerScale;
	ScaledControlParams.TurnRate *= TurnScale;
	ScaledControlParams.PitchRate *= TurnScale;
	// The throttle reaches the higher cap in the level-0 time, and a drift keeps its share of the cap.
	const float SpeedCapScale = TopSpeedScale * AfterburnerScale;
	ScaledControlParams.Acceleration *= SpeedCapScale;
	ScaledControlParams.Deceleration *= SpeedCapScale;
	ScaledControlParams.DriftMaxSpeed *= TopSpeedScale;
	ScaledControlParams.DriftBoostSpeed *= TopSpeedScale;
	RoundSpeedCapsUpToWholeMs(ScaledControlParams);
	return ScaledControlParams;
}

void AFlightShipPawn::SetControlScale(const float InTopSpeedScale, const float InAfterburnerScale, const float InTurnScale)
{
	TopSpeedScale = InTopSpeedScale;
	AfterburnerScale = InAfterburnerScale;
	TurnScale = InTurnScale;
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

double AFlightShipPawn::GetDriftArcRateDegS() const
{
	FScopeLock Lock(&CommandLock);
	return DriftSnapshot.Generation == DriftRequests.Generation ? DriftSnapshot.TargetArcRateDegS : 0.0;
}

int32 AFlightShipPawn::GetDriftSide() const
{
	FScopeLock Lock(&CommandLock);
	return DriftSnapshot.Generation == DriftRequests.Generation ? FlightDriftMode::HealthyDriftSide(DriftSnapshot.State) : 0;
}

bool AFlightShipPawn::GetUnblockedStick(float& OutTurn, float& OutPitch) const
{
	if (!bHasUnblockedStick)
	{
		return false;
	}
	OutTurn = UnblockedStickTurn;
	OutPitch = UnblockedStickPitch;
	return true;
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

void AFlightShipPawn::SetCarryVelocity(FName Reason, FVector TargetMs, float RateMs2)
{
	if (TargetMs.ContainsNaN() || !FMath::IsFinite(RateMs2))
	{
		UE_LOG(LogFlightControl, Warning, TEXT("SetCarryVelocity: ignored a non-finite target or rate for reason '%s'"), *Reason.ToString());
		return;
	}
	// One entry per reason: setting a set reason keeps its serial and changes only what it is asked to carry.
	if (FFlightCarryCommand* Order = Carries.FindByPredicate([Reason](const FFlightCarryCommand& Candidate) { return Candidate.Reason == Reason; }))
	{
		Order->TargetMs = TargetMs;
		Order->RateMs2 = RateMs2;
		return;
	}
	FFlightCarryCommand& Order = Carries.AddDefaulted_GetRef();
	Order.Reason = Reason;
	Order.Serial = NextCarrySerial++;
	Order.TargetMs = TargetMs;
	Order.RateMs2 = RateMs2;
}

void AFlightShipPawn::ClearCarryVelocity(FName Reason)
{
	if (Carries.RemoveAll([Reason](const FFlightCarryCommand& Candidate) { return Candidate.Reason == Reason; }) == 0)
	{
		// As ClearFOVOverride: usually a typo in the reason, said once per reason per process, so a clear that runs every
		// frame does not flood the log.
		static TSet<FName> LoggedCarryClears;
		if (!LoggedCarryClears.Contains(Reason))
		{
			LoggedCarryClears.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("ClearCarryVelocity: no carry velocity for reason '%s'"), *Reason.ToString());
		}
	}
}

void AFlightShipPawn::ReleaseCarryVelocity(FName Reason, float GlideRateMs2In)
{
	ClearCarryVelocity(Reason);
	if (FMath::IsFinite(GlideRateMs2In) && GlideRateMs2In > 0.f)
	{
		++GlideSerial;
		GlideRateMs2 = GlideRateMs2In;
	}
}

FVector AFlightShipPawn::PublishedCarryVelocity(const FCarrySnapshot& Snapshot, uint32 Generation, const FFlightCarryCommand& Order)
{
	// The one filter every getter applies: the reason as it is set now, published in the current carry generation.
	if (Snapshot.Generation != Generation)
	{
		return FVector::ZeroVector;
	}
	for (const FFlightCarryState& State : Snapshot.States)
	{
		if (State.Reason == Order.Reason && State.Serial == Order.Serial)
		{
			return State.VelocityMs;
		}
	}
	return FVector::ZeroVector;
}

FVector AFlightShipPawn::GetCarryVelocity(FName Reason) const
{
	const FFlightCarryCommand* Order = Carries.FindByPredicate([Reason](const FFlightCarryCommand& Candidate) { return Candidate.Reason == Reason; });
	if (!Order)
	{
		return FVector::ZeroVector;
	}
	FCarrySnapshot Snapshot;
	{
		FScopeLock Lock(&CommandLock);
		Snapshot = CarrySnapshot;
	}
	return PublishedCarryVelocity(Snapshot, CarryGeneration, *Order);
}

FVector AFlightShipPawn::GetTotalCarryVelocity() const
{
	FCarrySnapshot Snapshot;
	{
		FScopeLock Lock(&CommandLock);
		Snapshot = CarrySnapshot;
	}
	FVector Total = FVector::ZeroVector;
	for (const FFlightCarryCommand& Order : Carries)
	{
		Total += PublishedCarryVelocity(Snapshot, CarryGeneration, Order);
	}
	return Total;
}

bool AFlightShipPawn::GetCarryTarget(FName Reason, FVector& OutTargetMs, float& OutRateMs2) const
{
	const FFlightCarryCommand* Order = Carries.FindByPredicate([Reason](const FFlightCarryCommand& Candidate) { return Candidate.Reason == Reason; });
	if (!Order)
	{
		return false;
	}
	OutTargetMs = Order->TargetMs;
	OutRateMs2 = Order->RateMs2;
	return true;
}

void AFlightShipPawn::GetCarrySnapshot(TMap<FName, FVector>& OutByReasonMs, FVector& OutTotalMs) const
{
	OutByReasonMs.Reset();
	OutTotalMs = FVector::ZeroVector;
	// One copy of the published snapshot: every reason's value in the answer comes from the same physics step.
	FCarrySnapshot Snapshot;
	{
		FScopeLock Lock(&CommandLock);
		Snapshot = CarrySnapshot;
	}
	for (const FFlightCarryCommand& Order : Carries)
	{
		const FVector Velocity = PublishedCarryVelocity(Snapshot, CarryGeneration, Order);
		OutByReasonMs.Add(Order.Reason, Velocity);
		OutTotalMs += Velocity;
	}
}

void AFlightShipPawn::SetSpeedOverride(FName Reason, float SpeedMs, float RateMs2)
{
	if (!FMath::IsFinite(SpeedMs) || !FMath::IsFinite(RateMs2))
	{
		UE_LOG(LogFlightControl, Warning, TEXT("SetSpeedOverride: ignored a non-finite speed or rate for reason '%s'"), *Reason.ToString());
		return;
	}
	// One value per reason: setting the same reason again updates it and makes it the last one, so it wins.
	SpeedOverrides.RemoveAll([Reason](const TPair<FName, FSpeedOverrideValue>& Override) { return Override.Key == Reason; });
	SpeedOverrides.Emplace(Reason, FSpeedOverrideValue{SpeedMs, RateMs2});
}

void AFlightShipPawn::ClearSpeedOverride(FName Reason)
{
	if (SpeedOverrides.RemoveAll([Reason](const TPair<FName, FSpeedOverrideValue>& Override) { return Override.Key == Reason; }) == 0)
	{
		// As ClearFOVOverride: once per reason per process.
		static TSet<FName> LoggedSpeedClears;
		if (!LoggedSpeedClears.Contains(Reason))
		{
			LoggedSpeedClears.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("ClearSpeedOverride: no speed override for reason '%s'"), *Reason.ToString());
		}
	}
}

bool AFlightShipPawn::GetSpeedOverride(float& OutSpeedMs, float& OutRateMs2) const
{
	if (SpeedOverrides.IsEmpty())
	{
		return false;
	}
	OutSpeedMs = SpeedOverrides.Last().Value.SpeedMs;
	OutRateMs2 = SpeedOverrides.Last().Value.RateMs2;
	return true;
}

void AFlightShipPawn::SetSteerBias(FName Reason, float Turn, float Pitch)
{
	if (!FMath::IsFinite(Turn) || !FMath::IsFinite(Pitch))
	{
		UE_LOG(LogFlightControl, Warning, TEXT("SetSteerBias: ignored a non-finite turn or pitch for reason '%s'"), *Reason.ToString());
		return;
	}
	// One value per reason: setting the same reason again updates it and makes it the last one, so it wins.
	SteerBiases.RemoveAll([Reason](const TPair<FName, FVector2D>& Bias) { return Bias.Key == Reason; });
	SteerBiases.Emplace(Reason, FVector2D(FMath::Clamp(Turn, -1.f, 1.f), FMath::Clamp(Pitch, -1.f, 1.f)));
}

void AFlightShipPawn::ClearSteerBias(FName Reason)
{
	if (SteerBiases.RemoveAll([Reason](const TPair<FName, FVector2D>& Bias) { return Bias.Key == Reason; }) == 0)
	{
		// As ClearFOVOverride: once per reason per process, so a clear that runs every frame does not flood the log.
		static TSet<FName> LoggedSteerBiasClears;
		if (!LoggedSteerBiasClears.Contains(Reason))
		{
			LoggedSteerBiasClears.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("ClearSteerBias: no steer bias for reason '%s'"), *Reason.ToString());
		}
	}
}

bool AFlightShipPawn::GetSteerBias(float& OutTurn, float& OutPitch) const
{
	if (SteerBiases.IsEmpty())
	{
		return false;
	}
	OutTurn = static_cast<float>(SteerBiases.Last().Value.X);
	OutPitch = static_cast<float>(SteerBiases.Last().Value.Y);
	return true;
}

void AFlightShipPawn::SetVisualRotationOffset(const FQuat& ControlFrameOffset)
{
	VisualRotationOffset = ControlFrameOffset;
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

void AFlightShipPawn::HoldCameraFraming(FName Reason)
{
	CameraFramingHolds.Add(Reason);
}

void AFlightShipPawn::ReleaseCameraFraming(FName Reason)
{
	if (CameraFramingHolds.Remove(Reason) == 0)
	{
		static TSet<FName> LoggedReleases;
		if (!LoggedReleases.Contains(Reason))
		{
			LoggedReleases.Add(Reason);
			UE_LOG(LogFlightControl, Log, TEXT("ReleaseCameraFraming: no camera framing hold for reason '%s'"), *Reason.ToString());
		}
	}
}

bool AFlightShipPawn::IsCameraFramingHeld() const
{
	return !CameraFramingHolds.IsEmpty();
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
	// The stick the flight shapes before any block, kept for gameplay (GetUnblockedStick): a feature that silences the
	// stick can still follow where the player pushes it. It is this frame's, set before OnBeforeCommand fires.
	const FFlightCommand UnblockedCommand = FlightControlMath::ShapeInput(RawUnblocked, P, C);
	UnblockedStickTurn = UnblockedCommand.Turn;
	UnblockedStickPitch = UnblockedCommand.Pitch;
	bHasUnblockedStick = true;
	// Gameplay that acts on this frame's stick and flight state sets its blocks, biases, carries and speed override
	// here: everything below reads them, so they fly in this frame's command (OnBeforeCommand). The broadcast is a
	// scope like the end-of-Tick one, so a handler's ResetTo or TeleportTo queues its notifications until the hook
	// returns. The command below is built from the pre-relocation frame, so a relocation ends the Tick here: nothing
	// of this frame is written over what the reset cleared or the warp moved, and the next Tick flies on.
	const uint32 RelocationsBefore = RelocationCount;
	EnterBroadcast();
	OnBeforeCommand.Broadcast(DeltaSeconds);
	LeaveBroadcast();
	if (RelocationCount != RelocationsBefore)
	{
		return;
	}
	const FFlightRawInput Raw = ApplyInputBlocks(RawUnblocked);
	// A release while the handbrake is blocked is the block's work, not the player's: the drift law treats it as
	// cancelled and discards the charge without a boost. Cancelled is read off the block mask, not the raw input's
	// held-then-dropped edge, because the flag must survive every game tick until physics reads it: a later tick
	// that sees only the released button would overwrite a raw-edge flag with false before physics consumed it, and
	// physics would pay the blocked handbrake's charge out as a player release.
	const bool bHandbrakeCancelled = (GetBlockedInput() & static_cast<int32>(EFlightInputMask::Handbrake)) != 0;
	FFlightCommand Cmd = Pilot.Update(Raw, DeltaSeconds, P, C);
	// Gameplay steer biases add to the shaped stick, after the input blocks and the shaping: the sum is clamped like the
	// stick, and a non-zero pitch bias turns the level-off off (it would replace the pitch). The model tilt below reads
	// the command, so it shows the bias too.
	if (!SteerBiases.IsEmpty())
	{
		const FVector2D ActiveSteerBias = SteerBiases.Last().Value;
		Cmd.Turn = FMath::Clamp<float>(Cmd.Turn + static_cast<float>(ActiveSteerBias.X), -1.f, 1.f);
		Cmd.Pitch = FMath::Clamp<float>(Cmd.Pitch + static_cast<float>(ActiveSteerBias.Y), -1.f, 1.f);
		if (ActiveSteerBias.Y != 0.0)
		{
			Cmd.bAutoLevel = false;
		}
	}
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
	// The active speed override, if any, flies the translation law's speed hold instead of the thrust: the player's own
	// command, the model tilt and the telemetry keep what the player asked for.
	FFlightCommand FlightCmd = Cmd;
	if (!SpeedOverrides.IsEmpty())
	{
		const FSpeedOverrideValue& ActiveSpeedOverride = SpeedOverrides.Last().Value;
		FlightCmd.bSpeedHold = true;
		FlightCmd.SpeedHoldMs = ActiveSpeedOverride.SpeedMs;
		FlightCmd.SpeedHoldRateMs2 = ActiveSpeedOverride.RateMs2;
	}
	{
		FScopeLock Lock(&CommandLock);
		PhysicsCommand.BodyParams = P;
		PhysicsCommand.ControlParams = C;
		PhysicsCommand.Command = FlightCmd;
		PhysicsCommand.Carries = Carries;
		PhysicsCommand.CarryGeneration = CarryGeneration;
		PhysicsCommand.GlideSerial = GlideSerial;
		PhysicsCommand.GlideRateMs2 = GlideRateMs2;
		PhysicsCommand.bHandbrakeCancelled = bHandbrakeCancelled;
		PhysicsCommand.bValid = true;
	}
	// The camera hangs on the body, so the model tilt never moves it. Its roll follows the body's actual world yaw
	// rate (the stick's amount understates it in a drift); the spring arm keeps the free look's own rotation, so the
	// roll is always about the axis the view looks along, and the model's tilt never reaches it.
	CameraRoll.Update(Body->GetPhysicsAngularVelocityInDegrees().Z, DeltaSeconds, C);
	ApplyFlightCamera(DeltaSeconds, P, C, Pilot.FreeLook.Rotation, Pilot.bAfterburner);
	// Only the visual root tilts: the body keeps the physics attitude.
	const FQuat VisualRotation = Tilt.MeshRotation(P, VisualRotationOffset);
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
			OnDriftBoost.Broadcast(Event.Level);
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
	// A command of another carry generation starts every carried velocity from zero: nothing outlives a reset.
	if (Cmd.CarryGeneration != CarryStateGeneration)
	{
		CarryStates.Reset();
		CarryStateGeneration = Cmd.CarryGeneration;
	}
	if (Cmd.GlideSerial != GlideStateSerial)
	{
		GlideStateSerial = Cmd.GlideSerial;
		DriftState.OverCapGlideRateMs2 = Cmd.GlideRateMs2;
	}
	const FQuat MeshWorld = Handle->R();
	const FQuat ControlWorld = FlightCoreMath::ControlToWorld(MeshWorld, Cmd.BodyParams);
	// The body's velocity is the own velocity plus every carried velocity. The law flies the own velocity and
	// FlightCarry::Fly adds the stepped carries back, so the law's grip, caps and thrust never touch a carry.
	const FVector BodyMs = Handle->V() / FlightCoreMath::CmPerMeter;
	FVector FlownOwnMs = BodyMs;
	const FVector NextMs = FlightCarry::Fly(CarryStates, Cmd.Carries, BodyMs,
		[&](const FVector& OwnMs)
		{
			FlownOwnMs = OwnMs;
			const FVector OwnAccel = FlightControlMath::LinearAccelWorld(DriftState, ControlWorld, OwnMs * FlightCoreMath::CmPerMeter, Cmd.Command, Cmd.bHandbrakeCancelled, Cmd.ControlParams, DeltaTime);
			return OwnMs + OwnAccel * DeltaTime / FlightCoreMath::CmPerMeter;
		},
		DeltaTime);
	const FVector AngularAccel = FlightControlMath::AngularAccelWorld(ControlWorld, Handle->W(), Cmd.Command, Cmd.ControlParams, DriftState, FlownOwnMs);

	// Each law works in accelerations; scale by mass and inertia once, here. A non-finite next velocity (the law could
	// in principle produce one) is no velocity to fly: force nothing this step.
	if (!NextMs.ContainsNaN())
	{
		Handle->AddForce((NextMs - BodyMs) * FlightCoreMath::CmPerMeter / DeltaTime * Handle->M());
	}
	const FQuat InertiaWorld = MeshWorld * Handle->RotationOfMass();
	Handle->AddTorque(FlightCoreMath::TorqueForAngularAccel(InertiaWorld, FVector(Handle->I()), AngularAccel));
	// After the law, under the lock: publish the post-step drift state, its full-slide arc rate for the step's own
	// stick (the camera's look-ahead reads it) and the carried velocities with their generations for the game thread.
	{
		FScopeLock Lock(&CommandLock);
		FlightDriftLink::EndStep(DriftState, DriftStateGeneration, DriftSnapshot,
			static_cast<float>(FlightDriftMode::TargetArcRateDeg(DriftState, Cmd.Command.Turn, Cmd.ControlParams)));
		CarrySnapshot.Generation = CarryStateGeneration;
		CarrySnapshot.States = CarryStates;
	}
}

void AFlightShipPawn::ResetTo(const FTransform& Where)
{
	++RelocationCount;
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
	// No carried velocity survives the reset either: the orders are dropped and the new carry generation makes the
	// getters read zero at once and the physics thread empty its states on its next step.
	Carries.Reset();
	++CarryGeneration;
	uint32 NewGeneration = 0;
	{
		FScopeLock Lock(&CommandLock);
		PhysicsCommand.Command = FFlightCommand();
		PhysicsCommand.bHandbrakeCancelled = false;
		PhysicsCommand.Carries.Reset();
		PhysicsCommand.CarryGeneration = CarryGeneration;
		NewGeneration = FlightDriftLink::RequestReset(DriftRequests);
	}
	Tilt.Reset();
	VisualRotationOffset = FQuat::Identity;
	// The visible model shows the body again at once; Tick keeps it level from here.
	VisualRoot->SetRelativeRotation(FQuat::Identity);
	// The flight's camera roll ends with the flight: the camera is level at once, and the readout says so from here.
	CameraRoll.Reset();
	Telemetry.bHandbrake = false;
	Telemetry.bDrifting = false;
	Telemetry.DriftSlide = 0.f;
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
	++RelocationCount;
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
	// The view measures speed against the unscaled cap, so a ship flying faster than level 0 shows a wider view.
	FFlightControlParams CameraControl = C;
	CameraControl.TopSpeed = GetUnscaledControlParams().TopSpeed;
	CameraControl.AfterburnerMultiplier = GetUnscaledControlParams().AfterburnerMultiplier;
	if (ChaseArm)
	{
		ChaseArm->SetChase(bChase, P, CameraControl, FreeLook);
		ChaseArm->SetInertiaBlocked(IsCameraInertiaBlocked());
		ChaseArm->SetFramingHeld(IsCameraFramingHeld());
		ChaseArm->SetFOVInputs(Camera, OverrideFOV);
	}
	else if (C.bChaseCamera && !bWarnedNoChaseArm)
	{
		// A subclass that swapped the arm's class cannot chase: say so once per pawn rather than fly the spring arm silently.
		bWarnedNoChaseArm = true;
		UE_LOG(LogFlightControl, Warning, TEXT("%s: bChaseCamera is set, but the SpringArm is a %s, not a UFlightChaseArmComponent; the ship keeps the spring arm."),
			*GetName(), *GetNameSafe(SpringArm ? SpringArm->GetClass() : nullptr));
	}
	if (!bChase)
	{
		Camera->SetFieldOfView(FlightLookMath::UpdateFOV(Camera->FieldOfView, bAfterburner, DeltaSeconds, CameraControl, OverrideFOV));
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
	Telemetry.DriftSlide = DriftReporter.Slide;
	Telemetry.DriftCharge = FlightDriftCharge::Fraction(DriftReporter.ChargeSeconds, C.DriftSecondsPerLevel);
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
	// Every hit is reported to the game; what counts as damage is the game's rule, not the flight's.
	FFlightContactEvent Contact;
	Contact.ImpactSpeedMs = FlightContact::ImpactSpeedMs(PrevVelocity, Hit.ImpactNormal, GetActorLocation(), Hit.ImpactPoint);
	Contact.ImpactPoint = Hit.ImpactPoint;
	Contact.ImpactNormal = Hit.ImpactNormal;
	Contact.NormalImpulse = NormalImpulse;
	Contact.OtherActor = OtherActor;
	Contact.OtherComponent = OtherComponent;
	Contact.bNewImpact = true;
	ReportContact(Contact);
}

void AFlightShipPawn::ReportContact(const FFlightContactEvent& Contact)
{
	// The drift law shares this grip-loss timer with SuspendGrip over the thread hand-off. Request it before the
	// broadcast, so a handler's reset can clear it.
	{
		FScopeLock Lock(&CommandLock);
		FlightDriftLink::RequestGripLoss(DriftRequests, GetControlParams().ContactGripLossSeconds);
	}
	LastHitTime = GetWorld()->GetTimeSeconds();
	if (FlightContact::IsRecordableImpact(Contact.ImpactSpeedMs, GetBodyParams()))
	{
		Telemetry.LastImpactMs = Contact.ImpactSpeedMs;
		Telemetry.bHasImpact = true;
	}
	// The contact is a broadcast scope like the tick's: a handler's ResetTo queues its notifications until the
	// contact has reached every listener, so a listener bound later hears the hit before the reset caused by it.
	EnterBroadcast();
	OnContact.Broadcast(Contact);
	LeaveBroadcast();
}
