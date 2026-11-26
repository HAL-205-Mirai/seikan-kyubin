#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "DeliveryRouterComponent.generated.h"

class AActor;
class APawn;

/**
 * Turns a reported arrival, gate pass or cargo impact into a served destination on the owner's UOrderBoardComponent,
 * and keeps the shooting gates of the world. Never judges positions. Reports outside the round's play do nothing.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UDeliveryRouterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Serves the order's unserved ShipArrival destination at Place while it is Carrying, then completes the order. */
	bool ReportShipArrival(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place);

	/**
	 * Launches every cargo in Ship's hold whose Carrying order has an unserved GateShot destination: publishes
	 * Cargo.Launched at GateLocation and hands the flight, leaving along LaunchDirection, to the owner's
	 * UCargoShotComponent. False when nothing launched.
	 */
	bool ReportGatePass(APawn* Ship, const FVector& GateLocation, const FVector& LaunchDirection);

	/** Serves the order's unserved GateShot destination at Place, publishes Cargo.Delivered at ImpactLocation, then completes the order. */
	bool ReportCargoImpact(APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place, const FVector& ImpactLocation);

	/** A shooting gate calls these from BeginPlay and EndPlay; the director offers no GateShot order without one. */
	void RegisterShootingGate(const AActor* Gate);
	void UnregisterShootingGate(const AActor* Gate);
	bool HasShootingGate() const;
	TArray<FVector> GetShootingGateLocations() const;

private:
	bool ServeAndComplete(EDestinationKind Kind, APawn* Ship, FOrderId OrderId, const FDeliveryPlaceRef& Place,
		const TOptional<FVector>& Location);

	TArray<TWeakObjectPtr<const AActor>> ShootingGates;
};
