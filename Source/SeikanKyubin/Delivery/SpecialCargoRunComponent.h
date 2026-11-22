#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "Delivery/World/DeliverySite.h"
#include "SpecialCargoRunComponent.generated.h"

class APlanet;
class ASKKBShipPawn;
class UDeliveryEventsComponent;
class UDeliveryRouterComponent;
class UOrderBoardComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UStellarSystemDefinition;
struct FDeliveryFact;

DECLARE_LOG_CATEGORY_EXTERN(LogSpecialCargo, Log, All);

/**
 * Special cargo run on player 0's ship: offers one order at a time between two random capturable planets of
 * HomeSystem on the owner's UOrderBoardComponent, and answers the round's facts with the delivery sites, the carried
 * cube and the score.
 */
UCLASS(Config = Game, ClassGroup = (Delivery))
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
	void OfferNextOrder();
	APlanet* FindPlanet(const FDeliveryPlaceRef& Place) const;
	void SpawnSite(EDeliverySitePurpose Purpose, FOrderId OrderId, const FDeliveryPlaceRef& Place);
	void DestroySite();
	void AttachCarriedCube(ASKKBShipPawn& Ship);
	void RemoveCarriedCube();

	/**
	 * The stellar system whose planets hold the run, from Config/DefaultGame.ini:
	 * [/Script/SeikanKyubin.SpecialCargoRunComponent] HomeSystem=/Game/Stellar/DA_StellarSystem_Home.DA_StellarSystem_Home
	 */
	UPROPERTY(Config)
	TSoftObjectPtr<UStellarSystemDefinition> HomeSystem;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CarriedCubeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryEventsComponent> Events;

	UPROPERTY(Transient)
	TObjectPtr<UOrderBoardComponent> Board;

	UPROPERTY(Transient)
	TObjectPtr<UDeliveryRouterComponent> Router;

	FOrderId CurrentOrderId;
	FDelegateHandle FactHandle;
	TWeakObjectPtr<ADeliverySite> CurrentSite;
	TWeakObjectPtr<UStaticMeshComponent> CarriedCube;
	TWeakObjectPtr<ASKKBShipPawn> BoundShip;

	bool bWarnedNoPlanets = false;

	FRandomStream Stream;
};
