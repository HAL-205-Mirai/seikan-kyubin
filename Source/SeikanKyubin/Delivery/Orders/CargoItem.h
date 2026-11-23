#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "CargoItem.generated.h"

class UCargoTypeDefinition;

USTRUCT()
struct FCargoItemId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	int32 Value = INDEX_NONE;

	bool IsValid() const { return Value != INDEX_NONE; }
	bool operator==(const FCargoItemId& Other) const { return Value == Other.Value; }
	bool operator!=(const FCargoItemId& Other) const { return Value != Other.Value; }
};

/** One piece of cargo in a ship's hold and the order it belongs to. */
USTRUCT()
struct FCargoItem
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	FCargoItemId Id;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TObjectPtr<const UCargoTypeDefinition> Type;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	FOrderId OrderId;
};
