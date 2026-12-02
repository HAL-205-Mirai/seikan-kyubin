#pragma once

#include "ComponentVisualizer.h"
#include "CoreMinimal.h"

/** Draws the snap field's sphere and the opening disc of the shooting gate whose UShootingGateShapeComponent marker is selected. */
class FSKKBShootingGateVisualizer : public FComponentVisualizer
{
public:
	virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View,
		FPrimitiveDrawInterface* PDI) override;
};
