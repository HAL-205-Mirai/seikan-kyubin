#pragma once

#include "CoreMinimal.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Style/SKKBStyleProfile.h"

/** For its scope, the project's style profile is a new profile with this default palette. */
struct FSKKBStyleProfileTestGuard
{
	explicit FSKKBStyleProfileTestGuard(UThemePaletteAsset* DefaultPalette)
		: Profile(NewObject<USKKBStyleProfile>(GetTransientPackage()))
		, SettingsGuard(GetMutableDefault<UThemePaletteSettings>()->StyleProfile, TSoftObjectPtr<USKKBStyleProfile>(Profile))
	{
		Profile->DefaultPalette = DefaultPalette;
	}

	USKKBStyleProfile* Profile;

private:
	TGuardValue<TSoftObjectPtr<USKKBStyleProfile>> SettingsGuard;
};
