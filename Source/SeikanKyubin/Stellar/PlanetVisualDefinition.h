#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/PropertyText.h"
#include "PlanetVisualDefinition.generated.h"

class UMaterialInstance;
class UStaticMesh;

USTRUCT(BlueprintType)
struct FPlanetGlowShell
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") bool bEnabled = true;
	// Shell radius over the layer radius.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow", meta=(ClampMin="0.0")) float Extent = 1.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float Intensity = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float Power = 2.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float InnerRatio = 0.7407f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float FadeStrength = 0.f;
};

USTRUCT(BlueprintType)
struct FPlanetVisualLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer") bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer") TSoftObjectPtr<UMaterialInstance> Material;
	// Relative to the planet scale.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0.0")) float Scale = 1.f;
	// Sized from this layer; never part of the body radius or collision.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer") TArray<FPlanetGlowShell> GlowShells;
};

USTRUCT(BlueprintType)
struct FPlanetVisual
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Identity") FName VisualId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity") FString DisplayName;
	// Layers[0] is the primary mesh, the only layer that defines the body radius and collision.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TArray<FPlanetVisualLayer> Layers;
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UPlanetVisualDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	// Parent of every glow shell; each shell writes its own parameters.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") TSoftObjectPtr<UMaterialInstance> GlowMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TArray<FPlanetVisual> Visuals;

	const FPlanetVisual* FindVisual(FName VisualId) const;
	// Primary layer bounds radius times its layer scale; unset when the visual or its primary mesh is missing.
	TOptional<float> LoadBodyRadiusCm(FName VisualId) const;
	TArray<FPropertyTextFName> GetVisualIdOptions() const;
	void AssignMissingIds();

#if WITH_EDITOR
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& Event) override;
#endif
};
