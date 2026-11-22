#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "OrderDirectorComponent.generated.h"

class UOrderDirectorConfig;

/**
 * Keeps the owner's UOrderBoardComponent supplied: whenever the board is empty, it collects the capturable planets of
 * Config's allowed systems and adds the order Config's strategy makes from them.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UOrderDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOrderDirectorComponent();

	void SetConfig(UOrderDirectorConfig* InConfig) { Config = InConfig; }

	/** Adds one order when the board is empty and Config can make one; true when an order was added. */
	bool TryOfferOrder();

	/** Every capturable planet of every system in the world whose definition is in Config's AllowedSystems. */
	TArray<FDeliveryPlaceRef> CollectCandidates() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	enum class EOfferBlock : uint8
	{
		None,
		NoConfig,
		NoStrategy,
		NoAllowedSystems,
		NoDraft
	};

	void WarnOnce(EOfferBlock Block, int32 CandidateCount);

	/** The allowed systems and the strategy; without it no order is offered. */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery")
	TObjectPtr<UOrderDirectorConfig> Config;

	FRandomStream Stream;
	EOfferBlock WarnedBlock = EOfferBlock::None;
};
