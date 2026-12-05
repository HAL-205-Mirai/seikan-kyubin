#include "UI/Style/SKKBText.h"

#define LOCTEXT_NAMESPACE "SKKBText"

void USKKBText::SynchronizeProperties()
{
	FSlateFontInfo RoleFont = USKKBStyleProfile::Get().Type.Get(Role);
	if (FontSizeOverride > 0)
	{
		RoleFont.Size = FontSizeOverride;
	}
	SetFont(RoleFont);
	Super::SynchronizeProperties();
}

#if WITH_EDITOR
const FText USKKBText::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "SKKB");
}
#endif

#undef LOCTEXT_NAMESPACE
