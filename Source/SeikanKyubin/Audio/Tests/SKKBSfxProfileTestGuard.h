#pragma once

#include "CoreMinimal.h"
#include "Audio/SKKBSfxProfile.h"
#include "UI/Palette/ThemePaletteSettings.h"

/** For its scope, the project's SFX profile is a new empty profile. */
struct FSKKBSfxProfileTestGuard
{
	FSKKBSfxProfileTestGuard()
		: Profile(NewObject<USKKBSfxProfile>(GetTransientPackage()))
		, SettingsGuard(GetMutableDefault<UThemePaletteSettings>()->SfxProfile, TSoftObjectPtr<USKKBSfxProfile>(Profile))
	{
	}

	USKKBSfxProfile* Profile;

private:
	TGuardValue<TSoftObjectPtr<USKKBSfxProfile>> SettingsGuard;
};
