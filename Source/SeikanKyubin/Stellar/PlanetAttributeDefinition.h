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
	UPROPERTY(EditAnywhere, Category="Planet") EPlanetRewardType RewardType = EPlanetRewardType::Upgrade;
};

namespace PlanetAttributeDebug
{
	/** "R 3/10": the colour's letter ("?" for None), the current satisfaction and the target. */
	SEIKANKYUBIN_API FString Label(EPlanetColour Colour, int32 Satisfaction, int32 Target);

	/** True when the viewer is within RangeM metres of the planet's surface (centre distance minus body radius). */
	SEIKANKYUBIN_API bool IsWithinTextRange(const FVector& ViewerLocation, const FVector& PlanetCentre, double BodyRadiusCm, double RangeM);
}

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
