#pragma once

#include "CoreMinimal.h"
#include "Audio/SKKBBgmProfile.h"
#include "UI/Palette/ThemePaletteSettings.h"

/** For its scope, the project's BGM profile is a new empty profile. */
struct FSKKBBgmProfileTestGuard
{
	FSKKBBgmProfileTestGuard()
		: Profile(NewObject<USKKBBgmProfile>(GetTransientPackage()))
		, SettingsGuard(GetMutableDefault<UThemePaletteSettings>()->BgmProfile, TSoftObjectPtr<USKKBBgmProfile>(Profile))
	{
	}

	USKKBBgmProfile* Profile;

private:
	TGuardValue<TSoftObjectPtr<USKKBBgmProfile>> SettingsGuard;
};
