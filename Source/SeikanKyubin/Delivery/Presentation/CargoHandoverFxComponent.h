#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Presentation/HandoverMotion.h"
#include "CargoHandoverFxComponent.generated.h"

class APlanet;
class ASKKBShipPawn;
class UCargoHandoverMotionComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USpinHandoverMotion;

/** The user parameters the handover's Niagara systems expose. A name the asset lacks does nothing, so a spec checks them. */
namespace CargoHandoverFxParams
{
	/** Spin effect, float, written every tick: the spin angle in degrees. */
	inline const FName SpinAngleDeg(TEXT("User.SpinAngleDeg"));
	/** Spin effect, float, once: the angle at which the forward swing starts. */
	inline const FName SwingStartDeg(TEXT("User.SwingStartDeg"));
	/** Spin effect, float, once: real seconds from the spin's start to the angle 360. */
	inline const FName SpinEndS(TEXT("User.SpinEndS"));
	/** Spin effect, float, once: real seconds from the spin's start to the angle where the forward swing starts (the wind-up's length). */
	inline const FName SwingStartS(TEXT("User.SwingStartS"));
	/** Spin effect, float, once: the radius, cm, of the circle that the model point farthest from the spin axis draws. */
	inline const FName RingRadiusCm(TEXT("User.RingRadiusCm"));
	/** Spin effect, float, once the cargo has arrived: real seconds from the spin's start to that arrival. */
	inline const FName AccentS(TEXT("User.AccentS"));
	/** Spin effect, float, once, only for a cargo that comes from the surface: real seconds from the spin's start to its planned arrival. */
	inline const FName AccentDueS(TEXT("User.AccentDueS"));
	/** Cargo effects, vector: the outward unit normal of the surface at the effect. */
	inline const FName SurfaceNormal(TEXT("User.SurfaceNormal"));
	/** Cargo effects, float in (0, 1]: an effect nearer the camera than the ship keeps the screen size it has at the ship's distance. */
	inline const FName ViewDistanceScale(TEXT("User.ViewDistanceScale"));
}

/**
 * Plays the Niagara systems of the owner ship's handover motion (USpinHandoverMotion, Effect category) on the motion
 * component's events: the spin effect around the ship from the start of the spin, and one effect where the cargo leaves and
 * one where it arrives. The effects run in real seconds whatever the world's time dilation, and the spin effect follows the
 * spin angle and turns its plane toward the camera. It also lights the ship's hull rim on the cargo's leaving and arrival, for
 * the motion's HullRim values. Changes nothing in the motion.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCargoHandoverFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCargoHandoverFxComponent();

	/** Moves the live effects on to this frame; TickComponent calls it, after the motion component's tick. */
	void Refresh();

	int32 GetLiveEffectCount() const;
	const TArray<TObjectPtr<UNiagaraComponent>>& GetLiveEffects() const { return LiveEffects; }
	/** The effect of the latest spin; null without one or once it is gone. */
	UNiagaraComponent* GetSpinEffect() const { return SpinEffect; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleShipReset();

	/** One hull rim accent: it starts at Strength and falls to 0 over FadeS real seconds. */
	struct FHullRimAccent
	{
		FName Source;
		float Strength = 0.f;
		float FadeS = 0.f;
		float AgeS = 0.f;
		bool bRunning = false;
		/** The frame of the accent shows its full strength: the frame's own time is not counted. */
		bool bAwaitingFirstRefresh = false;
	};

	void HandleSpinStarted(const USpinHandoverMotion& Motion, const HandoverMotion::FSpinPlan& Plan, APlanet* Planet);
	void HandleCargoLeft(const USpinHandoverMotion& Motion, const FVector& WorldLocation, APlanet* Planet);
	void HandleCargoArrived(const USpinHandoverMotion& Motion, const FVector& WorldLocation, APlanet* Planet, const FVector& SurfaceNormal);

	ASKKBShipPawn* GetShip() const;
	/** Built by hand, as UCargoShotVisualComponent does: the library's spawn helpers return null without a renderer. */
	UNiagaraComponent* CreateEffect(UNiagaraSystem& System, USceneComponent* Parent);
	/** Plays a cargo event's system at WorldLocation, on the planet or on the ship. */
	void PlayCargoEffect(UNiagaraSystem* System, bool bOnPlanet, const FVector& WorldLocation, APlanet* Planet, const FVector& SurfaceNormal);
	/** Writes the spin angle to the latest spin effect and turns its plane toward the camera. */
	void UpdateSpinEffect();
	void DestroyAllEffects();
	void StartHullRimAccent(FHullRimAccent& Accent, float Strength, float FadeS);
	void AdvanceHullRimAccent(FHullRimAccent& Accent, float DeltaRealS);
	void WriteHullRimAccent(const FHullRimAccent& Accent) const;
	void ClearHullRimAccents();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> LiveEffects;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SpinEffect;

	/** The ring's tilt limit of the latest spin's motion. */
	float RingMinFacing = 0.f;
	/** The latest spin's far side (HandoverMotion::FarSideFromSpinAxis) of the wing tip and the nose, in the control frame at rest. */
	FVector SpinFarSide = FVector::ZeroVector;

	/** The motion of the latest spin and the real time it started, to time the cargo's arrival within it. */
	TWeakObjectPtr<const USpinHandoverMotion> SpinMotion;
	double SpinStartRealS = 0.0;

	TWeakObjectPtr<UCargoHandoverMotionComponent> MotionComponent;

	FHullRimAccent CargoLeftRim { TEXT("HandoverCargoLeft") };
	FHullRimAccent CargoArrivedRim { TEXT("HandoverCargoArrived") };
};
