#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoColour.h"
#include "Engine/DataAsset.h"
#include "PlanetAttributeDefinition.generated.h"

class UStellarSystemDefinition;

UENUM(BlueprintType)
enum class EPlanetRewardType : uint8
{
	Upgrade,
	Unlock
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FPlanetAttributes
{
	GENERATED_BODY()

	/** The planet of the asset's System that these attributes belong to. */
	UPROPERTY(EditAnywhere, Category="Planet", meta=(GetOptions="GetPlanetIdOptions")) FName PlanetId;
	UPROPERTY(EditAnywhere, Category="Planet") EPlanetColour Colour = EPlanetColour::Red;
	UPROPERTY(EditAnywhere, Category="Planet", meta=(ClampMin="1")) int32 SatisfactionTarget = 10;
	/** The preferred kind; the planet shows the other kind once this one is used up. */
	UPROPERTY(EditAnywhere, Category="Planet") EPlanetRewardType RewardType = EPlanetRewardType::Upgrade;
};

/** Gameplay attributes of the planets of one stellar system, kept apart from the system's layout. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UPlanetAttributeDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Only offers the planet IDs in the editor; the system actor holds the asset and the layout separately. */
	UPROPERTY(EditAnywhere, Category="Planets") TObjectPtr<UStellarSystemDefinition> System;
	UPROPERTY(EditAnywhere, Category="Planets") TArray<FPlanetAttributes> Planets;

	/** The row of PlanetId, or null when it has none. */
	const FPlanetAttributes* FindAttributes(FName PlanetId) const;

	/** Every planet ID of System; empty without a System. */
	UFUNCTION() TArray<FName> GetPlanetIdOptions() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
