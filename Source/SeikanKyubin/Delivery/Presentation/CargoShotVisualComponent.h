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
	/** Trail: vector, cm per game second; the cargo's velocity over the last refresh, as Engine.Owner.Velocity reads 0 here. */
	inline const FName Velocity(TEXT("User.Velocity"));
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

	FVector LastDirection = FVector::ForwardVector;
	/** Where the mesh was at the last refresh, and the shot's ElapsedS then; unset before the first refresh. */
	TOptional<FVector> LastLocation;
	double LastElapsedS = 0.0;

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
 * the gate. The motion's launch plays on the ship a mesh is adopted from. The mesh carries the motion's trail, and the
 * motion's impact plays at the planet when the cargo lands, delivered or not (after the round's end). A shot that is cancelled loses its mesh and releases its trail, with no impact.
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
	UStaticMeshComponent* CreateMesh(const FCargoShot& Shot) const;
	UNiagaraComponent* CreateTrail(const FCargoShot& Shot, UStaticMeshComponent& Mesh) const;
	/** Gives the trail the mesh's velocity since the last refresh that advanced the shot; 0 at the first. */
	static void WriteTrailVelocity(FCargoShotDrawing& Drawing, const FVector& Location, double ElapsedS);
	void HandleFact(const FDeliveryFact& Fact);
	void HandleShotLandedUndelivered(const FCargoShot& Shot);
	void PlayImpactAndRemoveDrawing(FOrderId OrderId, const FDeliveryPlaceRef& Place, const UCargoTypeDefinition* CargoType);
	void ReleaseTrail(FCargoShotDrawing& Drawing) const;
	void DestroyDrawing(FCargoShotDrawing& Drawing) const;

	UPROPERTY(Transient)
	TMap<int32, FCargoShotDrawing> DrawingByOrder;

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
