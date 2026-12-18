#include "Cargo/CargoRing.h"

#include "Algo/Count.h"
#include "Audio/SKKBSfx.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoInstances.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoSunLight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameRound/GameRoundClockComponent.h"

namespace
{
	const UCargoDefinition& GetKindOrDefault(const UCargoDefinition* Definition)
	{
		return Definition ? *Definition : *GetDefault<UCargoDefinition>();
	}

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
	PlaceStream.Initialize(Seed);
	if (!Tuning)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no Tuning; the cargo ring uses the class defaults."), *GetName());
	}
	AddCargo(GetTuning().InitialCount);
}

void ACargoRing::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepRing(DeltaSeconds);
}

int32 ACargoRing::AddCargo(const int32 Count)
{
	const EPlanetColour Colour = GetKindOrDefault(DefaultDefinition).PlanetColour;
	const int32 Room = FMath::Min(GetCapacity() - Slots.Num(), GetColourCapacity() - GetHeldCountOf(Colour));
	const int32 ToAdd = FMath::Clamp(Count, 0, FMath::Max(0, Room));
	if (ToAdd == 0)
	{
		return 0;
	}

	const int32 FirstNew = Slots.Num();
	for (int32 Added = 0; Added < ToAdd; ++Added)
	{
		DrawSlotPlace(Slots.Add_GetRef({ DefaultDefinition.Get() }));
	}

	Respace();
	// New cargo appear at their place on the ring; only the cargo already there slide.
	for (int32 Index = FirstNew; Index < Slots.Num(); ++Index)
	{
		Slots[Index].FromDeg = Slots[Index].ToDeg;
	}
	DrawCargo();
	return ToAdd;
}

bool ACargoRing::IsRoundInPlay() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return !GameState || UGameRoundClockComponent::IsRoundInPlayOn(*GameState);
}

bool ACargoRing::PickUp(const FCargoPickup& Pickup)
{
	if (bLocked || !CanTake(GetKindOrDefault(Pickup.Definition).PlanetColour) || !IsRoundInPlay())
	{
		return false;
	}
	FCargoRingSlot NewSlot{ Pickup.Definition };
	NewSlot.JoinFrom = Pickup.MeshTransform;
	DrawSlotPlace(NewSlot);

	const int32 JoinIndex = FindJoinIndex(Pickup.Definition);
	Slots.Insert(MoveTemp(NewSlot), JoinIndex);
	Respace();
	// The joined cargo appears at its angle; the arcs after it slide one slot on.
	Slots[JoinIndex].FromDeg = Slots[JoinIndex].ToDeg;
	DrawCargo();
	SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Cargo, SpacePickup);
	return true;
}

int32 ACargoRing::FindJoinIndex(const UCargoDefinition* Definition) const
{
	const int32 LastOfDefinition = Slots.FindLastByPredicate([Definition](const FCargoRingSlot& Slot)
	{
		return Slot.Definition == Definition;
	});
	return LastOfDefinition == INDEX_NONE ? Slots.Num() : LastOfDefinition + 1;
}

void ACargoRing::DrawSlotPlace(FCargoRingSlot& Slot)
{
	Slot.RadiusAlpha = PlaceStream.FRand();
	Slot.HeightAlpha = PlaceStream.FRand();
}

void ACargoRing::AbsorbAll()
{
	if (bLocked)
	{
		return;
	}
	bLocked = true;
	AbsorbElapsedS = 0.f;
	DestroyFlyingCargo();
}

void ACargoRing::RemoveAllCargo()
{
	ClearCargo();
	AbsorbElapsedS.Reset();
	bLocked = false;
	DestroyFlyingCargo();
}

void ACargoRing::DestroyFlyingCargo()
{
	for (ACargoActor* Cargo : TActorRange<ACargoActor>(GetWorld()))
	{
		if (Cargo->GetOwner() == this && Cargo->GetState() == ECargoState::Flying)
		{
			Cargo->Destroy();
		}
	}
}

void ACargoRing::ClearCargo()
{
	Slots.Reset();
	Respace();
	DrawCargo();
}

float ACargoRing::GetAbsorbAlpha() const
{
	if (!AbsorbElapsedS)
	{
		return 0.f;
	}
	const float TimeAlpha = AbsorbDurationS > 0.f ? FMath::Clamp(*AbsorbElapsedS / AbsorbDurationS, 0.f, 1.f) : 1.f;
	return FMath::Square(TimeAlpha);
}

bool ACargoRing::RemoveCargoAt(const int32 Index)
{
	if (!Slots.IsValidIndex(Index))
	{
		return false;
	}
	Slots.RemoveAt(Index);
	Respace();
	DrawCargo();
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

const UCargoDefinition* ACargoRing::GetSlotDefinition(const int32 Index) const
{
	return Slots.IsValidIndex(Index) ? Slots[Index].Definition.Get() : nullptr;
}

FTransform ACargoRing::GetSlotTransform(const int32 Index) const
{
	return Slots.IsValidIndex(Index) ? GetSlotWorldTransform(Slots[Index]) : FTransform::Identity;
}

float ACargoRing::GetShortestTargetDeg(const float FromDeg, const float TargetDeg)
{
	return FromDeg + FMath::FindDeltaAngleDegrees(FromDeg, TargetDeg);
}

void ACargoRing::StepRing(const float DeltaSeconds)
{
	FollowAttachParentWithLag(DeltaSeconds);
	LaunchCooldownLeftS = FMath::Max(0.f, LaunchCooldownLeftS - DeltaSeconds);

	if (AbsorbElapsedS)
	{
		*AbsorbElapsedS += DeltaSeconds;
	}
	const float SpinSpeedDegS = OrbitSpeedDegS * FMath::Lerp(1.f, AbsorbSpinMultiplier, GetAbsorbAlpha());
	SpinDeg = FMath::Fmod(SpinDeg + SpinSpeedDegS * DeltaSeconds, 360.f);
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(SpinDeg));
	OrbitRoot->SetRelativeRotation(OrbitPlaneRotation.Quaternion() * Spin);

	SelfSpinClockS += DeltaSeconds;
	for (FCargoRingSlot& Slot : Slots)
	{
		Slot.JoinElapsedS += DeltaSeconds;
		if (Slot.JoinElapsedS >= PickupBlendS)
		{
			Slot.JoinFrom.Reset();
		}
	}

	RespaceElapsedS += DeltaSeconds;
	if (AbsorbElapsedS && *AbsorbElapsedS >= AbsorbDurationS)
	{
		ClearCargo();
		AbsorbElapsedS.Reset();
	}
	DrawCargo();
}

bool ACargoRing::HasCargoOf(const EPlanetColour Colour) const
{
	return Colour != EPlanetColour::None && Slots.ContainsByPredicate([Colour](const FCargoRingSlot& Slot)
	{
		return GetKindOrDefault(Slot.Definition).PlanetColour == Colour;
	});
}

int32 ACargoRing::GetColourCapacity() const
{
	return FMath::Max(1, FMath::FloorToInt32(GetCapacity() * GetTuning().MaxColourShare));
}

int32 ACargoRing::GetHeldCountOf(const EPlanetColour Colour) const
{
	return Algo::CountIf(Slots, [Colour](const FCargoRingSlot& Slot)
	{
		return GetKindOrDefault(Slot.Definition).PlanetColour == Colour;
	});
}

bool ACargoRing::CanTake(const EPlanetColour Colour) const
{
	return !IsFull() && GetHeldCountOf(Colour) < GetColourCapacity();
}

bool ACargoRing::TryLaunchAt(UCargoReceiverComponent& Receiver)
{
	UWorld* World = GetWorld();
	if (bLocked || !IsLaunchReady() || !World || !CargoClass || !IsRoundInPlay())
	{
		return false;
	}
	const int32 Index = FindLaunchIndex(Receiver);
	if (Index == INDEX_NONE || !Receiver.TryReserve())
	{
		return false;
	}
	const FCargoRingSlot& Slot = Slots[Index];
	const FTransform Drawn = GetSlotWorldTransform(Slot);
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// The drawn rotation, so the cargo's own spin goes on from the angle the ring drew.
	ACargoActor* Cargo = World->SpawnActor<ACargoActor>(CargoClass, FTransform(Drawn.GetRotation(), Drawn.GetLocation()), Params);
	if (!Cargo)
	{
		Receiver.Release();
		return false;
	}
	Cargo->SetDefinition(Slot.Definition);
	// The launched cargo keeps the size the ring drew it at.
	Cargo->GetMesh()->SetWorldScale3D(Drawn.GetScale3D());
	// The ship that launched it gets the delivery when the cargo arrives.
	Cargo->SetInstigator(Cast<APawn>(GetOwner()));
	if (!Cargo->Launch(Receiver))
	{
		Receiver.Release();
		Cargo->Destroy();
		return false;
	}
	LaunchCooldownLeftS = GetTuning().LaunchCooldownS;
	Slots.RemoveAt(Index);
	Respace();
	DrawCargo();
	return true;
}

int32 ACargoRing::FindLaunchIndex(const UCargoReceiverComponent& Receiver) const
{
	// The cargo nearest the receiver's direction on the ring sits on the side facing it, so it never flies through the
	// ship. Of two equally near, the one the spin carries towards that direction wins.
	constexpr float SpinSideTieDeg = 0.01f;
	const FVector ToReceiver = (Root->GetComponentQuat() * OrbitPlaneRotation.Quaternion()).UnrotateVector(
		Receiver.GetComponentLocation() - OrbitRoot->GetComponentLocation());
	const float ReceiverDeg = FMath::RadiansToDegrees(FMath::Atan2(ToReceiver.Y, ToReceiver.X));
	int32 BestIndex = INDEX_NONE;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Receiver.Colour == EPlanetColour::None || GetKindOrDefault(Slots[Index].Definition).PlanetColour != Receiver.Colour)
		{
			continue;
		}
		const float ToReceiverDeg = FMath::FindDeltaAngleDegrees(SpinDeg + GetDrawnAngleDeg(Slots[Index]), ReceiverDeg);
		const float Score = FMath::Abs(ToReceiverDeg) - (ToReceiverDeg * OrbitSpeedDegS > 0.f ? SpinSideTieDeg : 0.f);
		if (Score < BestScore)
		{
			BestScore = Score;
			BestIndex = Index;
		}
	}
	return BestIndex;
}

float ACargoRing::GetFittingEdgeCm() const
{
	const float ArcShare = FMath::Lerp(FromArcShare, ToArcShare, FMath::SmoothStep(0.f, 1.f, GetRespaceAlpha()));
	return UE_TWO_PI * InnerRadiusCm * ArcShare * FillRatio;
}

FVector ACargoRing::GetHeldMeshScale(const UCargoDefinition& Kind) const
{
	const float FittingScale = Kind.DisplayEdgeCm > UE_KINDA_SMALL_NUMBER ? GetFittingEdgeCm() / Kind.DisplayEdgeCm : MaxCargoScale;
	return Kind.GetMeshScale(FMath::Min(MaxCargoScale, FittingScale) * (1.f - GetAbsorbAlpha()));
}

FTransform ACargoRing::GetSlotWorldTransform(const FCargoRingSlot& Slot) const
{
	const UCargoDefinition& Kind = GetKindOrDefault(Slot.Definition);
	const float SelfSpinDeg = FMath::Fmod(SelfSpinClockS * Kind.SelfSpinDegS, 360.0);
	const FTransform OnRing = FTransform(FRotator(0.f, SelfSpinDeg, 0.f), GetSlotLocation(Slot), GetHeldMeshScale(Kind)) * OrbitRoot->GetComponentTransform();
	if (!Slot.JoinFrom)
	{
		return OnRing;
	}
	// The target is read again every frame, so the cargo homes in on its place while the ring spins and flies.
	const double Alpha = PickupBlendS > 0.f ? FMath::SmoothStep(0.f, 1.f, Slot.JoinElapsedS / PickupBlendS) : 1.0;
	return FTransform(FQuat::Slerp(Slot.JoinFrom->GetRotation(), OnRing.GetRotation(), Alpha),
		FMath::Lerp(Slot.JoinFrom->GetLocation(), OnRing.GetLocation(), Alpha),
		FMath::Lerp(Slot.JoinFrom->GetScale3D(), OnRing.GetScale3D(), Alpha));
}

FVector ACargoRing::GetSlotLocation(const FCargoRingSlot& Slot) const
{
	const float AngleRad = FMath::DegreesToRadians(GetDrawnAngleDeg(Slot));
	// Uniform in the ring's area, not its radius, as on a cargo star's ring.
	const double RadiusCm = FMath::Sqrt(FMath::Lerp(FMath::Square(double(InnerRadiusCm)),
		FMath::Square(double(FMath::Max(InnerRadiusCm, OuterRadiusCm))), double(Slot.RadiusAlpha)));
	const float HalfExtraCm = 0.5f * FMath::Lerp(FromExtraThicknessCm, ToExtraThicknessCm, FMath::SmoothStep(0.f, 1.f, GetRespaceAlpha()));
	const double HeightCm = FMath::Lerp(HeightRangeCm.Min - HalfExtraCm, HeightRangeCm.Max + HalfExtraCm, Slot.HeightAlpha);
	return FVector(RadiusCm * FMath::Cos(AngleRad), RadiusCm * FMath::Sin(AngleRad), HeightCm) * (1.0 - GetAbsorbAlpha());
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
	if (!PositionOffset.LastAnchorVelocity)
	{
		LaggedPitchDeg = Tilt.Pitch;
		LaggedRollDeg = Tilt.Roll;
	}
	LaggedPitchDeg += FMath::FindDeltaAngleDegrees(LaggedPitchDeg, Tilt.Pitch) * GetLagFollowAlpha(PitchLagS, DeltaSeconds);
	LaggedRollDeg += FMath::FindDeltaAngleDegrees(LaggedRollDeg, Tilt.Roll) * GetLagFollowAlpha(RollLagS, DeltaSeconds);

	const FVector OffPoint = PositionOffset.Step(Ship->GetVelocity(), PositionSpringHz, PositionDampingRatio, MaxPositionLagCm, DeltaSeconds);
	SetActorLocationAndRotation(AttachParent->GetComponentLocation() + OffPoint,
		FlightDirection * FRotator(LaggedPitchDeg, Tilt.Yaw, LaggedRollDeg).Quaternion());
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
	// An arc share of 0 marks an empty ring: its first cargo start at their fitting size instead of shrinking to it.
	const float DrawnArcShare = FMath::Lerp(FromArcShare, ToArcShare, FMath::SmoothStep(0.f, 1.f, GetRespaceAlpha()));
	ToArcShare = Count > 0 ? 1.f / FMath::Min(Count, ShrinkStopCount) : 0.f;
	FromArcShare = DrawnArcShare > 0.f ? DrawnArcShare : ToArcShare;
	FromExtraThicknessCm = FMath::Lerp(FromExtraThicknessCm, ToExtraThicknessCm, FMath::SmoothStep(0.f, 1.f, GetRespaceAlpha()));
	ToExtraThicknessCm = FMath::Max(0.f, static_cast<float>(Count) / FMath::Max(ShrinkStopCount, 1) - 1.f) * ThicknessPerExtraRingCm;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FCargoRingSlot& Slot = Slots[Index];
		const float DrawnDeg = FRotator::ClampAxis(GetDrawnAngleDeg(Slot));
		Slot.FromDeg = DrawnDeg;
		Slot.ToDeg = GetShortestTargetDeg(DrawnDeg, 360.f * Index / Count);
	}
	RespaceElapsedS = 0.f;
}

UInstancedStaticMeshComponent& ACargoRing::FindOrAddKindMesh(const UCargoDefinition& Kind)
{
	if (const TObjectPtr<UInstancedStaticMeshComponent>* Found = KindMeshes.Find(&Kind))
	{
		return **Found;
	}
	UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(Root);
	CargoInstances::PrepareComponent(*Mesh);
	Mesh->RegisterComponent();
	Kind.ApplyTo(*Mesh);
	// ApplyTo scales the component to the cargo's size; here each instance carries its own size.
	Mesh->SetRelativeScale3D(FVector::OneVector);
	KindMeshes.Add(&Kind, Mesh);
	return *Mesh;
}

void ACargoRing::DrawCargo()
{
	TMap<const UCargoDefinition*, TArray<FTransform>> KindTransforms;
	for (const FCargoRingSlot& Slot : Slots)
	{
		const UCargoDefinition& Kind = GetKindOrDefault(Slot.Definition);
		FindOrAddKindMesh(Kind);
		KindTransforms.FindOrAdd(&Kind).Add(GetSlotWorldTransform(Slot));
	}
	// ponytail: every instance is rewritten each step; fine for 60 cargo, past a few hundred write only what moved.
	for (const TPair<TObjectPtr<const UCargoDefinition>, TObjectPtr<UInstancedStaticMeshComponent>>& KindMesh : KindMeshes)
	{
		const TArray<FTransform>* Transforms = KindTransforms.Find(KindMesh.Key.Get());
		const TArray<FTransform> None;
		CargoInstances::Draw(*KindMesh.Value, Transforms ? *Transforms : None);
		CargoSunLight::ApplySun(*KindMesh.Value, GetActorLocation());
	}
}
