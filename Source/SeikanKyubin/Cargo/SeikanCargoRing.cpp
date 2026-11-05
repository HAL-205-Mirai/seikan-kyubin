#include "Cargo/SeikanCargoRing.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

ASeikanCargoRing::ASeikanCargoRing()
{
	PrimaryActorTick.bCanEverTick = true;
	CargoClass = ACargoActor::StaticClass();

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	OrbitRoot = CreateDefaultSubobject<USceneComponent>(TEXT("OrbitRoot"));
	OrbitRoot->SetupAttachment(Root);
}

void ASeikanCargoRing::BeginPlay()
{
	Super::BeginPlay();
	AddCargo(FMath::Clamp(InitialCount, 0, Capacity));
}

void ASeikanCargoRing::EndPlay(const EEndPlayReason::Type EndPlayReason)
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

void ASeikanCargoRing::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StepRing(DeltaSeconds);
}

int32 ASeikanCargoRing::AddCargo(const int32 Count)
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
		Cargo->SetDefinition(DefaultDefinition);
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

bool ASeikanCargoRing::RemoveCargoAt(const int32 Index)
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

bool ASeikanCargoRing::GetSlotAngleDeg(const int32 Index, float& OutDeg) const
{
	if (!Slots.IsValidIndex(Index))
	{
		return false;
	}
	OutDeg = FRotator::ClampAxis(GetDrawnAngleDeg(Slots[Index]));
	return true;
}

ACargoActor* ASeikanCargoRing::GetCargoAt(const int32 Index) const
{
	return Slots.IsValidIndex(Index) ? Slots[Index].Cargo.Get() : nullptr;
}

float ASeikanCargoRing::GetShortestTargetDeg(const float FromDeg, const float TargetDeg)
{
	return FromDeg + FMath::FindDeltaAngleDegrees(FromDeg, TargetDeg);
}

void ASeikanCargoRing::StepRing(const float DeltaSeconds)
{
	DropDestroyedCargo();

	SpinDeg = FMath::Fmod(SpinDeg + OrbitSpeedDegS * DeltaSeconds, 360.f);
	const FQuat Spin(FVector::UpVector, FMath::DegreesToRadians(SpinDeg));
	OrbitRoot->SetRelativeRotation(OrbitPlaneRotation.Quaternion() * Spin);

	const bool bWasSliding = GetRespaceAlpha() < 1.f;
	RespaceElapsedS += DeltaSeconds;
	if (bWasSliding)
	{
		PlaceCargoOnRing();
	}
}

void ASeikanCargoRing::DropDestroyedCargo()
{
	// A Blueprint compile while playing replaces this ring and destroys the old one's cargo under the copied slots.
	if (Slots.RemoveAll([](const FCargoRingSlot& Slot) { return !IsValid(Slot.Cargo); }) > 0)
	{
		Respace();
	}
}

float ASeikanCargoRing::GetRespaceAlpha() const
{
	return RespaceS > 0.f ? FMath::Clamp(RespaceElapsedS / RespaceS, 0.f, 1.f) : 1.f;
}

float ASeikanCargoRing::GetDrawnAngleDeg(const FCargoRingSlot& Slot) const
{
	return FMath::Lerp(Slot.FromDeg, Slot.ToDeg, FMath::SmoothStep(0.f, 1.f, GetRespaceAlpha()));
}

void ASeikanCargoRing::Respace()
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

void ASeikanCargoRing::PlaceCargoOnRing()
{
	for (const FCargoRingSlot& Slot : Slots)
	{
		const float AngleRad = FMath::DegreesToRadians(GetDrawnAngleDeg(Slot));
		const FVector OnRing(RadiusCm * FMath::Cos(AngleRad), RadiusCm * FMath::Sin(AngleRad), 0.0);
		Slot.Cargo->SetActorRelativeTransform(FTransform(FQuat::Identity, OnRing));
	}
}
