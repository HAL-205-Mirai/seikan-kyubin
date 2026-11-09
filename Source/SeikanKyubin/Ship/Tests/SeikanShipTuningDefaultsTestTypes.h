#pragma once

#include "CoreMinimal.h"
#include "Ship/SeikanShipTuning.h"
#include "SeikanShipTuningDefaultsTestTypes.generated.h"

/**
 * A tuning with one editable field of a type the class-default tripwire cannot pin (FLinearColor). The tripwire has
 * to name it until someone either adds a pin type for it or lists it as not tunable; the test below proves it does.
 */
UCLASS()
class USeikanShipTuningDefaultsTestTuning : public USeikanShipTuning
{
	GENERATED_BODY()

public:
	/** An editable field of an unpinned type. */
	UPROPERTY(EditAnywhere, Category = "Ship|Speed Effects")
	FLinearColor TrailColor = FLinearColor::White;
};
