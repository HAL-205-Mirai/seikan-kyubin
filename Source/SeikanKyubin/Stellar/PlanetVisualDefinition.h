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

	/** Draws the glow shell around the body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") bool bEnabled = true;
	/** Glow shell radius over the body radius; 0 hides the glow. Never part of the collision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow", meta=(ClampMin="0.0")) float Extent = 1.35f;
	/** Emissive colour of the glow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") FLinearColor Color = FLinearColor::White;
	/** Emissive brightness multiplier of the glow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float Intensity = 0.45f;
	/** Falloff exponent from the body edge to the shell edge; higher fades out faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float Power = 2.4f;
	/** Where the glow starts, over the shell radius; set it to 1 / Extent so it starts at the body edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float InnerRatio = 0.7407f;
	/** 0 keeps the glow when the camera is close; 1 fades it out within 1.25 times the shell radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") float FadeStrength = 0.f;
};

USTRUCT(BlueprintType)
struct FPlanetAtmosphere
{
	GENERATED_BODY()

	/** Material of the atmosphere shell; it reads the body radius from custom primitive data. Empty draws no atmosphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Atmosphere") TSoftObjectPtr<UMaterialInstance> Material;
	/** Shell radius over the body radius; the atmosphere is drawn only inside the shell. Never part of the collision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Atmosphere", meta=(ClampMin="1.0")) float ShellExtent = 1.4f;
};

USTRUCT(BlueprintType)
struct FPlanetRing
{
	GENERATED_BODY()

	/** Material of the flat ring around the equator; it reads the radii from custom primitive data. Empty draws no ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring") TSoftObjectPtr<UMaterialInstance> Material;
	/** Inner edge over the body radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring", meta=(ClampMin="1.0")) float InnerRadius = 1.35f;
	/** Outer edge over the body radius. Never part of the collision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring", meta=(ClampMin="1.0")) float OuterRadius = 2.15f;
	/** From the lower face to the upper face, over the body radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring", meta=(ClampMin="0.001")) float Thickness = 0.06f;
};

USTRUCT(BlueprintType)
struct FPlanetOrbitLine
{
	GENERATED_BODY()

	/** Material of the line; it holds the colour and the pulses. Empty draws no line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Orbit Line") TSoftObjectPtr<UMaterialInstance> Material;
	/** Line radius over the body radius. Never part of the collision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Orbit Line", meta=(ClampMin="1.0")) float Radius = 1.6f;
	/** Tilt of the line's plane away from the equator. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Orbit Line") float InclinationDeg = 0.f;
	/** Turn of the tilted plane around the spin axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Orbit Line") float YawDeg = 0.f;
};

USTRUCT(BlueprintType)
struct FPlanetShield
{
	GENERATED_BODY()

	/** Material of the shield shell; it holds the colour and the hexagons. Empty draws no shield. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield") TSoftObjectPtr<UMaterialInstance> Material;
	/** Shell radius over the body radius. Never part of the collision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta=(ClampMin="1.0")) float Radius = 1.35f;
};

USTRUCT(BlueprintType)
struct FPlanetVisual
{
	GENERATED_BODY()

	/** Assigned automatically; a planet Blueprint selects its visual by this ID. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Identity") FName VisualId;
	/** Name shown next to the ID in the planet's VisualId list. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Identity") FString DisplayName;
	/** Body mesh; its bounds radius sets the body and collision radius, and it is centred on the planet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TSoftObjectPtr<UStaticMesh> Mesh;
	/** Material of the body mesh's first slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Visual") TSoftObjectPtr<UMaterialInstance> Material;
	/** Glow shell drawn with the definition's GlowMaterial. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") FPlanetGlow Glow;
	/** Atmosphere shell drawn with its own material; independent of the glow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Atmosphere") FPlanetAtmosphere Atmosphere;
	/** Flat ring in the equator plane, drawn with its own material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ring") FPlanetRing Ring;
	/** Circles around the planet, each with its own material; they follow the spin axis, not the spin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Orbit Lines") TArray<FPlanetOrbitLine> OrbitLines;
	/** Hexagon shell around the planet, drawn with its own material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield") FPlanetShield Shield;
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UPlanetVisualDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Parent material of every glow; each visual's Glow writes its own parameters. Empty hides all glows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Glow") TSoftObjectPtr<UMaterialInstance> GlowMaterial;
	/** The looks a planet Blueprint can choose from by VisualId. */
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
