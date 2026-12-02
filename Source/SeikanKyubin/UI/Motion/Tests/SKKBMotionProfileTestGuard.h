#pragma once

#include "CoreMinimal.h"
#include "UI/Motion/SKKBMotionProfile.h"
#include "UI/Palette/ThemePaletteSettings.h"

/** For its scope, the project's motion profile is a new profile with the defaults of the class. */
struct FSKKBMotionProfileTestGuard
{
	FSKKBMotionProfileTestGuard()
		: Profile(NewObject<USKKBMotionProfile>(GetTransientPackage()))
		, SettingsGuard(GetMutableDefault<UThemePaletteSettings>()->MotionProfile, TSoftObjectPtr<USKKBMotionProfile>(Profile))
	{
	}

	USKKBMotionProfile* Profile;

private:
	TGuardValue<TSoftObjectPtr<USKKBMotionProfile>> SettingsGuard;
};
