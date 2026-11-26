#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ThemePaletteSettings.generated.h"

class UMaterialParameterCollection;
class USKKBStyleProfile;

UCLASS(Config=Game, defaultconfig, meta=(DisplayName="UI Style"))
class SEIKANKYUBIN_API UThemePaletteSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** The one style profile of the project; it names the default palette. */
	UPROPERTY(Config, EditAnywhere, Category="Style") TSoftObjectPtr<USKKBStyleProfile> StyleProfile;
	/** Each colour goes to the vector parameter of the same name; a name the collection lacks is skipped. */
	UPROPERTY(Config, EditAnywhere, Category="Palette") TSoftObjectPtr<UMaterialParameterCollection> TargetCollection;
};
