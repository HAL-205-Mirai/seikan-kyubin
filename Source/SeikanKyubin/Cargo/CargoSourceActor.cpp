#include "Cargo/CargoSourceActor.h"

#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoInstances.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoSunLight.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LineBatchComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"

namespace CargoSourceActorPrivate
{
	TAutoConsoleVariable<int32> CVarShowOrbits(
		TEXT("skkb.CargoSources.ShowOrbits"), 0,
		TEXT("1: draws the orbit of every floating cargo of every cargo source each frame."));

	const FLinearColor OrbitColour(0.4f, 1.f, 0.4f);
	constexpr int32 OrbitSides = 64;
}

ACargoSourceActor::ACargoSourceActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	CargoMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CargoMesh"));
	CargoMesh->SetupAttachment(GetRootComponent());
	CargoInstances::PrepareComponent(*CargoMesh);

	EditorLines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("EditorLines"));
	EditorLines->SetupAttachment(GetRootComponent());
	EditorLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EditorLines->SetGenerateOverlapEvents(false);
	EditorLines->SetCastShadow(false);
	EditorLines->SetHiddenInGame(true);
	EditorLines->PrimaryComponentTick.bCanEverTick = false;
	EditorLines->bIsEditorOnly = true;
}

void ACargoSourceActor::Configure(const FCargoSourceActorSetup& Setup)
{
	Item = Setup.Item;
	Context = Setup.Context;
	MaxDrawDistanceCm = Setup.MaxDrawDistanceCm;
	bDrawPreview = Setup.bDrawPreview;
	bDrawRange = Setup.bDrawRange;
	bDrawOrbits = Setup.bDrawOrbits;
	ApplyLook();
}

const UCargoDefinition& ACargoSourceActor::GetLook() const
{
	return Item->Cargo ? *Item->Cargo : *GetDefault<UCargoDefinition>();
}

void ACargoSourceActor::ApplyLook()
{
	GetLook().ApplyTo(*CargoMesh);
	// ApplyTo scales the component to the cargo's size; here each instance carries its own size.
	CargoMesh->SetRelativeScale3D(FVector::OneVector);
	CargoMesh->SetCullDistances(0, FMath::RoundToInt(MaxDrawDistanceCm));
}

FFloatingCargo ACargoSourceActor::MakeCargo(const FFieldCargo& Generated) const
{
	FFloatingCargo Cargo;
	Cargo.Orbit = Generated.Orbit;
	Cargo.Spin = Generated.Spin;
	Cargo.Location = Generated.Orbit.GetPoint();
	Cargo.FullMeshScale = GetLook().GetMeshScale(Item->CargoScale * Generated.Scale);
	return Cargo;
}

void ACargoSourceActor::GatherCargo(TArray<const FFloatingCargo*>& OutCargo) const
{
	for (const FCargoSlot& Slot : Slots)
	{
		if (!Slot.Cargo.bTaken)
		{
			OutCargo.Add(&Slot.Cargo);
		}
	}
}

FTransform ACargoSourceActor::GetCargoTransform(const int32 Index) const
{
	FTransform Transform;
	CargoMesh->GetInstanceTransform(Index, Transform, true);
	return Transform;
}

const FCargoOrbit& ACargoSourceActor::GetCargoOrbit(const int32 Index) const
{
	TArray<const FFloatingCargo*> Live;
	GatherCargo(Live);
	return Live[Index]->Orbit;
}

const FCargoSpin& ACargoSourceActor::GetCargoSpin(const int32 Index) const
{
	TArray<const FFloatingCargo*> Live;
	GatherCargo(Live);
	return Live[Index]->Spin;
}

void ACargoSourceActor::TakeCargoInSphere(const FVector& Centre, const double RadiusCm, TFunctionRef<bool(const FCargoPickup&)> Take)
{
	TArray<const FFloatingCargo*> Live;
	GatherCargo(Live);
	bool bTookAny = false;
	for (const FFloatingCargo* One : Live)
	{
		if (FVector::Dist(One->Location, Centre) > RadiusCm + PickupReachCm)
		{
			continue;
		}
		if (!Take(FCargoPickup{ Item->Cargo.Get(), One->GetMeshTransform() }))
		{
			break;
		}
		const_cast<FFloatingCargo*>(One)->bTaken = true;
		bTookAny = true;
	}
	if (bTookAny)
	{
		DrawCargo();
	}
}

void ACargoSourceActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Once play has begun the cargo itself is the picture.
	if (Item && !GetWorld()->HasBegunPlay())
	{
		RefreshPreview();
	}
}

void ACargoSourceActor::BeginPlay()
{
	Super::BeginPlay();

	CargoMesh->SetVisibility(true);
	for (const FFieldCargo& Generated : Item->Generate(Context))
	{
		FCargoSlot& Slot = Slots.AddDefaulted_GetRef();
		Slot.Generated = Generated;
		Slot.Cargo = MakeCargo(Generated);
	}
	DrawCargo();
}

void ACargoSourceActor::AdvanceSlot(FCargoSlot& Slot, const float DeltaSeconds) const
{
	FFloatingCargo& Cargo = Slot.Cargo;
	if (Cargo.bTaken)
	{
		return;
	}
	if (Slot.GrowElapsedS < RespawnGrowS)
	{
		Slot.GrowElapsedS = FMath::Min(Slot.GrowElapsedS + DeltaSeconds, RespawnGrowS);
		Cargo.ScaleAlpha = FMath::SmoothStep(0.f, 1.f, Slot.GrowElapsedS / RespawnGrowS);
	}
	Cargo.Orbit.AngleRad = FMath::Fmod(Cargo.Orbit.AngleRad + Cargo.Orbit.AngularSpeedRadS * DeltaSeconds, UE_TWO_PI);
	Cargo.Location = Cargo.Orbit.GetPoint();
	Cargo.Spin.Advance(DeltaSeconds);
}

void ACargoSourceActor::RefillSlots(const float DeltaSeconds)
{
	const TOptional<float> DelayS = GetRespawnDelayS();
	for (FCargoSlot& Slot : Slots)
	{
		if (!Slot.Cargo.bTaken)
		{
			continue;
		}
		if (DelayS && Slot.EmptyS >= *DelayS)
		{
			RefillSlot(Slot);
		}
		else
		{
			Slot.EmptyS += DeltaSeconds;
		}
	}
}

void ACargoSourceActor::RefillSlot(FCargoSlot& Slot)
{
	FFieldCargo Replacement = Slot.Generated;
	FCargoOrbit& Orbit = Replacement.Orbit;
	Orbit.AngleRad = FMath::Fmod(Orbit.AngleRad + Orbit.AngularSpeedRadS * ElapsedS, UE_TWO_PI);
	Slot.Cargo = MakeCargo(Replacement);
	Slot.Cargo.ScaleAlpha = 0.f;
	Slot.GrowElapsedS = 0.f;
	Slot.EmptyS = 0.f;
}

void ACargoSourceActor::StepCargo(const float DeltaSeconds)
{
	for (FCargoSlot& Slot : Slots)
	{
		AdvanceSlot(Slot, DeltaSeconds);
	}
	RefillSlots(DeltaSeconds);
}

void ACargoSourceActor::DrawCargo()
{
	TArray<const FFloatingCargo*> Live;
	GatherCargo(Live);
	LiveCount = Live.Num();

	TArray<FTransform> CargoTransforms;
	FVector LocationSum = FVector::ZeroVector;
	for (const FFloatingCargo* One : Live)
	{
		CargoTransforms.Add(One->GetMeshTransform());
		LocationSum += CargoTransforms.Last().GetLocation();
	}
	CargoInstances::Draw(*CargoMesh, CargoTransforms);
	if (!CargoTransforms.IsEmpty())
	{
		// The instances are in world space and the mesh sits at the origin, so the stars are weighed at their centre.
		CargoSunLight::ApplySun(*CargoMesh, LocationSum / CargoTransforms.Num());
	}
}

void ACargoSourceActor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasActorBegunPlay())
	{
		return;
	}
	ElapsedS += DeltaSeconds;
	StepCargo(DeltaSeconds);
	DrawCargo();
	if (CargoSourceActorPrivate::CVarShowOrbits.GetValueOnGameThread() != 0)
	{
		DrawLiveOrbits();
	}
}

TOptional<float> ACargoScatterActor::GetRespawnDelayS() const
{
	return CastChecked<UScatterCargoSource>(GetItem())->RespawnDelayS;
}

TOptional<float> ACargoRingActor::GetRespawnDelayS() const
{
	return CastChecked<URingCargoSource>(GetItem())->RespawnDelayS;
}

void ACargoThrustActor::BeginPlay()
{
	Super::BeginPlay();
	Random.Initialize(GetContext().Seed);
}

void ACargoThrustActor::GatherCargo(TArray<const FFloatingCargo*>& OutCargo) const
{
	for (const FEmitterRun* Run : {&JetRun, &ExplosionRun})
	{
		for (const FParticle& Particle : Run->Particles)
		{
			if (!Particle.Cargo.bTaken)
			{
				OutCargo.Add(&Particle.Cargo);
			}
		}
	}
}

bool ACargoThrustActor::AdvanceParticle(FParticle& Particle, const FCargoThrustEmitter& Emitter, const double DeltaS) const
{
	if (Particle.Cargo.bTaken || Particle.AgeS + DeltaS >= Particle.LifetimeS)
	{
		return false;
	}
	Particle.DistanceCm += Emitter.GetStepDistanceCm(Particle.BaseSpeedCmS, Particle.AgeS, Particle.LifetimeS, DeltaS);
	Particle.AgeS += DeltaS;
	Particle.Cargo.Location = GetContext().GetCentreNow() + Particle.Direction * Particle.DistanceCm;
	Particle.Cargo.ScaleAlpha = Emitter.GetScaleAlpha(Particle.AgeS, Particle.LifetimeS);
	return true;
}

void ACargoThrustActor::Emit(FEmitterRun& Run, const FCargoThrustEmitter& Emitter, const FVector& ConeAxis, const double AgeS)
{
	const UCargoSource& Source = *GetItem();
	FParticle Particle;
	Particle.Direction = UThrustCargoSource::RollConeDirection(Random, ConeAxis, Emitter.ConeHalfAngleDeg);
	Particle.BaseSpeedCmS = Random.FRandRange(Emitter.SpeedRangeCmS.Min, Emitter.SpeedRangeCmS.Max);
	Particle.LifetimeS = FMath::Max<double>(Random.FRandRange(Emitter.LifetimeSRange.Min, Emitter.LifetimeSRange.Max), UE_KINDA_SMALL_NUMBER);
	const float Scale = FMath::Lerp(Source.ScaleRange.Min, Source.ScaleRange.Max, Random.FRand());
	Particle.Cargo.Spin = Source.RollSpin(Random);
	if (AgeS >= Particle.LifetimeS)
	{
		return;
	}

	Particle.Cargo.FullMeshScale = GetLook().GetMeshScale(Source.CargoScale * Scale);
	AdvanceParticle(Particle, Emitter, AgeS);
	Run.Particles.Add(Particle);
}

void ACargoThrustActor::RunEmitter(FEmitterRun& Run, const FCargoThrustEmitter& Emitter, const FVector& ConeAxis, const float DeltaSeconds)
{
	Run.Particles.RemoveAll([&](FParticle& Particle)
	{
		if (!AdvanceParticle(Particle, Emitter, DeltaSeconds))
		{
			return true;
		}
		Particle.Cargo.Spin.Advance(DeltaSeconds);
		return false;
	});
	while (Run.NextEmitS <= ClockS)
	{
		const double AgeS = ClockS - Run.NextEmitS;
		Run.NextEmitS += Emitter.EmitIntervalS;
		const int32 Room = Emitter.MaxCount - Run.Particles.Num();
		for (int32 Born = 0; Born < FMath::Min(Emitter.BurstCount, Room); ++Born)
		{
			Emit(Run, Emitter, ConeAxis, AgeS);
		}
	}
}

void ACargoThrustActor::StepCargo(const float DeltaSeconds)
{
	const UThrustCargoSource& Thrust = *CastChecked<UThrustCargoSource>(GetItem());
	ClockS += DeltaSeconds;
	RunEmitter(JetRun, Thrust.Jet, Thrust.GetJetAxis(GetContext()), DeltaSeconds);
	RunEmitter(ExplosionRun, Thrust.Explosion, FVector::UpVector, DeltaSeconds);
}

void ACargoSourceActor::RefreshPreview()
{
	// Editor-only components are stripped from cooked builds.
	if (!CargoMesh || !EditorLines)
	{
		return;
	}
	TArray<FFieldCargo> Generated;
	if (bDrawPreview || bDrawOrbits)
	{
		Generated = Item->Generate(Context);
	}
	DrawPreviewCargo(Generated);
	DrawEditorLines(Generated);
}

void ACargoSourceActor::DrawPreviewCargo(const TArray<FFieldCargo>& Generated)
{
	CargoMesh->SetVisibility(bDrawPreview);
	TArray<FTransform> StartPoints;
	if (bDrawPreview)
	{
		for (const FFieldCargo& One : Generated)
		{
			StartPoints.Add(MakeCargo(One).GetMeshTransform());
		}
	}
	CargoInstances::Draw(*CargoMesh, StartPoints);
}

void ACargoSourceActor::DrawEditorLines(const TArray<FFieldCargo>& Generated)
{
	using namespace CargoSourceActorPrivate;

	// Flush first: BatchedLines accumulates and would otherwise grow on every rebuild.
	EditorLines->Flush();
	if (bDrawRange)
	{
		Item->DrawRange(*EditorLines, Context);
	}
	if (bDrawOrbits)
	{
		for (const FFieldCargo& One : Generated)
		{
			const FCargoOrbit& Orbit = One.Orbit;
			EditorLines->DrawCircle(Orbit.GetCircleCentre(),Orbit.StartAxis, Orbit.TangentAxis, OrbitColour,
				static_cast<float>(Orbit.RadiusCm), OrbitSides, SDPG_World);
		}
	}
	// DrawLine does not recompute bounds, so without this the proxy is culled once the actor is out of view.
	EditorLines->UpdateBounds();
}

void ACargoSourceActor::DrawLiveOrbits() const
{
	for (const FCargoSlot& Slot : Slots)
	{
		if (Slot.Cargo.bTaken)
		{
			continue;
		}
		const FCargoOrbit& Orbit = Slot.Cargo.Orbit;
		DrawDebugCircle(GetWorld(), Orbit.GetCircleCentre(),Orbit.RadiusCm, CargoSourceActorPrivate::OrbitSides,
			CargoSourceActorPrivate::OrbitColour.ToFColor(true), false, -1.f, SDPG_World, 0.f, Orbit.StartAxis,
			Orbit.TangentAxis, false);
	}
}
