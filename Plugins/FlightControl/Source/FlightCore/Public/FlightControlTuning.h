#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightControlTuning.generated.h"

/** Designer-facing tuning asset; values can be edited while flying in PIE. */
UCLASS(BlueprintType)
class FLIGHTCORE_API UFlightControlTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ShowOnlyInnerProperties))
	FFlightBodyParams Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Control", meta = (ShowOnlyInnerProperties))
	FFlightControlParams Control;
};
