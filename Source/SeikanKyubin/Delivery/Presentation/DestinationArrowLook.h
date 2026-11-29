#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DestinationArrowLook.generated.h"

/**
 * One colour preset of the destination arrow: the material parameters ADestinationArrowActor::ApplyLook sets.
 * The defaults have no effect: every tuned value belongs in the asset, and IsDataValid rejects a look left at them.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UDestinationArrowLook : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	FLinearColor Color = FLinearColor::Black;
	/** Opacity of the arrow's faces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0", ClampMax="1"))
	float FillOpacity = 0.f;
	/** Opacity of the arrow's outline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0", ClampMax="1"))
	float EdgeOpacity = 0.f;
	/** Width of the outline as a fraction of the face. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0", ClampMax="1"))
	float EdgeWidth = 0.f;
	/** Colour multiplier of the outline. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0"))
	float EdgeBrightness = 0.f;
	/** Where along the arrow the tail starts to fade out: 0 is the tip, 1 the tail end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0", ClampMax="1"))
	float TailFadeStart = 0.f;
	/** Opacity multiplier of faces turned away from the camera; 1 = same as the front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta=(ClampMin="0.0", ClampMax="1.0"))
	float BackFaceOpacity = 1.f;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
