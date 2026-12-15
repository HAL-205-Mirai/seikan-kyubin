#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ThemePaletteAsset.generated.h"

UENUM(BlueprintType)
enum class EThemeTokenRule : uint8
{
	Same,
	SetLightness,
	SetAlpha,
	Mix,
};

/** The base colours of a palette. The name of a field is the name of the colour. */
USTRUCT(BlueprintType)
struct FThemeSwatches
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Accent = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Sub = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Pop = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Sel = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Bg = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Ink = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Ok = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Warn = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FThemeToken
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") EThemeTokenRule Rule = EThemeTokenRule::Same;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette", meta=(GetOptions="GetTokenNameOptions")) FName From;
	/** SetLightness: the HSL lightness. SetAlpha: the alpha. Mix: the weight of MixWith. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") float Amount = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette",
		meta=(GetOptions="GetTokenNameOptions", EditCondition="Rule == EThemeTokenRule::Mix", EditConditionHides)) FName MixWith;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette", meta=(InlineEditConditionToggle)) bool bOverride = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette", meta=(EditCondition="bOverride")) FLinearColor Override = FLinearColor::White;
};

/**
 * The colours derived from the swatches. The name of a field is the name of the colour.
 * Resolved in the order of the fields: a token names a swatch or an earlier token.
 */
USTRUCT(BlueprintType)
struct FThemeTokens
{
	GENERATED_BODY()

	/** The one surface colour; the other surface colours derive from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Plate;
	/** The surface of what cannot be used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Disabled;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Line;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Dim;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken World;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken OnAccent;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken SelInk;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Sky;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Floor;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Haze;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Glow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken SelGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken LockGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken LineFrom;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken LineTo;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Glass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Hair;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken LockSel;
	/** The fill of a card that holds text and icons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Card;
	/** The HUD's off-white surface (MISSION bar paper); pure white is never used on the HUD. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeToken Paper;
};

/** One palette: the base colours and the colours derived from them. Every palette has the same colours. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UThemePaletteAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeSwatches Swatches;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FThemeTokens Tokens;

	/** Every swatch and token by name, in linear colour. A token whose source is missing is left out. */
	UFUNCTION(BlueprintCallable, Category="Palette") TMap<FName, FLinearColor> Resolve() const;

	// A dropdown cannot see its own field, so this lists every name; IsDataValid rejects a later one.
	UFUNCTION() TArray<FName> GetTokenNameOptions() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};

namespace ThemePaletteColor
{
	/** CSS HSL of sRGB-encoded channels: hue in degrees, saturation and lightness in [0, 1]. */
	SEIKANKYUBIN_API FVector3f SrgbToHsl(const FLinearColor& Srgb);
	/** sRGB-encoded channels of a CSS HSL colour, alpha 1. */
	SEIKANKYUBIN_API FLinearColor HslToSrgb(const FVector3f& Hsl);
	/** Magenta for a token not in Colors, with one warning per token name. */
	SEIKANKYUBIN_API FLinearColor GetOrMagenta(const TMap<FName, FLinearColor>& Colors, FName Token);
}
