#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "Delivery/World/DeliverySite.h"
#include "SpecialCargoRunComponent.generated.h"

class APlanet;
class ASKKBShipPawn;
class UDeliveryEventsComponent;
class UDeliveryOrder;
class UDeliveryRouterComponent;
class UOrderBoardComponent;
class UStaticMeshComponent;
struct FDeliveryFact;

DECLARE_LOG_CATEGORY_EXTERN(LogSpecialCargo, Log, All);

/**
 * Special cargo run on player 0's ship: answers the round's facts with the delivery sites, the carried cargo's look
 * and the score. The orders come from the owner's UOrderDirectorComponent.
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
	APlanet* FindPlanet(const FDeliveryPlaceRef& Place) const;
	void SpawnSite(EDeliverySitePurpose Purpose, FOrderId OrderId, const FDeliveryPlaceRef& Place);
	void DestroySite();
	void AttachCarriedCargo(ASKKBShipPawn& Ship, const UDeliveryOrder& Order);
	void RemoveCarriedCargo();

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryEventsComponent> Events;

	UPROPERTY(Transient)
	TObjectPtr<UOrderBoardComponent> Board;

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryRouterComponent> Router;

	FOrderId CurrentOrderId;
	FDelegateHandle FactHandle;
	TWeakObjectPtr<ADeliverySite> CurrentSite;
	TWeakObjectPtr<UStaticMeshComponent> CarriedCargo;
	TWeakObjectPtr<ASKKBShipPawn> BoundShip;
};
