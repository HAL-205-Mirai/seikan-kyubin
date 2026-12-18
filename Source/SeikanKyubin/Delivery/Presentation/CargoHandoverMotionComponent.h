#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Presentation/HandoverMotion.h"
#include "GameplayTagContainer.h"
#include "CargoHandoverMotionComponent.generated.h"

class AFlightShipPawn;
class APlanet;
class UStaticMeshComponent;
class USpinHandoverMotion;

/** The spin begins. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnHandoverSpinStarted, const USpinHandoverMotion&, const HandoverMotion::FSpinPlan&, APlanet*);
/** The cargo leaves: the ship (ToSurface) or the surface (FromSurface). The location is where it is at that moment, world. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnHandoverCargoLeft, const USpinHandoverMotion&, const FVector&, APlanet*);
/**
 * The cargo arrives: the surface (ToSurface) or its place on the ship (FromSurface). Parameters: motion, world location, planet,
 * outward surface normal, real seconds from the latest spin's start to this arrival (unset for a cargo an earlier Play launched),
 * the cargo type the Play named.
 */
DECLARE_MULTICAST_DELEGATE_SixParams(FOnHandoverCargoArrived, const USpinHandoverMotion&, const FVector&, APlanet*, const FVector&, TOptional<float>, FGameplayTag);
/** Everything ended at once. */
DECLARE_MULTICAST_DELEGATE(FOnHandoverCancelled);

/** A cargo mesh that left the ship for a planet's surface. */
USTRUCT()
struct FCargoFlightToSurface
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<const USpinHandoverMotion> Motion;

	TWeakObjectPtr<APlanet> Planet;
	/** Where the cargo left the ship, world. */
	FVector StartLocation = FVector::ZeroVector;
	float ElapsedRealS = 0.f;
	/** The Play that launched it, and that spin's elapsed real time at the launch. */
	int32 PlaySerial = 0;
	float LaunchedAtSpinS = 0.f;
	FGameplayTag CargoTypeId;
};

/**
 * Plays a cargo handover on the owner ship in real seconds: the model winds up away from the planet, then spins forward to
 * 360 degrees about the axis that turns its up toward the planet, and at the trigger angle of the forward swing the cargo
 * leaves for the surface (ToSurface, then the surface impulse) or arrives up from it (FromSurface, which starts the travel
 * time earlier, not before the motion). A reset of the ship or EndPlay cancels everything. A new Play takes over the spin
 * only: a ToSurface cargo still goes to the surface.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCargoHandoverMotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCargoHandoverMotionComponent();

	/**
	 * Starts Motion with CargoMesh, attached to the ship as it is carried, and Planet. A running spin ends first, as
	 * EndSpin. ToSurface takes CargoMesh over and destroys it on the surface; FromSurface hides it until it starts to rise.
	 * CargoTypeId names the cargo in the arrival and in PendingSurfaceCount.
	 */
	void Play(const USpinHandoverMotion& Motion, UStaticMeshComponent* CargoMesh, APlanet* Planet, FGameplayTag CargoTypeId = FGameplayTag());
	/**
	 * Ends a running spin at once, the model level: its ToSurface cargo leaves for the surface, its FromSurface cargo
	 * goes back on the ship. Cargo already on its way to a surface flies on.
	 */
	void EndSpin();
	/** Ends everything at once: the model level, every ToSurface mesh destroyed, a FromSurface mesh back on the ship. */
	void Cancel();
	/** Moves the motion on by real seconds; TickComponent calls it with the undilated frame time. */
	void Advance(float RealDeltaS);
	bool IsPlaying() const { return CurrentMotion != nullptr || !FlightsToSurface.IsEmpty(); }
	bool IsCargoRising() const;
	bool IsPickingUp() const;
	/** The cargo of CargoTypeId still on its way to a surface: in flight, or on the ship of a running ToSurface spin. */
	int32 PendingSurfaceCount(const FGameplayTag& CargoTypeId) const;
	bool HasCargoFlyingToSurface() const { return !FlightsToSurface.IsEmpty(); }
	/** Whether a spin is running; unlike IsPlaying, not while only a cargo is in flight. */
	bool IsSpinning() const { return CurrentMotion != nullptr; }
	/** The last spin angle, deg: it stays at the final value after the spin ends, and is 0 before the first spin and after Cancel. */
	float GetSpinAngleDeg() const { return LastSpinAngleDeg; }
	/** The last spin's plan; the axis is in the control frame. */
	const HandoverMotion::FSpinPlan& GetSpinPlan() const { return SpinPlan; }

	FOnHandoverSpinStarted OnSpinStarted;
	FOnHandoverCargoLeft OnCargoLeft;
	FOnHandoverCargoArrived OnCargoArrived;
	FOnHandoverCancelled OnCancelled;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleShipReset();

	AFlightShipPawn* GetShip() const;
	/** Ends the spin: the model level, its cargo still on the ship destroyed (ToSurface) or put back (FromSurface). */
	void StopSpin();
	void AdvanceSpin(float RealDeltaS);
	void AdvanceFlightsToSurface(float RealDeltaS);
	void LaunchCargoToSurface();
	void RaiseCargoFromSurface(const APlanet& Planet, float TravelAlpha);
	/** Where a rising cargo starts: the planet's surface under the ship. */
	FVector SurfacePointUnderShip(const APlanet& Planet) const;

	UPROPERTY(Transient)
	TObjectPtr<const USpinHandoverMotion> CurrentMotion;

	/** The spin's cargo while it is on the ship or rising to it; empty once a ToSurface cargo has left. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Cargo;

	UPROPERTY(Transient)
	TArray<FCargoFlightToSurface> FlightsToSurface;

	TWeakObjectPtr<APlanet> TargetPlanet;
	/** The spin's axis in the control frame and its trigger angle. */
	HandoverMotion::FSpinPlan SpinPlan;
	/** The cargo type the running spin's Play named; its arrival carries it. */
	FGameplayTag CargoTypeId;
	/** Counts the Plays, so a cargo in flight knows whether the latest spin launched it. */
	int32 PlaySerial = 0;
	float ElapsedRealS = 0.f;
	float LastSpinAngleDeg = 0.f;
	/** The elapsed real time, fixed at Play, from which the cargo travels; the first Advance to reach it starts the travel. */
	float CargoTravelDueS = 0.f;
	TOptional<float> CargoTravelStartS;
	bool bCargoTravelDone = false;
	/** The cargo's transform on the ship, relative to its attach parent; FromSurface ends there. */
	FTransform CargoAttachTransform = FTransform::Identity;
};
