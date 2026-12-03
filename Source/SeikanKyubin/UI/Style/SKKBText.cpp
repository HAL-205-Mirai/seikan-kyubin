#include "UI/Style/SKKBText.h"

#define LOCTEXT_NAMESPACE "SKKBText"

void USKKBText::SynchronizeProperties()
{
	SetFont(USKKBStyleProfile::Get().Type.Get(Role));
	Super::SynchronizeProperties();
}

#if WITH_EDITOR
const FText USKKBText::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "SKKB");
}
#endif

#undef LOCTEXT_NAMESPACE
