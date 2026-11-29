#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "DeliveryRouterComponent.generated.h"

class AActor;
class APawn;
struct FCargoShot;

/**
 * Turns a reported arrival, gate pass or cargo impact into a served destination on the owner's UOrderBoardComponent,
 * and keeps the shooting gates of the world. Never judges positions. Reports outside the round's play do nothing.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UDeliveryRouterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Serves the order by direct arrival. A dual-route order still needs its cargo on Ship. */
	bool ReportShipArrival(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place);

	/**
	 * Launches every cargo in Ship's hold whose Carrying order has an unserved GateShot destination: publishes
	 * Cargo.Launched at GateLocation and hands the flight, leaving along LaunchDirection, to the owner's
	 * UCargoShotComponent. False when nothing launched.
	 */
	bool ReportGatePass(APawn* Ship, const FVector& GateLocation, const FVector& LaunchDirection);

	/** Reports an impact for an explicit GateShot destination without a tracked launch. */
	bool ReportCargoImpact(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place, const FVector& ImpactLocation);

	/** A shooting gate calls these from BeginPlay and EndPlay; the director offers no GateShot order without one. */
	void RegisterShootingGate(const AActor* Gate);
	void UnregisterShootingGate(const AActor* Gate);
	bool HasShootingGate() const;
	TArray<FVector> GetShootingGateLocations() const;

private:
	friend class UCargoShotComponent;
	bool ReportLandedCargoShot(const FCargoShot& Shot, const FVector& ImpactLocation);
	bool ServeAndComplete(EDestinationKind Kind, APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place,
		const TOptional<FVector>& Location, uint64 ShotId = 0);

	TArray<TWeakObjectPtr<const AActor>> ShootingGates;
};
