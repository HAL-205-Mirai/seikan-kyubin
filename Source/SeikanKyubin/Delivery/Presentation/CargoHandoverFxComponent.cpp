#include "Delivery/Presentation/CargoHandoverFxComponent.h"

#include "Algo/Count.h"
#include "Camera/PlayerCameraManager.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Engine/World.h"
#include "FlightCoreMath.h"
#include "GameFramework/PlayerController.h"
#include "Math/RotationMatrix.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"

namespace
{
	/** The first player's camera location; unset without one. */
	TOptional<FVector> GetPlayerCameraLocation(const UWorld& World)
	{
		const APlayerController* Player = World.GetFirstPlayerController();
		const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
		if (!Camera)
		{
			return {};
		}
		return Camera->GetCameraLocation();
	}

	/**
	 * The custom time dilation that turns this frame's dilated delta back into real seconds. Read from the frame's own two
	 * deltas: the world's dilation setting is already the next frame's while the dilation ramps in or out.
	 */
	float RealTimeDilation(const UWorld& World)
	{
		const float FrameDeltaS = World.GetDeltaSeconds();
		const float FrameRealDeltaS = World.DeltaRealTimeSeconds;
		return FrameDeltaS > UE_KINDA_SMALL_NUMBER && FrameRealDeltaS > UE_KINDA_SMALL_NUMBER ? FrameRealDeltaS / FrameDeltaS : 1.f;
	}

	void PlayEffect(UNiagaraComponent& Effect)
	{
		Effect.Activate(true);
		// Set after the activation: where nothing renders (-nullrhi) the activation destroys an auto-destroy component at once.
		Effect.SetAutoDestroy(true);
	}

	/** An effect nearer the camera than the ship gets a share below 1; 1 without a camera. */
	float ViewDistanceShare(const UWorld& World, const FVector& ShipLocation, const FVector& EffectLocation)
	{
		const TOptional<FVector> Camera = GetPlayerCameraLocation(World);
		const double ShipDistance = Camera ? FVector::Dist(*Camera, ShipLocation) : 0.0;
		if (ShipDistance <= UE_KINDA_SMALL_NUMBER)
		{
			return 1.f;
		}
		return static_cast<float>(FMath::Min(1.0, FVector::Dist(*Camera, EffectLocation) / ShipDistance));
	}
}

UCargoHandoverFxComponent::UCargoHandoverFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UCargoHandoverFxComponent::Refresh()
{
	LiveEffects.RemoveAll([](const TObjectPtr<UNiagaraComponent>& Effect) { return !IsValid(Effect); });
	if (!IsValid(SpinEffect))
	{
		SpinEffect = nullptr;
	}
	const float Dilation = RealTimeDilation(*GetWorld());
	for (UNiagaraComponent* Effect : LiveEffects)
	{
		Effect->SetCustomTimeDilation(Dilation);
	}
	UpdateSpinEffect();
	AdvanceHullRimAccent(CargoLeftRim, GetWorld()->DeltaRealTimeSeconds);
	AdvanceHullRimAccent(CargoArrivedRim, GetWorld()->DeltaRealTimeSeconds);
	if (LiveEffects.IsEmpty() && !CargoLeftRim.bRunning && !CargoArrivedRim.bRunning)
	{
		SetComponentTickEnabled(false);
	}
}

int32 UCargoHandoverFxComponent::GetLiveEffectCount() const
{
	return Algo::CountIf(LiveEffects, [](const TObjectPtr<UNiagaraComponent>& Effect) { return IsValid(Effect); });
}

void UCargoHandoverFxComponent::BeginPlay()
{
	Super::BeginPlay();

	UCargoHandoverMotionComponent* Motion = GetOwner()->FindComponentByClass<UCargoHandoverMotionComponent>();
	MotionComponent = Motion;
	if (Motion)
	{
		Motion->OnSpinStarted.AddUObject(this, &UCargoHandoverFxComponent::HandleSpinStarted);
		Motion->OnCargoLeft.AddUObject(this, &UCargoHandoverFxComponent::HandleCargoLeft);
		Motion->OnCargoArrived.AddUObject(this, &UCargoHandoverFxComponent::HandleCargoArrived);
		Motion->OnCancelled.AddUObject(this, &UCargoHandoverFxComponent::DestroyAllEffects);
		AddTickPrerequisiteComponent(Motion);
	}
	if (ASKKBShipPawn* Ship = GetShip())
	{
		Ship->OnReset.AddDynamic(this, &UCargoHandoverFxComponent::HandleShipReset);
	}
}

void UCargoHandoverFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCargoHandoverMotionComponent* Motion = MotionComponent.Get())
	{
		Motion->OnSpinStarted.RemoveAll(this);
		Motion->OnCargoLeft.RemoveAll(this);
		Motion->OnCargoArrived.RemoveAll(this);
		Motion->OnCancelled.RemoveAll(this);
		RemoveTickPrerequisiteComponent(Motion);
	}
	if (ASKKBShipPawn* Ship = GetShip())
	{
		Ship->OnReset.RemoveDynamic(this, &UCargoHandoverFxComponent::HandleShipReset);
	}
	DestroyAllEffects();
	Super::EndPlay(EndPlayReason);
}

void UCargoHandoverFxComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Refresh();
}

void UCargoHandoverFxComponent::HandleShipReset()
{
	DestroyAllEffects();
}

void UCargoHandoverFxComponent::HandleSpinStarted(const USpinHandoverMotion& Motion, const HandoverMotion::FSpinPlan& Plan, APlanet*)
{
	if (!Motion.SpinEffect)
	{
		return;
	}
	const ASKKBShipPawn* Ship = GetShip();
	USceneComponent* VisualRoot = Ship->GetVisualRoot();
	const FQuat MeshFromControl = FlightCoreMath::MeshFromControl(Ship->GetBodyParams());
	const FVector PortTip = (VisualRoot->GetComponentQuat() * MeshFromControl).UnrotateVector(
		Ship->GetAttachPointTransform(ESKKBAttachPoint::WingTipLeft).GetLocation() - VisualRoot->GetComponentLocation());
	const FBox ModelBox = Ship->GetModelBox();
	const FVector NoseDirection = MeshFromControl.RotateVector(FVector::ForwardVector);
	const double NoseCm = ModelBox.IsValid ? FVector::DotProduct(NoseDirection, ModelBox.GetCenter()) + FVector::DotProduct(NoseDirection.GetAbs(), ModelBox.GetExtent()) : 0.0;
	SpinFarSide = HandoverMotion::FarSideFromSpinAxis(Plan.Axis, { PortTip, FVector::ForwardVector * NoseCm });

	UNiagaraComponent* Effect = CreateEffect(*Motion.SpinEffect, VisualRoot);
	// Without a far side the ring keeps the radius its system has.
	if (!SpinFarSide.IsNearlyZero())
	{
		Effect->SetVariableFloat(CargoHandoverFxParams::RingRadiusCm, static_cast<float>(SpinFarSide.Size()));
	}
	Effect->SetVariableFloat(CargoHandoverFxParams::SwingStartDeg, HandoverMotion::SwingStartAngleDeg(Motion));
	Effect->SetVariableFloat(CargoHandoverFxParams::SpinEndS, HandoverMotion::SpinTimeAtAngleS(Motion, 360.f));
	Effect->SetVariableFloat(CargoHandoverFxParams::SwingStartS, HandoverMotion::SpinTimeAtAngleS(Motion, HandoverMotion::SwingStartAngleDeg(Motion)));
	if (Motion.CargoTravel == ECargoTravel::FromSurface)
	{
		Effect->SetVariableFloat(CargoHandoverFxParams::AccentDueS, HandoverMotion::CargoTravelStartS(Motion, Plan) + Motion.CargoTravelDurationS);
	}
	SpinEffect = Effect;
	SpinMotion = &Motion;
	SpinStartRealS = GetWorld()->GetRealTimeSeconds();
	RingMinFacing = Motion.RingMinFacing;
	UpdateSpinEffect();
	PlayEffect(*Effect);
}

void UCargoHandoverFxComponent::HandleCargoLeft(const USpinHandoverMotion& Motion, const FVector& WorldLocation, APlanet* Planet)
{
	StartHullRimAccent(CargoLeftRim, Motion.HullRimOnCargoLeft, Motion.HullRimFadeS);
	const bool bOnPlanet = Motion.CargoTravel == ECargoTravel::FromSurface;
	PlayCargoEffect(Motion.CargoLeftEffect, bOnPlanet, WorldLocation, Planet, (WorldLocation - Planet->GetActorLocation()).GetSafeNormal());
}

void UCargoHandoverFxComponent::HandleCargoArrived(const USpinHandoverMotion& Motion, const FVector& WorldLocation, APlanet* Planet,
	const FVector& SurfaceNormal)
{
	StartHullRimAccent(CargoArrivedRim, Motion.HullRimOnCargoArrived, Motion.HullRimFadeS);
	const bool bOnPlanet = Motion.CargoTravel == ECargoTravel::ToSurface;
	if (IsValid(SpinEffect) && SpinMotion == &Motion)
	{
		SpinEffect->SetVariableFloat(CargoHandoverFxParams::AccentS, static_cast<float>(GetWorld()->GetRealTimeSeconds() - SpinStartRealS));
	}
	PlayCargoEffect(Motion.CargoArrivedEffect, bOnPlanet, WorldLocation, Planet, SurfaceNormal);
}

ASKKBShipPawn* UCargoHandoverFxComponent::GetShip() const
{
	return Cast<ASKKBShipPawn>(GetOwner());
}

UNiagaraComponent* UCargoHandoverFxComponent::CreateEffect(UNiagaraSystem& System, USceneComponent* Parent)
{
	UNiagaraComponent* Effect = NewObject<UNiagaraComponent>(GetOwner());
	Effect->SetAutoActivate(false);
	Effect->SetAsset(&System);
	Effect->SetForceSolo(true);
	Effect->SetupAttachment(Parent);
	// The effects are sized in cm and turned in world space: they follow the parent's position only.
	Effect->SetUsingAbsoluteRotation(true);
	Effect->SetUsingAbsoluteScale(true);
	Effect->RegisterComponent();
	Effect->SetCustomTimeDilation(RealTimeDilation(*GetWorld()));
	LiveEffects.Add(Effect);
	SetComponentTickEnabled(true);
	return Effect;
}

void UCargoHandoverFxComponent::PlayCargoEffect(UNiagaraSystem* System, bool bOnPlanet, const FVector& WorldLocation, APlanet* Planet,
	const FVector& Normal)
{
	if (!System)
	{
		return;
	}
	const ASKKBShipPawn* Ship = GetShip();
	UNiagaraComponent* Effect = CreateEffect(*System, bOnPlanet ? Planet->GetRootComponent() : Ship->GetVisualRoot());
	Effect->SetWorldLocation(WorldLocation);
	if (bOnPlanet)
	{
		Effect->SetWorldRotation(FRotationMatrix::MakeFromZ(Normal).ToQuat());
	}
	Effect->SetVariableVec3(CargoHandoverFxParams::SurfaceNormal, Normal);
	Effect->SetVariableFloat(CargoHandoverFxParams::ViewDistanceScale, ViewDistanceShare(*GetWorld(), Ship->GetActorLocation(), WorldLocation));
	PlayEffect(*Effect);
}

void UCargoHandoverFxComponent::UpdateSpinEffect()
{
	UNiagaraComponent* Effect = SpinEffect;
	const UCargoHandoverMotionComponent* Motion = MotionComponent.Get();
	const ASKKBShipPawn* Ship = GetShip();
	if (!IsValid(Effect) || !Motion || !Ship)
	{
		return;
	}
	const float SpinAngleDeg = Motion->GetSpinAngleDeg();
	Effect->SetVariableFloat(CargoHandoverFxParams::SpinAngleDeg, SpinAngleDeg);

	const USceneComponent* VisualRoot = Ship->GetVisualRoot();
	const FQuat ControlFrame = FlightCoreMath::ControlToWorld(VisualRoot->GetComponentQuat(), Ship->GetBodyParams());
	const FVector& SpinAxis = Motion->GetSpinPlan().Axis;
	const FVector SpinAxisWorld = ControlFrame.RotateVector(SpinAxis);
	// The model's own turn is taken off, so the ring's zero angle stays where the far side is before the spin.
	const FQuat RestControlFrame = Motion->IsSpinning() ? ControlFrame * FQuat(SpinAxis, -FMath::DegreesToRadians(SpinAngleDeg)) : ControlFrame;
	const FVector ZeroAngleDirection = SpinFarSide.IsNearlyZero() ? RestControlFrame.GetUpVector() : RestControlFrame.RotateVector(SpinFarSide);
	const TOptional<FVector> Camera = GetPlayerCameraLocation(*GetWorld());
	// Without a camera the plane stays as it is.
	const FVector DirectionToViewer = Camera ? (*Camera - VisualRoot->GetComponentLocation()).GetSafeNormal() : SpinAxisWorld;
	Effect->SetWorldRotation(HandoverMotion::RingRotation(SpinAxisWorld, ZeroAngleDirection, DirectionToViewer, RingMinFacing));
}

void UCargoHandoverFxComponent::DestroyAllEffects()
{
	for (UNiagaraComponent* Effect : LiveEffects)
	{
		if (IsValid(Effect))
		{
			Effect->DestroyComponent();
		}
	}
	LiveEffects.Reset();
	SpinEffect = nullptr;
	ClearHullRimAccents();
	SetComponentTickEnabled(false);
}

void UCargoHandoverFxComponent::StartHullRimAccent(FHullRimAccent& Accent, float Strength, float FadeS)
{
	if (Strength <= 0.f)
	{
		return;
	}
	Accent.Strength = Strength;
	Accent.FadeS = FadeS;
	Accent.AgeS = 0.f;
	Accent.bRunning = true;
	Accent.bAwaitingFirstRefresh = true;
	WriteHullRimAccent(Accent);
	SetComponentTickEnabled(true);
}

void UCargoHandoverFxComponent::AdvanceHullRimAccent(FHullRimAccent& Accent, float DeltaRealS)
{
	if (!Accent.bRunning)
	{
		return;
	}
	if (!Accent.bAwaitingFirstRefresh)
	{
		Accent.AgeS += DeltaRealS;
	}
	Accent.bAwaitingFirstRefresh = false;
	Accent.bRunning = Accent.AgeS < Accent.FadeS;
	WriteHullRimAccent(Accent);
}

void UCargoHandoverFxComponent::WriteHullRimAccent(const FHullRimAccent& Accent) const
{
	if (ASKKBShipPawn* Ship = GetShip())
	{
		Ship->SetHullGlow(Accent.Source, { HandoverMotion::HullRimAfterAccent(Accent.Strength, Accent.FadeS, Accent.AgeS), 0.f });
	}
}

void UCargoHandoverFxComponent::ClearHullRimAccents()
{
	for (FHullRimAccent* Accent : { &CargoLeftRim, &CargoArrivedRim })
	{
		Accent->bRunning = false;
		if (ASKKBShipPawn* Ship = GetShip())
		{
			Ship->SetHullGlow(Accent->Source, {});
		}
	}
}
