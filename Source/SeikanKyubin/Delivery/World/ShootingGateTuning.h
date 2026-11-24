#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ShootingGateTuning.generated.h"

/** The numbers of a shooting gate. The default has no effect: IsDataValid rejects an asset left at it. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UShootingGateTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The radius of the flat disc a ship must cross, in cm; the ring mesh is scaled to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate", meta=(ClampMin="0"))
	float OpeningRadiusCm = 0.f;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
