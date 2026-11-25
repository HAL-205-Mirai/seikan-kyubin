#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "OrderDirectorComponent.generated.h"

class UOrderDirectorConfig;

/**
 * Keeps the owner's UOrderBoardComponent supplied: whenever the board is empty, it collects the capturable planets of
 * the world and adds the order one of Config's strategies makes from them. It offers none while the owner's round
 * opening plays.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UOrderDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOrderDirectorComponent();

	void SetConfig(UOrderDirectorConfig* InConfig) { Config = InConfig; }

	/** Adds one order when the board is empty, no round opening plays and Config can make one; true when an order was added. */
	bool TryOfferOrder();

	/** The capturable planets of the world, those of Config's AllowedSystems apart, and whether a shooting gate is registered. */
	FOrderCandidates CollectCandidates() const;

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

	/** The indices of Config's strategies to try for the next order, first choice first; only entries with a strategy. */
	TArray<int32> PickStrategyOrder();

	void WarnOnce(EOfferBlock Block, int32 CandidateCount);
	void WarnNoShootingGateOnce(const UOrderStrategy& Strategy);

	/** The allowed systems and the strategies; without it no order is offered. */
	UPROPERTY(EditDefaultsOnly, Category = "Delivery")
	TObjectPtr<UOrderDirectorConfig> Config;

	FRandomStream Stream;
	EOfferBlock WarnedBlock = EOfferBlock::None;
	bool bOfferedAnyOrder = false;
	bool bWarnedNoShootingGate = false;
};
