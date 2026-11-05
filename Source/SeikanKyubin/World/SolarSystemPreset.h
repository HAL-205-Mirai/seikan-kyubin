#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SolarSystemPreset.generated.h"

/** The single ring tone of the scene, #FFFFFF73, shared by the actor and the preset. */
inline FLinearColor SolarSystemOrbitLineColor()
{
	// FromSRGBColor gamma-decodes RGB only and keeps A as 0x73 / 255, which is the opacity the
	// renderer wants, so the 8-digit literal owns the whole colour.
	return FLinearColor::FromSRGBColor(FColor(0xFF, 0xFF, 0xFF, 0x73));
}

/** One orbit guide as authored in a preset. */
USTRUCT(BlueprintType)
struct FOrbitPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName OrbitId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Normal = FVector::UpVector;
	/** Alpha is the line opacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor LineColor = SolarSystemOrbitLineColor();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="3")) int32 LineSegments = 256;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bDrawLines = true;
};

/** One glow shell as authored in a preset. Extent is the shell radius over the body radius. */
USTRUCT(BlueprintType)
struct FGlowPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Extent = 1.35f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Intensity = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Power = 2.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float InnerRatio = 0.7407f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FadeStrength = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bTintFromBodyColor = true;
};

/** One body of a preset: the central star or a planet. */
USTRUCT(BlueprintType)
struct FBodyPreset
{
	GENERATED_BODY()

	FBodyPreset();

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BodyId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float VisualRadius = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float CollisionRadius = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bIsStar = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGlowPreset Glow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FGlowPreset GlowHaze;
};

/** One planet of a preset. An empty OrbitId means the body has no orbit, as the star has none. */
USTRUCT(BlueprintType)
struct FPlanetPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) FBodyPreset Body;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName OrbitId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float InitialAngleDegrees = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float OrbitalSpeedDegreesPerSecond = 0.f;
};

UENUM(BlueprintType)
enum class EWorldBoundaryShape : uint8
{
	Sphere,
	Box
};

/** Inputs of the procedural generator; the shipped values equal the constants it used before presets. */
USTRUCT(BlueprintType)
struct FSolarSystemGeneratorDefaults
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<float> OrbitRadii;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FLinearColor> Palette;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float TiltMaxDegrees = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float VisualRadius = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StarRadius = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float WorldBoundary = 26000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EWorldBoundaryShape WorldBoundaryShape = EWorldBoundaryShape::Sphere;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 GeneratorVersion = 1;
};

/** Designer-facing solar system asset: generator inputs plus the authored orbits and planets. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USolarSystemPreset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	USolarSystemPreset();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator") FSolarSystemGeneratorDefaults GeneratorDefaults;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator") bool bUseProcedural = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Generator") int32 Seed = 12345;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") TArray<FOrbitPreset> Orbits;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") TArray<FPlanetPreset> Planets;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout") FBodyPreset CentralBody;
};
