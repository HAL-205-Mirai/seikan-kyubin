#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "GameFramework/Actor.h"
#include "DeliverySite.generated.h"

class APawn;
class UDeliveryRouterComponent;
class UOrderBoardComponent;

UENUM()
enum class EDeliverySitePurpose : uint8
{
	Pickup,
	Dropoff
};

/**
 * A sphere on a planet where player 0's ship picks up or drops off one order's cargo. It reports a hit to the board
 * (Pickup) or the router (Dropoff) and never changes the order itself.
 */
UCLASS(NotPlaceable)
class SEIKANKYUBIN_API ADeliverySite : public AActor
{
	GENERATED_BODY()

public:
	ADeliverySite();

	void Initialize(EDeliverySitePurpose InPurpose, float InRadiusCm, FOrderId InOrderId, const FDeliveryPlaceRef& InPlace,
		UOrderBoardComponent* InBoard, UDeliveryRouterComponent* InRouter);

	virtual void Tick(float DeltaSeconds) override;

	/** Tests the ship's movement since the last check against the sphere; the first check of a ship tests its location only. */
	void CheckShipArrival(APawn& Ship);

	/** The next check tests the ship's location only, as after a teleport. */
	void ForgetShipLocation();

	EDeliverySitePurpose GetPurpose() const { return Purpose; }
	float GetRadiusCm() const { return RadiusCm; }
	FOrderId GetOrderId() const { return OrderId; }
	const FDeliveryPlaceRef& GetPlace() const { return Place; }

private:
	/** True for a ship without a cargo hold, or whose hold has room for the order's cargo type. */
	bool CanShipHoldOrderCargo(const APawn& Ship) const;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	EDeliverySitePurpose Purpose = EDeliverySitePurpose::Pickup;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	float RadiusCm = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FOrderId OrderId;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FDeliveryPlaceRef Place;

	UPROPERTY(Transient)
	TObjectPtr<UOrderBoardComponent> Board;

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryRouterComponent> Router;

	TWeakObjectPtr<APawn> TrackedShip;
	FVector LastShipLocation = FVector::ZeroVector;
};
