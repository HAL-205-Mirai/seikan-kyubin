#include "Cargo/CargoRing.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace
{
	/** The share of the remaining gap a lag of LagS closes in DeltaSeconds; frame-rate independent. */
	float GetLagFollowAlpha(const float LagS, const float DeltaSeconds)
	{
		return LagS > 0.f ? 1.f - FMath::Exp(-DeltaSeconds / LagS) : 1.f;
	}
}

ACargoRing::ACargoRing()
{
	PrimaryActorTick.bCanEverTick = true;
	// The ship's body moves in async physics; the lag reads it after that sync, or it trails a frame and jitters.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	CargoClass = ACargoActor::StaticClass();

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OrbitRoot = CreateDefaultSubobject<USceneComponent>(TEXT("OrbitRoot"));
	OrbitRoot->SetupAttachment(Root);
}

void ACargoRing::BeginPlay()
{
	Super::BeginPlay();
	AppliedCargoScale = CargoScale;
	AddCargo(InitialCount);
}

void ACargoRing::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const FCargoRingSlot& Slot : Slots)
	{
		if (IsValid(Slot.Cargo))
		{
			Slot.Cargo->Destroy();
		}
	}
	Slots.Reset();
	Super::EndPlay(EndPlayReason);
}

void ACargoRing::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepRing(DeltaSeconds);
}

int32 ACargoRing::AddCargo(const int32 Count)
{
	UWorld* World = GetWorld();
	const int32 ToAdd = FMath::Clamp(Count, 0, Capacity - Slots.Num());
	if (!World || ToAdd == 0 || !CargoClass)
	{
		return 0;
	}

	const int32 FirstNew = Slots.Num();
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Added = 0; Added < ToAdd; ++Added)
	{
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(CargoClass, OrbitRoot->GetComponentTransform(), Params);
		Cargo->SetDefinition(DefaultDefinition, AppliedCargoScale);
		Cargo->AttachToComponent(OrbitRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Slots.Add({ Cargo });
	}

	Respace();
	// New cargo appear at their place on the ring; only the cargo already there slide.
	for (int32 Index = FirstNew; Index < Slots.Num(); ++Index)
	{
		Slots[Index].FromDeg = Slots[Index].ToDeg;
	}
	PlaceCargoOnRing();
	return ToAdd;
}

bool ACargoRing::PickUp(ACargoActor& FreeCargo)
{
	if (IsFull())
	{
		return false;
	}
	UStaticMeshComponent* Mesh = FreeCargo.GetMesh();
	const FVector FloatingScale = Mesh->GetRelativeScale3D();
	FreeCargo.SetDefinition(FreeCargo.GetDefinition(), AppliedCargoScale);
	const FVector HeldScale = Mesh->GetRelativeScale3D();
	Mesh->SetRelativeScale3D(FloatingScale);
	FreeCargo.BeginJoinRing(HeldScale, PickupBlendS);

	const FTransform JoinFrom = FreeCargo.GetActorTransform();
	FreeCargo.AttachToComponent(OrbitRoot, FAttachmentTransformRules::KeepWorldTransform);
	Slots.Add({ &FreeCargo });
	Respace();
	FCargoRingSlot& Joined = Slots.Last();
	Joined.FromDeg = Joined.ToDeg;
	Joined.JoinFrom = JoinFrom;
	PlaceCargoOnRing();
	return true;
}

bool ACargoRing::RemoveCargoAt(const int32 Index)
{
	if (!Slots.IsValidIndex(Index))
	{
		return false;
	}
	if (IsValid(Slots[Index].Cargo))
	{
		Slots[Index].Cargo->Destroy();
	}
	Slots.RemoveAt(Index);
	Respace();
	PlaceCargoOnRing();
	return true;
}

bool ACargoRing::GetSlotAngleDeg(const int32 Index, float& OutDeg) const
{
	if (!Slots.IsValidIndex(Index))
	{
		return false;
	}
	OutDeg = FRotator::ClampAxis(GetDrawnAngleDeg(Slots[Index]));
	return true;
}

ACargoActor* ACargoRing::GetCargoAt(const int32 Index) const
{
	return Slots.IsValidIndex(Index) ? Slots[Index].Cargo.Get() : nullptr;
}

float ACargoRing::GetShortestTargetDeg(const float FromDeg, const float TargetDeg)
{
	return FromDeg + FMath::FindDeltaAngleDegrees(FromDeg, TargetDeg);
}

void ACargoRing::StepRing(const float DeltaSeconds)
{
	DropDestroyedCargo();
	ApplyCargoScaleIfChanged();
	FollowAttachParentWithLag(DeltaSeconds);

	SpinDeg = FMath::Fmod(SpinDeg + OrbitSpeedDegS * DeltaSeconds, 360.f);
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(SpinDeg));
	OrbitRoot->SetRelativeRotation(OrbitPlaneRotation.Quaternion() * Spin);

	RespaceElapsedS += DeltaSeconds;
	PlaceCargoOnRing();
	LaunchPendingIfReady(DeltaSeconds);
}

void ACargoRing::QueueLaunch(const FVector& AimPoint)
{
	QueueVolley({ AimPoint });
}

void ACargoRing::QueueVolley(TArray<FVector> AimPoints)
{
	PendingAimPoints = MoveTemp(AimPoints);
}

void ACargoRing::LaunchPendingIfReady(const float DeltaSeconds)
{
	LaunchCooldownLeftS = FMath::Max(0.f, LaunchCooldownLeftS - DeltaSeconds);
	const TArray<FVector> AimPoints = MoveTemp(PendingAimPoints);
	PendingAimPoints.Reset();
	if (LaunchCooldownLeftS > 0.f)
	{
		return;
	}
	bool bLaunchedAny = false;
	for (const FVector& AimPoint : AimPoints)
	{
		bLaunchedAny |= LaunchOneAt(AimPoint);
	}
	if (bLaunchedAny)
	{
		LaunchCooldownLeftS = LaunchCooldownS;
	}
}

bool ACargoRing::LaunchOneAt(const FVector& AimPoint)
{
	const int32 Index = FindLaunchIndex(AimPoint);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const AActor* Ship = GetAttachParentActor();
	// The ship that launched it gets the delivery when the cargo reaches a planet.
	Slots[Index].Cargo->SetInstigator(Cast<APawn>(GetOwner()));
	if (!Slots[Index].Cargo->Launch(AimPoint, Ship ? Ship->GetVelocity() : FVector::ZeroVector))
	{
		return false;
	}
	Slots.RemoveAt(Index);
	Respace();
	PlaceCargoOnRing();
	return true;
}

int32 ACargoRing::FindLaunchIndex(const FVector& AimPoint) const
{
	// The cargo nearest the aim's direction on the ring sits on the side facing the aim, so it never flies through the
	// ship. Of two equally near, the one the spin carries towards that direction wins.
	constexpr float SpinSideTieDeg = 0.01f;
	const FVector AimInPlane = (Root->GetComponentQuat() * OrbitPlaneRotation.Quaternion()).UnrotateVector(AimPoint - OrbitRoot->GetComponentLocation());
	const float AimDeg = FMath::RadiansToDegrees(FMath::Atan2(AimInPlane.Y, AimInPlane.X));
	int32 BestIndex = INDEX_NONE;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const float ToAimDeg = FMath::FindDeltaAngleDegrees(SpinDeg + GetDrawnAngleDeg(Slots[Index]), AimDeg);
		const float Score = FMath::Abs(ToAimDeg) - (ToAimDeg * OrbitSpeedDegS > 0.f ? SpinSideTieDeg : 0.f);
		if (Score < BestScore)
		{
			BestScore = Score;
			BestIndex = Index;
		}
	}
	return BestIndex;
}

void ACargoRing::DropDestroyedCargo()
{
	// A Blueprint compile while playing replaces this ring and destroys the old one's cargo under the copied slots.
	if (Slots.RemoveAll([](const FCargoRingSlot& Slot) { return !IsValid(Slot.Cargo); }) > 0)
	{
		Respace();
	}
}

void ACargoRing::ApplyCargoScaleIfChanged()
{
	if (AppliedCargoScale == CargoScale)
	{
		return;
	}
	AppliedCargoScale = CargoScale;
	for (const FCargoRingSlot& Slot : Slots)
	{
		Slot.Cargo->SetDefinition(Slot.Cargo->GetDefinition(), AppliedCargoScale);
	}
}

void ACargoRing::FollowAttachParentWithLag(const float DeltaSeconds)
{
	const USceneComponent* AttachParent = Root->GetAttachParent();
	const AActor* Ship = GetAttachParentActor();
	if (!AttachParent || !Ship || !Ship->GetRootComponent())
	{
		return;
	}
	// The flight direction is the ship's root; the tilt is the attach point against it (the visual's bank and pitch).
	// The tilt never passes 90 degrees, so its Euler angles lag one by one without gimbal trouble.
	const FQuat FlightDirection = Ship->GetRootComponent()->GetComponentQuat();
	const FRotator Tilt = (FlightDirection.Inverse() * AttachParent->GetComponentQuat()).Rotator();
	const FVector Target = AttachParent->GetComponentLocation();
	const float ShipSpeed = Ship->GetVelocity().Size();
	if (!LaggedLocation)
	{
		LaggedLocation = Target;
		LaggedSpeed = ShipSpeed;
		LaggedPitchDeg = Tilt.Pitch;
		LaggedRollDeg = Tilt.Roll;
	}
	LaggedPitchDeg += FMath::FindDeltaAngleDegrees(LaggedPitchDeg, Tilt.Pitch) * GetLagFollowAlpha(PitchLagS, DeltaSeconds);
	LaggedRollDeg += FMath::FindDeltaAngleDegrees(LaggedRollDeg, Tilt.Roll) * GetLagFollowAlpha(RollLagS, DeltaSeconds);

	LaggedLocation = PursueTarget(*LaggedLocation, Target, ShipSpeed, DeltaSeconds);
	SetActorLocationAndRotation(*LaggedLocation, FlightDirection * FRotator(LaggedPitchDeg, Tilt.Yaw, LaggedRollDeg).Quaternion());
}

FVector ACargoRing::PursueTarget(const FVector& From, const FVector& Target, const float ShipSpeed, const float DeltaSeconds)
{
	if (PositionLagS <= 0.f)
	{
		LaggedSpeed = ShipSpeed;
		return Target;
	}
	// Straight at the ship's centre at the ship's lagged speed plus a catch-up share of the gap: a steady flight first
	// leaves the ring behind, then the gap speeds it up until it rides on the centre.
	LaggedSpeed += (ShipSpeed - LaggedSpeed) * GetLagFollowAlpha(PositionLagS, DeltaSeconds);
	const FVector ToTarget = Target - From;
	const double StepCm = (LaggedSpeed + ToTarget.Size() / PositionLagS) * DeltaSeconds;
	const FVector Pursued = From + ToTarget.GetClampedToMaxSize(StepCm);
	return Target + (Pursued - Target).GetClampedToMaxSize(MaxPositionLagCm);
}

float ACargoRing::GetRespaceAlpha() const
{
	return RespaceS > 0.f ? FMath::Clamp(RespaceElapsedS / RespaceS, 0.f, 1.f) : 1.f;
}

float ACargoRing::GetDrawnAngleDeg(const FCargoRingSlot& Slot) const
{
	return FMath::Lerp(Slot.FromDeg, Slot.ToDeg, FMath::SmoothStep(0.f, 1.f, GetRespaceAlpha()));
}

void ACargoRing::Respace()
{
	// Every slide starts from where the cargo is drawn now, so a change in the middle of a slide never jumps.
	const int32 Count = Slots.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FCargoRingSlot& Slot = Slots[Index];
		const float DrawnDeg = FRotator::ClampAxis(GetDrawnAngleDeg(Slot));
		Slot.FromDeg = DrawnDeg;
		Slot.ToDeg = GetShortestTargetDeg(DrawnDeg, 360.f * Index / Count);
	}
	RespaceElapsedS = 0.f;
}

void ACargoRing::PlaceCargoOnRing()
{
	for (FCargoRingSlot& Slot : Slots)
	{
		if (!IsValid(Slot.Cargo))
		{
			continue;
		}
		const float AngleRad = FMath::DegreesToRadians(GetDrawnAngleDeg(Slot));
		const FTransform OnRing(FQuat::Identity,
			FVector(RadiusCm * FMath::Cos(AngleRad), RadiusCm * FMath::Sin(AngleRad), 0.0));
		if (!Slot.JoinFrom)
		{
			Slot.Cargo->SetActorRelativeTransform(OnRing);
			continue;
		}
		// The target is read again every frame, so the cargo homes in on its place while the ring spins and flies.
		const FTransform Target = OnRing * OrbitRoot->GetComponentTransform();
		const double Alpha = Slot.Cargo->GetJoinAlpha();
		Slot.Cargo->SetActorLocationAndRotation(FMath::Lerp(Slot.JoinFrom->GetLocation(), Target.GetLocation(), Alpha),
			FQuat::Slerp(Slot.JoinFrom->GetRotation(), Target.GetRotation(), Alpha));
		if (Alpha >= 1.0)
		{
			Slot.JoinFrom.Reset();
		}
	}
}
