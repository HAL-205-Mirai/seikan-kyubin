#include "Audio/SKKBBgmProfile.h"

#include "UI/Palette/ThemePaletteSettings.h"

float FSKKBBgmTrack::CrossfadeSecondsFor(float DurationSeconds) const
{
	return Loop == ESKKBBgmLoop::Crossfade ? FMath::Clamp(LoopCrossfadeSeconds, 0.f, FMath::Max(DurationSeconds, 0.f) * 0.5f) : 0.f;
}

bool FSKKBBgmTrack::ShouldStartNextPass(float PlaybackPercent, float DurationSeconds) const
{
	const float CrossfadeSeconds = CrossfadeSecondsFor(DurationSeconds);
	return CrossfadeSeconds > 0.f && PlaybackPercent * DurationSeconds >= DurationSeconds - CrossfadeSeconds;
}

const USKKBBgmProfile& USKKBBgmProfile::Get()
{
	const USKKBBgmProfile* Profile = GetDefault<UThemePaletteSettings>()->BgmProfile.LoadSynchronous();
	return Profile ? *Profile : *GetDefault<USKKBBgmProfile>();
}
