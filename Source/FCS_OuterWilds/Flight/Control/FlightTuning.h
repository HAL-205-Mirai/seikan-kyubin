#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Flight/Control/Drive/DriveControlParams.h"
#include "Flight/Control/Jet/JetControlParams.h"
#include "Flight/Control/ShipFlightParams.h"
#include "FlightTuning.generated.h"

/** Designer-facing tuning asset; values can be edited while flying in PIE. */
UCLASS(BlueprintType)
class FCS_OUTERWILDS_API UFlightTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ShowOnlyInnerProperties))
	FShipFlightParams Params;

	/** Jet control mode tunables. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Jet")
	FJetControlParams JetParams;

	/** Drive control mode tunables (the energy model and camera are the Jet mode's). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drive")
	FDriveControlParams DriveParams;
};
