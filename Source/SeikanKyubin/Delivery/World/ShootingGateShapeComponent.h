#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "ShootingGateShapeComponent.generated.h"

/**
 * A marker with no tick and no rendering: the editor's visualizer (FSKKBShootingGateVisualizer) binds to this component
 * and draws the owning shooting gate's snap field sphere and opening disc. In play it does nothing.
 */
UCLASS()
class SEIKANKYUBIN_API UShootingGateShapeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShootingGateShapeComponent();
};
