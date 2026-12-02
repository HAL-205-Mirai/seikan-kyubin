#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DestinationArrowConfig.generated.h"

class UDestinationArrowLook;
class UMaterialInterface;
class UStaticMesh;

/**
 * The HUD destination arrow's mesh and its placement in front of the player camera. The defaults have no effect: every
 * tuned value belongs in the asset, and IsDataValid rejects a config left at them.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UDestinationArrowConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Its pivot is the arrow centre, it points along +X and it is 100 units long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mesh")
	TObjectPtr<UStaticMesh> ArrowMesh;
	/** Takes the look's parameters: Color, FillOpacity, EdgeOpacity, EdgeWidth, EdgeBrightness, TailFadeStart. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mesh")
	TObjectPtr<UMaterialInterface> ArrowMaterial;

	/** Distance from the camera to the arrow centre; nearer gives a stronger perspective. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Placement", meta=(ClampMin="0"))
	float DepthCm = 0.f;
	/** The arrow's length as a fraction of the widget's height on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Placement", meta=(ClampMin="0"))
	float LengthInSlot = 0.f;
	/** How far below the arrow the view looks up from; 0 sees it as the player camera does, negative looks down on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Placement", meta=(ClampMin="-89", ClampMax="89"))
	float ViewElevationDeg = 0.f;

	/** The look the arrow starts with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TObjectPtr<UDestinationArrowLook> DefaultLook;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
