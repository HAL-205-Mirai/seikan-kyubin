#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ThemePaletteSettings.generated.h"

class UMaterialParameterCollection;
class USKKBBgmProfile;
class USKKBMotionProfile;
class USKKBSfxProfile;
class USKKBStyleProfile;
class USKKBUISoundProfile;

UCLASS(Config=Game, defaultconfig, meta=(DisplayName="UI Style"))
class SEIKANKYUBIN_API UThemePaletteSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** The one style profile of the project; it names the default palette. */
	UPROPERTY(Config, EditAnywhere, Category="Style") TSoftObjectPtr<USKKBStyleProfile> StyleProfile;
	/** The one motion profile of the project: duration and easing tokens. */
	UPROPERTY(Config, EditAnywhere, Category="Style") TSoftObjectPtr<USKKBMotionProfile> MotionProfile;
	/** The one UI sound profile of the project: the sound of each UI event. */
	UPROPERTY(Config, EditAnywhere, Category="Sound") TSoftObjectPtr<USKKBUISoundProfile> UISoundProfile;
	/** The one background music profile of the project: the track of each view. */
	UPROPERTY(Config, EditAnywhere, Category="Sound") TSoftObjectPtr<USKKBBgmProfile> BgmProfile;
	/** The one gameplay sound effect profile of the project: the sound of each gameplay event. */
	UPROPERTY(Config, EditAnywhere, Category="Sound") TSoftObjectPtr<USKKBSfxProfile> SfxProfile;
	/** Each colour goes to the vector parameter of the same name; a name the collection lacks is skipped. */
	UPROPERTY(Config, EditAnywhere, Category="Palette") TSoftObjectPtr<UMaterialParameterCollection> TargetCollection;
};
