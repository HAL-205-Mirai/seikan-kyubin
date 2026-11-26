#include "UI/Style/SKKBStyleProfile.h"

#include "UI/Palette/ThemePaletteSettings.h"

float FSKKBStyleCorner::Get(ESKKBCornerSize Size) const
{
	switch (Size)
	{
	case ESKKBCornerSize::Small: return Small;
	case ESKKBCornerSize::Medium: return Medium;
	case ESKKBCornerSize::Large: return Large;
	// The plate material clamps a corner to half the plate's shorter side.
	case ESKKBCornerSize::Pill: return 999.f;
	default: return 0.f;
	}
}

float FSKKBStyleLine::Get(ESKKBLineWeight Weight) const
{
	switch (Weight)
	{
	case ESKKBLineWeight::Thin: return Thin;
	case ESKKBLineWeight::Strong: return Strong;
	default: return Regular;
	}
}

float FSKKBStyleLift::Get(ESKKBLift Lift) const
{
	switch (Lift)
	{
	case ESKKBLift::Pressed: return Pressed;
	case ESKKBLift::LockedSelected: return LockedSelected;
	case ESKKBLift::Panel: return Panel;
	case ESKKBLift::Selected: return Selected;
	default: return 0.f;
	}
}

const FSlateFontInfo& FSKKBStyleType::Get(ESKKBTextRole Role) const
{
	switch (Role)
	{
	case ESKKBTextRole::Subtitle: return Subtitle;
	case ESKKBTextRole::ActionLarge: return ActionLarge;
	case ESKKBTextRole::Action: return Action;
	case ESKKBTextRole::NumberLarge: return NumberLarge;
	case ESKKBTextRole::Number: return Number;
	case ESKKBTextRole::Tag: return Tag;
	case ESKKBTextRole::Key: return Key;
	case ESKKBTextRole::Hint: return Hint;
	case ESKKBTextRole::Headline: return Headline;
	default: return Display;
	}
}

const USKKBStyleProfile& USKKBStyleProfile::Get()
{
	const USKKBStyleProfile* Profile = GetDefault<UThemePaletteSettings>()->StyleProfile.LoadSynchronous();
	return Profile ? *Profile : *GetDefault<USKKBStyleProfile>();
}

float USKKBStyleProfile::GetLift(ESKKBLift Lift)
{
	return Get().Motion.Lift.Get(Lift);
}
