#include "UI/Motion/SKKBMotionProfile.h"

#include "UI/Palette/ThemePaletteSettings.h"

float FSKKBMotionDurations::Get(ESKKBDurationToken Token) const
{
	return Token == ESKKBDurationToken::Medium ? Medium : Fast;
}

float FSKKBMotionEasing::Apply(float Share) const
{
	const float ClampedShare = FMath::Clamp(Share, 0.f, 1.f);
	return Function == ESKKBEasingFunction::EaseOut ? 1.f - FMath::Pow(1.f - ClampedShare, Exponent) : ClampedShare;
}

const FSKKBMotionEasing& FSKKBMotionEasings::Get(ESKKBEasingToken Token) const
{
	return Token == ESKKBEasingToken::Out ? Out : Linear;
}

const USKKBMotionProfile& USKKBMotionProfile::Get()
{
	const USKKBMotionProfile* Profile = GetDefault<UThemePaletteSettings>()->MotionProfile.LoadSynchronous();
	return Profile ? *Profile : *GetDefault<USKKBMotionProfile>();
}

float FSKKBTransition::GetSeconds(const USKKBMotionProfile& Profile) const
{
	return bOverrideSeconds ? OverrideSeconds : Profile.Duration.Get(Duration);
}

float FSKKBTransition::GetAlpha(const USKKBMotionProfile& Profile, float Share) const
{
	return Profile.Easing.Get(Easing).Apply(Share);
}
