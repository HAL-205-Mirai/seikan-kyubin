#pragma once

#include "CoreMinimal.h"
#include "SKKBGateBubbleLook.generated.h"

class UMaterialInterface;
class UNiagaraSystem;

/**
 * How the gate shot's ship bubble is drawn. It lives on the cargo shot motion asset (Launch category) and the ship's bubble
 * component takes a copy at Play. A null material hides its own layer only.
 */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBGateBubbleLook
{
	GENERATED_BODY()

	/** The film material (M_SKKBGateBubble); null draws no film. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble")
	TObjectPtr<UMaterialInterface> Material;

	/** The lens material (M_SKKBGateBubbleLens); null bends no picture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble")
	TObjectPtr<UMaterialInterface> LensMaterial;

	/** The form glints and pop sparkles (NS_GateBubbleSparkle); null draws no glints and no pop sparkles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble")
	TObjectPtr<UNiagaraSystem> SparkleEffect;

	/** The bubble's diameter, as a multiple of the longest side of the ship's model box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble", meta = (ClampMin = "0"))
	float BubbleDiameter = 1.25f;

	/** Radius share at the pop (the prototype's slowGrow); 1 pops at the formed size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble", meta = (ClampMin = "1"))
	float BubbleGrowScale = 1.4f;

	/** Multiplies the film's light; the dark edge alpha does not use it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble", meta = (ClampMin = "0"))
	float BubbleIntensity = 1.f;

	/** Lens bend at the limb, as a share of the view height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bubble", meta = (ClampMin = "0"))
	float LensStrength = 0.015f;
};
