#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "CargoShotVisualComponent.generated.h"

class UCargoShotComponent;
class UCargoShotMotion;
class UCargoTypeDefinition;
class UDeliveryEventsComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMeshComponent;
struct FCargoShot;
struct FDeliveryFact;

/** The user parameters the cargo shot's Niagara systems expose. A name the asset lacks does nothing, so a spec checks them. */
namespace CargoShotFxParams
{
	/** Launch, trail and impact: linear colour. */
	inline const FName Color(TEXT("User.Color"));
	/** Impact: float, in cm. */
	inline const FName Radius(TEXT("User.Radius"));
	/** Impact: float, in cm. */
	inline const FName StartRadius(TEXT("User.StartRadius"));
	/** Every live effect: the player camera's world location, cm (zero without a view). */
	inline const FName CameraLocation(TEXT("User.CameraLocation"));
	/** Every live effect: cm per pixel per cm of distance at the 1280 px view width (0 without a view). */
	inline const FName PixelScale(TEXT("User.PixelScale"));
	/** Every live effect: real seconds since that effect was created. */
	inline const FName AgeS(TEXT("User.AgeS"));
	/** Capture and contact: the planet's fade by its pixel radius, 0 to 1. */
	inline const FName PlanetFade(TEXT("User.PlanetFade"));
	/** Capture: the planet's body radius, cm. */
	inline const FName BodyRadius(TEXT("User.BodyRadius"));
	/** Capture: the shell's start radius, cm (the planet's capture radius). */
	inline const FName CaptureRadius(TEXT("User.CaptureRadius"));
	/** Capture: the shot's path progress, 0 to 1. */
	inline const FName Progress(TEXT("User.Progress"));
	/** Capture: 0 to 1 over the last real seconds before arrival. */
	inline const FName Closing(TEXT("User.Closing"));
	/** Capture: remaining real seconds until arrival. */
	inline const FName RemainingS(TEXT("User.RemainingS"));
	/** Capture: the lock ring angle, degrees. */
	inline const FName RingAngle(TEXT("User.RingAngle"));
	/** Capture: unit vector from the planet's centre to the side the cargo comes from. */
	inline const FName HitDirection(TEXT("User.HitDirection"));
	/** Capture: real seconds of the fade-in. */
	inline const FName FadeIn(TEXT("User.FadeIn"));
	/** Every live effect: the view distance scale, 1. */
	inline const FName ViewDistanceScale(TEXT("User.ViewDistanceScale"));
}

/** What the component draws for one shot in flight. */
USTRUCT()
struct FCargoShotDrawing
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Trail;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Capture;
	/** Degrees the lock ring has turned since launch. */
	double CaptureRingAngleDeg = 0.0;

	FVector LastDirection = FVector::ForwardVector;

	/** Set when the mesh came from a ship: the path starts at AdoptedLocation and the flight eases out of the ship's motion. */
	bool bAdopted = false;
	FVector AdoptedLocation = FVector::ZeroVector;
	FQuat AdoptedRotation = FQuat::Identity;
	/** The ship's speed at adoption as a share of the flight's average speed, in [0, 1]. */
	double StartSpeedShare = 0.0;
};

/**
 * Draws the cargo in flight: one mesh per shot of the owner's UCargoShotComponent, moved along the CargoShotPath to the
 * planet's location now, shaped by the cargo type's ShotMotion. A mesh a ship hands over with AdoptCargoMesh flies on from
 * where it was on the ship, starting at the ship's speed and rotation; a shot nobody hands a mesh for gets a new mesh at
 * the gate. The motion's launch plays on the ship a mesh is adopted from. The mesh carries the motion's trail, the target
 * planet carries the motion's capture for the whole flight, and the motion's impact plays at the planet when the cargo
 * lands, delivered or not (after the round's end). A shot that is cancelled loses its mesh, releases its trail and
 * destroys its capture, with no impact.
 * Changes nothing in the round.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCargoShotVisualComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCargoShotVisualComponent();

	/** Matches the drawings to the shots now; TickComponent calls it. */
	void Refresh();

	/**
	 * Takes the Mesh of a launched order off the ship as that order's drawing, keeping its world transform and scale,
	 * plays the launch where it was on the ship and attaches the trail to it now. Call it after the order's shot exists,
	 * before the next Refresh.
	 */
	void AdoptCargoMesh(FOrderId OrderId, UStaticMeshComponent* Mesh, const FVector& ShipVelocityCmS);

	int32 GetMeshCount() const { return DrawingByOrder.Num(); }

	/** The mesh drawn for the order; null without a drawing. */
	UStaticMeshComponent* GetMesh(int32 OrderIdValue) const;

	/** The trail on the order's mesh; null without a drawing or a trail effect, or once released. */
	UNiagaraComponent* GetTrail(int32 OrderIdValue) const;

	/** The capture on the order's target planet; null without a drawing, a capture effect or a target planet with a body. */
	UNiagaraComponent* GetCapture(int32 OrderIdValue) const;

	int32 GetLaunchesPlayed() const { return LaunchesPlayed; }
	UNiagaraComponent* GetLastLaunch() const { return LastLaunch; }

	int32 GetImpactsPlayed() const { return ImpactsPlayed; }
	UNiagaraComponent* GetLastImpact() const { return LastImpact; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** One live Niagara effect and the real time it was made, for the per-tick User writes. */
	struct FLiveEffect
	{
		TWeakObjectPtr<UNiagaraComponent> Effect;
		double StartRealS = 0.0;
		float DetailScale = 1.f;
	};

	/**
	 * Makes an effect in real time (solo, with the frame's custom dilation), gives it Color and records it as live.
	 * EffectOwner is the component's outer and so its Niagara Engine.Owner (the planet actor for a capture).
	 * The caller activates it, then sets it to auto destroy: under -nullrhi an activation destroys an auto-destroy
	 * component at once.
	 */
	UNiagaraComponent* MakeEffect(AActor& EffectOwner, UNiagaraSystem& System, USceneComponent* Parent,
		const FLinearColor& Color, float DetailScale = 1.f);

	/** Writes the shared User parameters and the custom dilation to every live effect; drops the dead ones. */
	void WriteLiveEffects();

	UStaticMeshComponent* CreateMesh(const FCargoShot& Shot) const;
	UNiagaraComponent* CreateTrail(const FCargoShot& Shot, UStaticMeshComponent& Mesh);
	UNiagaraComponent* CreateCapture(const FCargoShot& Shot);
	/** Advances the drawing's lock ring over the frame's real seconds and writes the capture's User parameters from the shot and its planet now. */
	void WriteCapture(FCargoShotDrawing& Drawing, const FCargoShot& Shot, double Progress, const UCargoShotMotion* Motion);
	void HandleFact(const FDeliveryFact& Fact);
	void HandleShotLandedUndelivered(const FCargoShot& Shot);
	void PlayImpactAndRemoveDrawing(FOrderId OrderId, const FDeliveryPlaceRef& Place, const UCargoTypeDefinition* CargoType);
	void ReleaseTrail(FCargoShotDrawing& Drawing) const;
	/** Destroys the trail now, with no fade: a landed shot's trail and one owned by a component that ends. */
	void DestroyTrail(FCargoShotDrawing& Drawing) const;
	/** Destroys the capture now: a landed or cancelled shot's capture, and one owned by a component that ends. */
	void DestroyCapture(FCargoShotDrawing& Drawing) const;
	void DestroyDrawing(FCargoShotDrawing& Drawing) const;

	UPROPERTY(Transient)
	TMap<int32, FCargoShotDrawing> DrawingByOrder;

	TArray<FLiveEffect> LiveEffects;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LastLaunch;

	int32 LaunchesPlayed = 0;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LastImpact;

	int32 ImpactsPlayed = 0;

	TWeakObjectPtr<UDeliveryEventsComponent> Events;
	FDelegateHandle FactHandle;

	TWeakObjectPtr<UCargoShotComponent> RoundCargoShots;
	FDelegateHandle ShotLandedHandle;
};
