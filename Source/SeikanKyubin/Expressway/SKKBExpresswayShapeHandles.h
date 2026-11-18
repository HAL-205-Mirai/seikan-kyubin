#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SKKBExpresswayShapeHandles.generated.h"

/**
 * A marker with no tick and no rendering: the editor's shape-handle visualizer
 * (FSKKBExpresswayShapeVisualizer) binds to this component and draws and drags the owning expressway's five shape
 * values through it. In play it does nothing.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBExpresswayShapeHandles : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBExpresswayShapeHandles();
};
