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

USTRUCT(BlueprintType)
struct FThemeSwatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FName Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FLinearColor Color = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FThemeToken
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") FName Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") EThemeTokenRule Rule = EThemeTokenRule::Same;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette", meta=(GetOptions="GetTokenNameOptions")) FName From;
	/** SetLightness: the HSL lightness. SetAlpha: the alpha. Mix: the weight of MixWith. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") float Amount = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette",
		meta=(GetOptions="GetTokenNameOptions", EditCondition="Rule == EThemeTokenRule::Mix", EditConditionHides)) FName MixWith;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette", meta=(InlineEditConditionToggle)) bool bOverride = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette", meta=(EditCondition="bOverride")) FLinearColor Override = FLinearColor::White;
};

/** Named base colours and the tokens derived from them; the names are data, not code. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UThemePaletteAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") TArray<FThemeSwatch> Swatches;
	/** Resolved in list order: a token names a swatch or an earlier token. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") TArray<FThemeToken> Tokens;

	/** Every swatch and token by name, in linear colour. A token whose source is missing is left out. */
	UFUNCTION(BlueprintCallable, Category="Palette") TMap<FName, FLinearColor> Resolve() const;

	// A dropdown cannot see its own array entry, so this lists every name; IsDataValid rejects a later one.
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
