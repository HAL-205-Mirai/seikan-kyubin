#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OrderDirectorConfig.generated.h"

class UOrderStrategy;
class UStellarSystemDefinition;

/** One strategy the director may pick, and how often. */
USTRUCT(BlueprintType)
struct FWeightedOrderStrategy
{
	GENERATED_BODY()

	/** Makes an order from the candidate planets. */
	UPROPERTY(EditAnywhere, Instanced, Category="Orders")
	TObjectPtr<UOrderStrategy> Strategy;

	/** Chance of being picked, relative to the other entries; 0 is never picked by chance. */
	UPROPERTY(EditAnywhere, Category="Orders", meta=(ClampMin="0"))
	float Weight = 1.f;
};

/** Where the order director looks for places and how it turns them into orders. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UOrderDirectorConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Only the capturable planets of systems built from these definitions can be a pickup; a strategy says whether its destinations must be too. */
	UPROPERTY(EditAnywhere, Category="Orders")
	TArray<TObjectPtr<UStellarSystemDefinition>> AllowedSystems;

	/** Each order comes from an entry picked by weight; when the picked entry makes no order, the others are tried. */
	UPROPERTY(EditAnywhere, Category="Orders")
	TArray<FWeightedOrderStrategy> Strategies;

	/** When it is an index of Strategies, the first order of a play session comes from that entry, whatever its weight; -1 is off. */
	UPROPERTY(EditAnywhere, Category="Debug", meta=(ClampMin="-1"))
	int32 FirstOrderStrategyIndex = INDEX_NONE;
};
