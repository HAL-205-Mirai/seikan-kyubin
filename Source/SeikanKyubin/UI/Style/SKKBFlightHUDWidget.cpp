#include "UI/Style/SKKBFlightHUDWidget.h"

#include "Audio/SKKBHudSfx.h"
#include "Audio/SKKBSfx.h"
#include "Audio/SKKBSfxProfile.h"
#include "UI/Style/SKKBStyleProfile.h"

DEFINE_LOG_CATEGORY_STATIC(LogSKKBHudFont, Log, All);

namespace
{
	TOptional<ESKKBTextRole> FindTextRole(FName Role)
	{
		if (Role.IsNone())
		{
			return {};
		}
		const int64 Value = StaticEnum<ESKKBTextRole>()->GetValueByName(Role);
		if (Value == INDEX_NONE)
		{
			static TSet<FName> WarnedRoles;
			bool bAlreadyWarned = false;
			WarnedRoles.Add(Role, &bAlreadyWarned);
			UE_CLOG(!bAlreadyWarned, LogSKKBHudFont, Warning, TEXT("HUD font role '%s' is not a text role of the style profile; using the HUD font."), *Role.ToString());
			return {};
		}
		return ESKKBTextRole(Value);
	}
}

FSlateFontInfo USKKBFlightHUDWidget::WithRoleFace(FSlateFontInfo FontInfo, FName Role) const
{
	const TOptional<ESKKBTextRole> TextRole = FindTextRole(Role);
	if (!TextRole)
	{
		return Super::WithRoleFace(MoveTemp(FontInfo), Role);
	}
	const FSlateFontInfo& RoleFont = USKKBStyleProfile::Get().Type.Get(*TextRole);
	FontInfo.FontObject = RoleFont.FontObject;
	FontInfo.CompositeFont = RoleFont.CompositeFont;
	FontInfo.TypefaceFontName = RoleFont.TypefaceFontName;
	return FontInfo;
}

void USKKBFlightHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	OnSoundRequested.AddUObject(this, &USKKBFlightHUDWidget::PlayHudSound);
}

void USKKBFlightHUDWidget::PlayHudSound(EHudSound Sound) const
{
	const FSKKBHudSfxSlot Found = SKKBHudSfx::FindSlot(USKKBSfxProfile::Get(), Sound);
	SKKBSfx::Play(this, Found.Slot, Found.Id);
}

TArray<FName> USKKBFlightHUDWidget::GetFontRoleNames()
{
	const UEnum* const Roles = StaticEnum<ESKKBTextRole>();
	TArray<FName> Names = { NAME_None };
	for (int32 Index = 0; Index < Roles->NumEnums() - 1; ++Index)
	{
		Names.Add(FName(Roles->GetNameStringByIndex(Index)));
	}
	return Names;
}
