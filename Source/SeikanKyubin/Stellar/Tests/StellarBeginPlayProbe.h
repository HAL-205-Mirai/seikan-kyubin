#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StellarBeginPlayProbe.generated.h"

UCLASS(NotPlaceable, Transient)
class AStellarBeginPlayProbe : public AActor
{
	GENERATED_BODY()

public:
	int32 PlanetCountAtBeginPlay = -1;

protected:
	virtual void BeginPlay() override;
};
