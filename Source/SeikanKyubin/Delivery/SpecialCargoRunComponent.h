#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "Delivery/World/DeliverySite.h"
#include "SpecialCargoRunComponent.generated.h"

class ASKKBShipPawn;
class UDeliveryEventsComponent;
class UDeliveryOrder;
class UDeliveryRouterComponent;
class UOrderBoardComponent;
struct FDeliveryFact;

DECLARE_LOG_CATEGORY_EXTERN(LogSpecialCargo, Log, All);

/**
 * Special cargo run on player 0's ship: answers the round's facts with the delivery sites. While no order is carried,
 * every offered order shows its pickup site; while one is carried, only its drop-off site shows. The orders come from
 * the owner's UOrderDirectorComponent.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API USpecialCargoRunComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USpecialCargoRunComponent();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleShipReset();

	void HandleFact(const FDeliveryFact& Fact);
	void BindToShip(ASKKBShipPawn* Ship);
	void SpawnSite(EDeliverySitePurpose Purpose, FOrderId OrderId, const FDeliveryPlaceRef& Place);
	/** Spawns the pickup site of every offered order that has none, unless an order is carried. */
	void ShowPickupSites();
	/** Lets the order's site play its dismissal and forgets it; the site destroys itself. */
	void DismissSiteOf(FOrderId OrderId, EDeliverySiteDismissal Kind);
	void DismissAllSites(EDeliverySiteDismissal Kind);
	void DestroyAllSites();

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryEventsComponent> Events;

	UPROPERTY(Transient)
	TObjectPtr<UOrderBoardComponent> Board;

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryRouterComponent> Router;

	FDelegateHandle FactHandle;
	TArray<TWeakObjectPtr<ADeliverySite>> Sites;
	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
};
