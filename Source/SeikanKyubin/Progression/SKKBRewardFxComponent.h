#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Progression/SKKBRewardFx.h"
#include "SKKBRewardFxComponent.generated.h"

class APlanet;
class ASKKBShipPawn;
class UCameraComponent;
class UCargoReceiverComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USKKBRewardFxSettings;

/** One running reward effect, from the satisfying shot to the end of the pop. */
USTRUCT()
struct FSKKBRewardFxRun
{
	GENERATED_BODY()

	TWeakObjectPtr<APlanet> Planet;
	FPlanetReward Reward;
	TWeakObjectPtr<ASKKBShipPawn> Ship;
	float ElapsedS = 0.f;
	bool bPlanetOnScreen = true;
	bool bBurstPlayed = false;
	FVector BurstOffset = FVector::ZeroVector;
	SKKBRewardFx::FBurstSphere Burst;
	float LaunchS = 0.f;
	TOptional<SKKBRewardFx::FOrbPath> Orb;
	TOptional<float> ArrivalS;
	bool bShakePlayed = false;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> OrbEffect;
};

/**
 * Plays the unlock and upgrade reward when a planet that holds a reward is satisfied: the planet's burst replaces its
 * surface impulse, an orb flies to the player's ship, the ship collects it and pops. Lives on the game state, next to
 * the progression component that holds the planets' rewards.
 */
UCLASS(ClassGroup = (Progression))
class SEIKANKYUBIN_API USKKBRewardFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBRewardFxComponent();

	void SetSettings(USKKBRewardFxSettings* InSettings) { Settings = InSettings; }
	const USKKBRewardFxSettings* GetSettings() const { return Settings; }

	int32 GetRunCount() const { return Runs.Num(); }
	const TArray<FSKKBRewardFxRun>& GetRuns() const { return Runs; }

	/**
	 * Time left until the helix ends, for the latest run whose reward IsSlotReward accepts: 0 without one, UE_BIG_NUMBER
	 * before its orb arrives, negative after.
	 */
	float GetHudFlashDelayS(TFunctionRef<bool(const FPlanetReward&)> IsSlotReward) const;

	/** Ends every run at once and gives the ship back its model scale and unlit hull. */
	void StopAll();

	void Advance(float DeltaS);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void HandleReceiverSatisfied(const UCargoReceiverComponent& Receiver);
	bool IsInPlayerView(const APlanet& Planet, const FVector& CameraOffset) const;
	void AdvanceRun(FSKKBRewardFxRun& Run);
	void PlayBurst(FSKKBRewardFxRun& Run) const;
	void LaunchOrb(FSKKBRewardFxRun& Run);
	void MoveOrb(FSKKBRewardFxRun& Run);
	void ArriveOrb(FSKKBRewardFxRun& Run) const;
	bool IsRunOver(const FSKKBRewardFxRun& Run) const;
	void ApplyShipLook();
	void ApplyHullGlow(ASKKBShipPawn& Ship, const SKKBRewardFx::FHullGlow& Glow);
	void ClearHullGlow();
	void SetHullGlowData(const SKKBRewardFx::FHullGlow& Glow) const;
	void ApplyPopStretch(ASKKBShipPawn& Ship, float Stretch);
	void ClearPopStretch();
	void ApplyScreenLook();
	void SetScreenParameters(const ASKKBShipPawn& Ship, const SKKBRewardFx::FScreenFx& Fx) const;
	/** Takes the screen material off the camera; the camera's other blendables stay as they were. */
	void ClearScreenLook();
	void BindToShip(ASKKBShipPawn* Ship);

	UFUNCTION()
	void HandleShipReset();

	UNiagaraComponent* SpawnEffect(UNiagaraSystem* System, USceneComponent* Parent, const FVector& WorldLocation) const;

	UPROPERTY(EditDefaultsOnly, Category = "Reward")
	TObjectPtr<USKKBRewardFxSettings> Settings;

	UPROPERTY(Transient)
	TArray<FSKKBRewardFxRun> Runs;

	TArray<TWeakObjectPtr<UPrimitiveComponent>> LitParts;
	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
	TWeakObjectPtr<USceneComponent> StretchedModel;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScreenMaterial;

	/** The camera that holds ScreenMaterial now; unset while the layer is off. */
	TWeakObjectPtr<UCameraComponent> ScreenCamera;
	FVector ModelRestScale = FVector::OneVector;
	FDelegateHandle SatisfiedHandle;
};
