#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DeliverySiteLook.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** How a pickup or drop-off site of a cargo type looks: a shell around the planet as large as the site's sphere. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UDeliverySiteLook : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Scaled so its bounds match the site's radius; a mesh centred on its origin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shell")
	TObjectPtr<UStaticMesh> Mesh;

	/** Reads the colour from custom primitive data 0-2 and multiplies its glow by the fade in custom primitive data 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shell")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shell")
	FLinearColor PickupColor = FLinearColor(0.15f, 0.45f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shell")
	FLinearColor DropoffColor = FLinearColor(1.f, 0.75f, 0.2f);

	/** Game time the shell takes to grow from the planet's surface to the site's sphere while it fades in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appear", meta=(ClampMin="0.0", Units="s"))
	float AppearDurationS = 0.6f;

	/** Game time the shell takes to grow to SuccessRadiusScale and fade out after a pickup or a delivery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dismiss", meta=(ClampMin="0.0", Units="s"))
	float SuccessDurationS = 2.f;

	/** The shell's final radius after a pickup or a delivery, in site radii. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dismiss", meta=(ClampMin="1.0"))
	float SuccessRadiusScale = 3.f;

	/** Share of SuccessDurationS the shell stays fully bright before it starts to fade out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dismiss", meta=(ClampMin="0.0", ClampMax="0.95"))
	float SuccessHoldShare = 0.35f;

	/** Game time the shell takes to fade out, at its size, after the cargo is dropped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dismiss", meta=(ClampMin="0.0", Units="s"))
	float DroppedDurationS = 0.6f;
};
