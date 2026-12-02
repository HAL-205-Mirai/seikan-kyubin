#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Styling/SlateColor.h"
#include "ThemePaletteLibrary.generated.h"

UCLASS()
class SEIKANKYUBIN_API UThemePaletteLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The game instance's palette; without one (UMG designer, editor preview) the style profile's DefaultPalette. */
	UFUNCTION(BlueprintPure, Category="Palette", meta=(WorldContext="WorldContextObject"))
	static FLinearColor GetThemeColor(const UObject* WorldContextObject, FName Token);

	UFUNCTION(BlueprintPure, Category="Palette", meta=(WorldContext="WorldContextObject"))
	static FSlateColor GetThemeSlateColor(const UObject* WorldContextObject, FName Token);
};
