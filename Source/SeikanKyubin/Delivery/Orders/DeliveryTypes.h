#pragma once

#include "CoreMinimal.h"
#include "DeliveryTypes.generated.h"

USTRUCT()
struct FOrderId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	int32 Value = INDEX_NONE;

	bool IsValid() const { return Value != INDEX_NONE; }
	bool operator==(const FOrderId& Other) const { return Value == Other.Value; }
	bool operator!=(const FOrderId& Other) const { return Value != Other.Value; }
};

/** A planet of a stellar system; SystemId is the system definition asset's name, e.g. DA_StellarSystem_Home. */
USTRUCT()
struct FDeliveryPlaceRef
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FName SystemId;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FName PlanetId;

	bool operator==(const FDeliveryPlaceRef& Other) const { return SystemId == Other.SystemId && PlanetId == Other.PlanetId; }
	bool operator!=(const FDeliveryPlaceRef& Other) const { return !(*this == Other); }
};

UENUM()
enum class EDestinationKind : uint8
{
	ShipArrival,
	/** Served when the cargo a shooting gate launched reaches the place's planet. */
	GateShot,
	/** The same destination can be served by either delivery method. */
	ShipArrivalOrGateShot
};

USTRUCT()
struct FDeliveryDestination
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	EDestinationKind Kind = EDestinationKind::ShipArrival;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FDeliveryPlaceRef Place;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	bool bServed = false;

	bool SupportsDeliveryMethod(EDestinationKind Method) const
	{
		return Kind == Method || (Kind == EDestinationKind::ShipArrivalOrGateShot
			&& (Method == EDestinationKind::ShipArrival || Method == EDestinationKind::GateShot));
	}
};

/** How a delivered order turned out. */
enum class EDeliveryOutcome : uint8
{
	Normal,
	/** A gate impact, or a fulfilled speed objective. */
	Perfect,
	/** The cargo arrived, but its rule was broken. */
	Failed
};

UENUM()
enum class EOrderState : uint8
{
	Offered,
	Carrying,
	Completed
};

/** What an order asks beyond reaching its destination; drawn with the route, so an order has at most one. */
UENUM()
enum class EOrderObjective : uint8
{
	/** The order delivers as before. */
	None,
	/** The delivery also needs a flight that reached the target speed. */
	MaxSpeed,
	/** The cargo can reach its destination through a shooting gate. */
	ShootingGate,
	/** The delivery needs an average speed at or above the target. */
	AverageSpeed
};
