#pragma once

#include "CoreMinimal.h"
#include "Ship/SKKBShipTuning.h"
#include "SKKBShipTuningDefaultsTestTypes.generated.h"

/**
 * A tuning with one editable field of a type the class-default tripwire cannot pin (FVector2D). The tripwire has
 * to name it until someone either adds a pin type for it or lists it as not tunable; the test below proves it does.
 */
UCLASS()
class USKKBShipTuningDefaultsTestTuning : public USKKBShipTuning
{
	GENERATED_BODY()

public:
	/** An editable field of an unpinned type. */
	UPROPERTY(EditAnywhere, Category = "Ship|Speed Effects")
	FVector2D TrailSize = FVector2D::ZeroVector;
};
