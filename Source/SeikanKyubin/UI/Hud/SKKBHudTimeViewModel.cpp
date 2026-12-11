#include "UI/Hud/SKKBHudTimeViewModel.h"

void USKKBHudTimeViewModel::SetTimeLeftS(float InTimeLeftS)
{
	const int32 ShownSeconds = FMath::Max(0, FMath::CeilToInt(InTimeLeftS));
	if (ShownSeconds == LastShownSeconds)
	{
		return;
	}
	LastShownSeconds = ShownSeconds;
	UE_MVVM_SET_PROPERTY_VALUE(TimeText, FText::FromString(FString::Printf(TEXT("%02d:%02d"), ShownSeconds / 60, ShownSeconds % 60)));
}
