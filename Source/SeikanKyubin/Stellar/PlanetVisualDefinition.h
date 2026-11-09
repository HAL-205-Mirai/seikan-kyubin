#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/PropertyText.h"
#include "PlanetVisualDefinition.generated.h"

class UMaterialInstance;
class UStaticMesh;

USTRUCT(BlueprintType)
struct FPlanetGlow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") bool bEnabled = true;
	// Glow radius over the body radius; never part of the collision.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow", meta=(ClampMin="0.0")) float Extent = 1.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float Intensity = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float Power = 2.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float InnerRatio = 0.7407f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float FadeStrength = 0.f;
};

USTRUCT(BlueprintType)
struct FPlanetVisual
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Identity") FName VisualId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity") FString DisplayName;
	// Defines the body radius and collision.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TSoftObjectPtr<UMaterialInstance> Material;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") FPlanetGlow Glow;
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UPlanetVisualDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	// Parent of every glow; each glow writes its own parameters.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") TSoftObjectPtr<UMaterialInstance> GlowMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TArray<FPlanetVisual> Visuals;

	const FPlanetVisual* FindVisual(FName VisualId) const;
	// Mesh bounds radius of the visual; unset when the visual or its mesh is missing.
	TOptional<float> LoadBodyRadiusCm(FName VisualId) const;
	TArray<FPropertyTextFName> GetVisualIdOptions() const;
	void AssignMissingIds();

#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& Event) override;
#endif
};
