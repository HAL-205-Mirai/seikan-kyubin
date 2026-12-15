#include "Progression/SKKBRewardFxComponent.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Progression/SKKBRewardFxSettings.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"

namespace RewardFxParams
{
	const FName BurstRadius(TEXT("BurstRadius"));
	const FName PlanetRadius(TEXT("PlanetRadius"));
	const FName LightScale(TEXT("LightScale"));
	const FName BurstDirection(TEXT("BurstDirection"));
	const FName ToCamera(TEXT("ToCamera"));
	const FName PlanetOffset(TEXT("PlanetOffset"));
	const FName HeadWidth(TEXT("HeadWidth"));
	const FName HeadToTail(TEXT("HeadToTail"));
	const FName TrailWidth(TEXT("TrailWidth"));
	const FName TrailMinPx(TEXT("TrailMinPx"));
	const FName TrailMaxPx(TEXT("TrailMaxPx"));
	const FName ViewLocation(TEXT("ViewLocation"));
	const FName CmPerPxPerCm(TEXT("CmPerPxPerCm"));
	const FName ViewHeightPx(TEXT("ViewHeightPx"));
	const FName ViewOffset(TEXT("ViewOffset"));
	const FName Arrived(TEXT("Arrived"));
}

/** The parameters the code writes to M_RewardScreen. */
namespace RewardScreenParams
{
	const FName ShipUV(TEXT("ShipUV"));
	const FName Aspect(TEXT("Aspect"));
	const FName Dim(TEXT("Dim"));
	const FName WaveRadius(TEXT("WaveRadius"));
	const FName WaveAmount(TEXT("WaveAmount"));
}

namespace
{
	struct FPlayerView
	{
		FVector Location = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		float HorizontalFovDeg = 90.f;
		float AspectRatio = 16.f / 9.f;
		float HeightPx = 720.f;

		float VerticalFovRad() const { return SKKBRewardFx::VerticalFovRad(HorizontalFovDeg, AspectRatio); }

		/** The size of one pixel, in cm, per cm of distance from the camera. */
		float CmPerPxPerCm() const { return 2.f * FMath::Tan(VerticalFovRad() * 0.5f) / FMath::Max(1.f, HeightPx); }
	};

	/** The first player's camera; unset without one. */
	TOptional<FPlayerView> GetPlayerView(const UWorld& World)
	{
		const APlayerController* Player = World.GetFirstPlayerController();
		const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
		if (!Camera)
		{
			return {};
		}
		FPlayerView View;
		View.Location = Camera->GetCameraLocation();
		View.Rotation = Camera->GetCameraRotation();
		View.HorizontalFovDeg = Camera->GetFOVAngle();
		int32 Width = 0;
		int32 Height = 0;
		Player->GetViewportSize(Width, Height);
		if (Height > 0)
		{
			View.AspectRatio = static_cast<float>(Width) / Height;
			View.HeightPx = Height;
		}
		return View;
	}
}

USKKBRewardFxComponent::USKKBRewardFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void USKKBRewardFxComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UCargoReceiverSubsystem* Receivers = GetWorld()->GetSubsystem<UCargoReceiverSubsystem>())
	{
		SatisfiedHandle = Receivers->OnAnyReceiverSatisfied.AddUObject(this, &USKKBRewardFxComponent::HandleReceiverSatisfied);
	}
}

void USKKBRewardFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UCargoReceiverSubsystem* Receivers = GetWorld() ? GetWorld()->GetSubsystem<UCargoReceiverSubsystem>() : nullptr)
	{
		Receivers->OnAnyReceiverSatisfied.Remove(SatisfiedHandle);
	}
	StopAll();
	BindToShip(nullptr);
	Super::EndPlay(EndPlayReason);
}

void USKKBRewardFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Advance(DeltaTime);
}

void USKKBRewardFxComponent::HandleReceiverSatisfied(const UCargoReceiverComponent& Receiver)
{
	APlanet* Planet = Cast<APlanet>(Receiver.GetOwner());
	const USKKBProgressionComponent* Progression = GetOwner()->FindComponentByClass<USKKBProgressionComponent>();
	const FPlanetReward Reward = Progression && Planet ? Progression->GetPlanetReward(Planet) : FPlanetReward();
	if (!Settings || Reward.Content == EPlanetRewardContent::None)
	{
		return;
	}
	// The receiver played the impulse a moment ago, in the same frame: the burst takes its place.
	Planet->StopImpulse();

	FSKKBRewardFxRun& Run = Runs.AddDefaulted_GetRef();
	Run.Planet = Planet;
	Run.Reward = Reward;
	ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	Run.Ship = Ship;
	// Judged where the camera will be at the launch: a fast ship can carry the planet out of view before the orb leaves.
	const FVector CameraTravelUntilLaunch = Ship ? Ship->GetFlightVelocity() * Settings->Orb.LaunchDelayS : FVector::ZeroVector;
	Run.bPlanetOnScreen = IsInPlayerView(*Planet, CameraTravelUntilLaunch);
	Run.LaunchS = Run.bPlanetOnScreen ? Settings->Orb.LaunchDelayS : 0.f;
	BindToShip(Ship);
	if (!Run.bPlanetOnScreen && Ship)
	{
		if (UNiagaraComponent* Cue = SpawnEffect(Settings->CueSystem, Ship->GetVisualRoot(), Ship->GetActorLocation()))
		{
			Cue->Activate(true);
		}
	}
	SetComponentTickEnabled(true);
	AdvanceRun(Run);
}

bool USKKBRewardFxComponent::IsInPlayerView(const APlanet& Planet, const FVector& CameraOffset) const
{
	const TOptional<FPlayerView> View = GetPlayerView(*GetWorld());
	return !View || SKKBRewardFx::IsSphereInView(Planet.GetActorLocation(), Planet.GetBodyRadiusCm(), View->Location + CameraOffset,
		View->Rotation, View->HorizontalFovDeg, View->AspectRatio);
}

void USKKBRewardFxComponent::Advance(const float DeltaS)
{
	for (FSKKBRewardFxRun& Run : Runs)
	{
		Run.ElapsedS += DeltaS;
		AdvanceRun(Run);
	}
	Runs.RemoveAll([this](const FSKKBRewardFxRun& Run)
	{
		if (!IsRunOver(Run))
		{
			return false;
		}
		if (UNiagaraComponent* Orb = Run.OrbEffect)
		{
			Orb->DestroyComponent();
		}
		return true;
	});
	ApplyShipLook();
	ApplyScreenLook();
	if (Runs.IsEmpty())
	{
		SetComponentTickEnabled(false);
	}
}

void USKKBRewardFxComponent::AdvanceRun(FSKKBRewardFxRun& Run)
{
	if (!Run.bBurstPlayed && Run.ElapsedS >= Settings->Burst.DelayS)
	{
		PlayBurst(Run);
	}
	if (!Run.Orb && !Run.ArrivalS && Run.ElapsedS >= Run.LaunchS)
	{
		LaunchOrb(Run);
	}
	if (Run.Orb && !Run.ArrivalS)
	{
		MoveOrb(Run);
	}
	if (Run.ArrivalS && !Run.bShakePlayed && Run.ElapsedS >= *Run.ArrivalS + Settings->Ship.PopDelayS)
	{
		Run.bShakePlayed = true;
		APlayerController* Player = GetWorld()->GetFirstPlayerController();
		if (Player && Settings->PopShake)
		{
			Player->ClientStartCameraShake(Settings->PopShake, Settings->Ship.ShakeScale);
		}
	}
}

void USKKBRewardFxComponent::PlayBurst(FSKKBRewardFxRun& Run) const
{
	Run.bBurstPlayed = true;
	const APlanet* Planet = Run.Planet.Get();
	if (!Planet)
	{
		return;
	}
	const FVector PlanetCentre = Planet->GetActorLocation();
	const FVector ShipLocation = Run.Ship.IsValid() ? Run.Ship->GetActorLocation() : PlanetCentre + FVector::UpVector;
	// Without a camera the burst is the whole planet.
	const FPlayerView View = GetPlayerView(*GetWorld()).Get(FPlayerView{ PlanetCentre + FVector(1.e9, 0.0, 0.0) });
	const FVector CameraLocation = View.Location;
	Run.Burst = SKKBRewardFx::MakeBurstSphere(PlanetCentre, Planet->GetBodyRadiusCm(), ShipLocation, CameraLocation,
		View.VerticalFovRad(), Settings->Burst);
	Run.BurstOffset = Run.Burst.Centre - PlanetCentre;

	if (UNiagaraComponent* Effect = SpawnEffect(Settings->BurstSystem, Planet->GetRootComponent(), Run.Burst.Centre))
	{
		// Follows the planet's position only: the burst's directions are world directions, and its sizes are in cm.
		Effect->SetUsingAbsoluteRotation(true);
		Effect->SetUsingAbsoluteScale(true);
		Effect->SetWorldRotation(FRotator::ZeroRotator);
		Effect->SetWorldScale3D(FVector::OneVector);
		Effect->SetVariableVec3(RewardFxParams::ToCamera, (CameraLocation - Run.Burst.Centre).GetSafeNormal());
		Effect->SetVariableVec3(RewardFxParams::PlanetOffset, -Run.BurstOffset);
		Effect->SetVariableFloat(RewardFxParams::BurstRadius, Run.Burst.RadiusCm);
		Effect->SetVariableFloat(RewardFxParams::PlanetRadius, Planet->GetBodyRadiusCm());
		Effect->SetVariableFloat(RewardFxParams::LightScale, Run.Burst.LightScale);
		Effect->SetVariableVec3(RewardFxParams::BurstDirection, (ShipLocation - PlanetCentre).GetSafeNormal());
		Effect->Activate(true);
	}
}

void USKKBRewardFxComponent::LaunchOrb(FSKKBRewardFxRun& Run)
{
	const APlanet* Planet = Run.Planet.Get();
	const ASKKBShipPawn* Ship = Run.Ship.Get();
	if (!Planet || !Ship)
	{
		return;
	}
	Run.Orb = SKKBRewardFx::MakeOrbPath(Planet->GetActorLocation(), Planet->GetBodyRadiusCm(), Ship->GetActorLocation(), Settings->Orb);
	Run.OrbEffect = SpawnEffect(Settings->OrbSystem, nullptr, Run.Orb->Start);
	if (Run.OrbEffect)
	{
		Run.OrbEffect->Activate(true);
	}
}

void USKKBRewardFxComponent::MoveOrb(FSKKBRewardFxRun& Run)
{
	const ASKKBShipPawn* Ship = Run.Ship.Get();
	if (!Ship)
	{
		Run.ArrivalS = Run.ElapsedS;
		return;
	}
	const float FlightAlpha = FMath::Clamp((Run.ElapsedS - Run.LaunchS) / Run.Orb->FlightS, 0.f, 1.f);
	const FSKKBRewardOrbSettings& Orb = Settings->Orb;
	const FVector Location = SKKBRewardFx::OrbLocation(*Run.Orb, FlightAlpha, Ship->GetActorLocation(), Ship->GetActorForwardVector(), Orb);
	if (UNiagaraComponent* Effect = Run.OrbEffect)
	{
		Effect->SetWorldLocation(Location);
		const float TailAlpha = FMath::Max(0.f, FlightAlpha - Orb.StreakS / Run.Orb->FlightS);
		const FVector Tail = SKKBRewardFx::OrbLocation(*Run.Orb, TailAlpha, Ship->GetActorLocation(), Ship->GetActorForwardVector(), Orb);
		Effect->SetVariableVec3(RewardFxParams::HeadToTail, Tail - Location);
		if (const TOptional<FPlayerView> View = GetPlayerView(*GetWorld()))
		{
			const float DistanceCm = FVector::Dist(View->Location, Location);
			const float HeadWidthCm = SKKBRewardFx::WidthWithinPixels(Orb.HeadWidthCm, Orb.HeadMinPx, Orb.HeadMaxPx, DistanceCm,
				View->VerticalFovRad(), View->HeightPx);
			Effect->SetVariableFloat(RewardFxParams::HeadWidth, HeadWidthCm * SKKBRewardFx::OrbShrink(FlightAlpha, Orb));
			// NS_RewardOrb clamps each ribbon point by its own distance to the camera.
			Effect->SetVariableFloat(RewardFxParams::TrailWidth, Orb.HeadWidthCm * Orb.TrailWidthScale);
			Effect->SetVariableFloat(RewardFxParams::TrailMinPx, Orb.TrailMinPx);
			Effect->SetVariableFloat(RewardFxParams::TrailMaxPx, Orb.TrailMaxPx);
			Effect->SetVariableVec3(RewardFxParams::ViewLocation, View->Location);
			Effect->SetVariableFloat(RewardFxParams::CmPerPxPerCm, View->CmPerPxPerCm());
		}
	}
	if (FlightAlpha >= 1.f)
	{
		Run.ArrivalS = Run.LaunchS + Run.Orb->FlightS;
		ArriveOrb(Run);
	}
}

void USKKBRewardFxComponent::ArriveOrb(FSKKBRewardFxRun& Run) const
{
	if (UNiagaraComponent* Orb = Run.OrbEffect)
	{
		// The head goes at once; the ribbon trail finishes on its own.
		Orb->SetVariableFloat(RewardFxParams::Arrived, 1.f);
		Orb->SetAutoDestroy(true);
		Orb->Deactivate();
	}
	Run.OrbEffect = nullptr;
	if (ASKKBShipPawn* Ship = Run.Ship.Get())
	{
		if (UNiagaraComponent* Effect = SpawnEffect(Settings->ShipSystem, Ship->GetVisualRoot(), Ship->GetActorLocation()))
		{
			if (const TOptional<FPlayerView> View = GetPlayerView(*GetWorld()))
			{
				// In the effect's own frame, so the sparkles keep facing the chase camera while the ship flies and turns.
				const FTransform& EffectTransform = Effect->GetComponentTransform();
				Effect->SetVariableVec3(RewardFxParams::ViewOffset,
					EffectTransform.InverseTransformVectorNoScale(View->Location - EffectTransform.GetLocation()));
				Effect->SetVariableFloat(RewardFxParams::CmPerPxPerCm, View->CmPerPxPerCm());
				Effect->SetVariableFloat(RewardFxParams::ViewHeightPx, View->HeightPx);
			}
			Effect->Activate(true);
		}
	}
}

float USKKBRewardFxComponent::GetHudFlashDelayS(TFunctionRef<bool(const FPlanetReward&)> IsSlotReward) const
{
	const int32 LatestIndex = Runs.FindLastByPredicate([&IsSlotReward](const FSKKBRewardFxRun& Run) { return IsSlotReward(Run.Reward); });
	if (LatestIndex == INDEX_NONE)
	{
		return 0.f;
	}
	const FSKKBRewardFxRun* Latest = &Runs[LatestIndex];
	// A run without its ship or planet is removed on the next advance; until then it is one that has not arrived.
	if (!Latest->ArrivalS || !Latest->Ship.IsValid() || !Latest->Planet.IsValid())
	{
		return UE_BIG_NUMBER;
	}
	return SKKBRewardFx::HelixEndS(*Latest->ArrivalS, Settings->Ship) - Latest->ElapsedS;
}

bool USKKBRewardFxComponent::IsRunOver(const FSKKBRewardFxRun& Run) const
{
	if (!Run.Ship.IsValid() || !Run.Planet.IsValid())
	{
		return Run.bBurstPlayed && Run.ElapsedS >= Run.LaunchS;
	}
	if (!Run.ArrivalS)
	{
		return false;
	}
	const float ScreenEndS = *Run.ArrivalS + Settings->Ship.PopDelayS + SKKBRewardFx::ScreenEndAfterPopS(Settings->Screen);
	const float HelixEndS = SKKBRewardFx::HelixEndS(*Run.ArrivalS, Settings->Ship);
	return Run.ElapsedS >= FMath::Max3(SKKBRewardFx::ShipEndS(*Run.ArrivalS, Settings->Ship), ScreenEndS, HelixEndS);
}

void USKKBRewardFxComponent::ApplyShipLook()
{
	ASKKBShipPawn* Ship = BoundShip.Get();
	SKKBRewardFx::FHullGlow Glow;
	float Stretch = 1.f;
	for (const FSKKBRewardFxRun& Run : Runs)
	{
		if (Run.Ship.Get() != Ship)
		{
			continue;
		}
		const SKKBRewardFx::FHullGlow RunGlow = SKKBRewardFx::HullGlowAt(Run.ElapsedS, Run.ArrivalS, !Run.bPlanetOnScreen, Settings->Ship);
		Glow.Rim = FMath::Max(Glow.Rim, RunGlow.Rim);
		Glow.Flash = FMath::Max(Glow.Flash, RunGlow.Flash);
		if (Run.ArrivalS)
		{
			// Two pops at once: the later run's wins.
			const float RunStretch = SKKBRewardFx::PopStretchAt(Run.ElapsedS - *Run.ArrivalS - Settings->Ship.PopDelayS, Settings->Ship);
			Stretch = RunStretch != 1.f ? RunStretch : Stretch;
		}
	}
	if (Ship && (Glow.Rim > 0.f || Glow.Flash > 0.f))
	{
		ApplyHullGlow(*Ship, Glow);
	}
	else
	{
		ClearHullGlow();
	}
	if (Ship && Stretch != 1.f)
	{
		ApplyPopStretch(*Ship, Stretch);
	}
	else
	{
		ClearPopStretch();
	}
}

void USKKBRewardFxComponent::ApplyHullGlow(ASKKBShipPawn& Ship, const SKKBRewardFx::FHullGlow& Glow)
{
	if (LitParts.IsEmpty())
	{
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
		{
			if (UStaticMeshComponent* Part = Ship.GetPartComponent(static_cast<ESKKBShipPart>(Index)))
			{
				LitParts.Add(Part);
			}
		}
	}
	SetHullGlowData(Glow);
}

void USKKBRewardFxComponent::ClearHullGlow()
{
	SetHullGlowData({});
	LitParts.Reset();
}

void USKKBRewardFxComponent::SetHullGlowData(const SKKBRewardFx::FHullGlow& Glow) const
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& WeakPart : LitParts)
	{
		if (UPrimitiveComponent* Part = WeakPart.Get())
		{
			Part->SetCustomPrimitiveDataFloat(SKKBRewardFx::HullRimDataIndex, Glow.Rim);
			Part->SetCustomPrimitiveDataFloat(SKKBRewardFx::HullFlashDataIndex, Glow.Flash);
		}
	}
}

void USKKBRewardFxComponent::ApplyPopStretch(ASKKBShipPawn& Ship, const float Stretch)
{
	USceneComponent* Model = Ship.GetShipModel();
	if (!Model)
	{
		return;
	}
	if (StretchedModel.Get() != Model)
	{
		ClearPopStretch();
		StretchedModel = Model;
		ModelRestScale = Model->GetRelativeScale3D();
	}
	const float Squash = 1.f / FMath::Sqrt(Stretch);
	Model->SetRelativeScale3D(ModelRestScale * FVector(Squash, Squash, Stretch));
}

void USKKBRewardFxComponent::ClearPopStretch()
{
	if (USceneComponent* Model = StretchedModel.Get())
	{
		Model->SetRelativeScale3D(ModelRestScale);
	}
	StretchedModel.Reset();
}

void USKKBRewardFxComponent::ApplyScreenLook()
{
	ASKKBShipPawn* Ship = BoundShip.Get();
	SKKBRewardFx::FScreenFx Fx;
	for (const FSKKBRewardFxRun& Run : Runs)
	{
		if (Run.Ship.Get() != Ship || !Run.ArrivalS)
		{
			continue;
		}
		const SKKBRewardFx::FScreenFx RunFx =
			SKKBRewardFx::ScreenFxAt(Run.ElapsedS - *Run.ArrivalS - Settings->Ship.PopDelayS, Settings->Screen);
		Fx.Dim = FMath::Max(Fx.Dim, RunFx.Dim);
		if (RunFx.WaveAmount > 0.f)
		{
			// Two waves at once: the later run's wins.
			Fx.WaveRadius = RunFx.WaveRadius;
			Fx.WaveAmount = RunFx.WaveAmount;
		}
	}
	UCameraComponent* Camera = Ship ? Ship->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera || !Settings->Screen.Material || !Fx.IsActive())
	{
		ClearScreenLook();
		return;
	}
	if (ScreenCamera.Get() != Camera)
	{
		ClearScreenLook();
		if (!ScreenMaterial || ScreenMaterial->Parent != Settings->Screen.Material)
		{
			ScreenMaterial = UMaterialInstanceDynamic::Create(Settings->Screen.Material, this);
		}
		Camera->PostProcessSettings.AddBlendable(ScreenMaterial, 1.f);
		ScreenCamera = Camera;
	}
	SetScreenParameters(*Ship, Fx);
}

void USKKBRewardFxComponent::SetScreenParameters(const ASKKBShipPawn& Ship, const SKKBRewardFx::FScreenFx& Fx) const
{
	FVector2D ShipUV(0.5, 0.5);
	float Aspect = 16.f / 9.f;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	int32 Width = 0;
	int32 Height = 0;
	if (Player)
	{
		Player->GetViewportSize(Width, Height);
	}
	FVector2D ShipPx;
	if (Height > 0 && Player->ProjectWorldLocationToScreen(Ship.GetActorLocation(), ShipPx))
	{
		ShipUV = ShipPx / FVector2D(Width, Height);
		Aspect = static_cast<float>(Width) / Height;
	}
	ScreenMaterial->SetVectorParameterValue(RewardScreenParams::ShipUV, FLinearColor(ShipUV.X, ShipUV.Y, 0.f, 0.f));
	ScreenMaterial->SetScalarParameterValue(RewardScreenParams::Aspect, Aspect);
	ScreenMaterial->SetScalarParameterValue(RewardScreenParams::Dim, Fx.Dim);
	ScreenMaterial->SetScalarParameterValue(RewardScreenParams::WaveRadius, Fx.WaveRadius);
	ScreenMaterial->SetScalarParameterValue(RewardScreenParams::WaveAmount, Fx.WaveAmount);
}

void USKKBRewardFxComponent::ClearScreenLook()
{
	if (UCameraComponent* Camera = ScreenCamera.Get())
	{
		Camera->PostProcessSettings.RemoveBlendable(ScreenMaterial);
	}
	ScreenCamera.Reset();
}

void USKKBRewardFxComponent::StopAll()
{
	for (const FSKKBRewardFxRun& Run : Runs)
	{
		if (UNiagaraComponent* Orb = Run.OrbEffect)
		{
			Orb->DestroyComponent();
		}
	}
	Runs.Reset();
	ClearHullGlow();
	ClearPopStretch();
	ClearScreenLook();
	SetComponentTickEnabled(false);
}

void USKKBRewardFxComponent::BindToShip(ASKKBShipPawn* Ship)
{
	if (Ship == BoundShip.Get())
	{
		return;
	}
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &USKKBRewardFxComponent::HandleShipReset);
	}
	ClearHullGlow();
	ClearPopStretch();
	ClearScreenLook();
	BoundShip = Ship;
	if (Ship)
	{
		Ship->OnReset.AddDynamic(this, &USKKBRewardFxComponent::HandleShipReset);
	}
}

void USKKBRewardFxComponent::HandleShipReset()
{
	StopAll();
}

UNiagaraComponent* USKKBRewardFxComponent::SpawnEffect(UNiagaraSystem* System, USceneComponent* Parent, const FVector& WorldLocation) const
{
	if (!System)
	{
		return nullptr;
	}
	// Built by hand, as UCargoShotVisualComponent does: the library's spawn helpers return null without a renderer.
	UNiagaraComponent* Effect = NewObject<UNiagaraComponent>(GetOwner());
	Effect->SetAutoActivate(false);
	Effect->SetAsset(System);
	Effect->SetAutoDestroy(Parent != nullptr);
	if (Parent)
	{
		Effect->SetupAttachment(Parent);
	}
	Effect->RegisterComponent();
	Effect->SetWorldLocation(WorldLocation);
	return Effect;
}
