#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OrderDirectorConfig.generated.h"

class UOrderStrategy;
class UStellarSystemDefinition;

/** Where the order director looks for places and how it turns them into orders. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UOrderDirectorConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Only the capturable planets of systems built from these definitions can be a pickup or a destination. */
	UPROPERTY(EditAnywhere, Category="Orders")
	TArray<TObjectPtr<UStellarSystemDefinition>> AllowedSystems;

	/** Makes the next order from the candidate planets. */
	UPROPERTY(EditAnywhere, Instanced, Category="Orders")
	TObjectPtr<UOrderStrategy> Strategy;
};
