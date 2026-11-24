#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/CargoItem.h"
#include "Delivery/Ship/CargoCarrierVisual.h"
#include "GameplayTagContainer.h"
#include "CargoHoldComponent.generated.h"

class UCargoTypeDefinition;
class UDeliveryEventsComponent;
struct FDeliveryFact;

/**
 * The cargo a ship carries, in slots by cargo type's SlotTag. It follows the round's facts about its owner: a pickup
 * loads, a delivery, drop or launch unloads. A reset of the owner ship returns every held order to Offered and
 * cancels the shots the ship launched, which returns their orders to Offered too.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCargoHoldComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCargoHoldComponent();

	/** False for a null type, or when the type's slot is missing from Layout or full. */
	bool CanAccept(const UCargoTypeDefinition* Type) const;

	/** Records the item picked up At without a capacity check: the board has already handed the order to this ship. */
	FCargoItemId Load(const UCargoTypeDefinition* Type, FOrderId OrderId, const FDeliveryPlaceRef& At);

	/** Removes the items of the order, delivered or dropped At; false when the hold has none. */
	bool Unload(FOrderId OrderId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At);

	const TArray<FCargoItem>& GetItems() const { return Items; }
	const FCargoItem* FindItemOfOrder(FOrderId OrderId) const;
	const TMap<FGameplayTag, int32>& GetLayout() const { return Layout; }

	void HandleFact(const FDeliveryFact& Fact);

	/** Replaces the visual BeginPlay found on the owner; null shows nothing. */
	void SetVisual(TScriptInterface<ICargoCarrierVisual> NewVisual) { Visual = NewVisual; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleOwnerReset();

	/** Slot tag to the number of items that slot holds. */
	UPROPERTY(EditDefaultsOnly, Category = "Cargo")
	TMap<FGameplayTag, int32> Layout;

	UPROPERTY(VisibleAnywhere, Category = "Cargo")
	TArray<FCargoItem> Items;

	UPROPERTY(Transient)
	TScriptInterface<ICargoCarrierVisual> Visual;

	int32 NextItemValue = 1;

	TWeakObjectPtr<UDeliveryEventsComponent> Events;
	FDelegateHandle FactHandle;
};
