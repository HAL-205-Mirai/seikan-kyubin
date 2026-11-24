#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ThemePaletteSettings.generated.h"

class UMaterialParameterCollection;
class UThemePaletteAsset;

UCLASS(Config=Game, defaultconfig, meta=(DisplayName="Theme Palette"))
class SEIKANKYUBIN_API UThemePaletteSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Loaded by every game instance at start, and used without one (UMG designer, editor preview). */
	UPROPERTY(Config, EditAnywhere, Category="Palette") TSoftObjectPtr<UThemePaletteAsset> DefaultPalette;
	/** Each colour goes to the vector parameter of the same name; a name the collection lacks is skipped. */
	UPROPERTY(Config, EditAnywhere, Category="Palette") TSoftObjectPtr<UMaterialParameterCollection> TargetCollection;
};
