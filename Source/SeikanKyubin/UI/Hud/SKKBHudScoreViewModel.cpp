#include "UI/Hud/SKKBHudScoreViewModel.h"

void USKKBHudScoreViewModel::SetScore(double InScore)
{
	UE_MVVM_SET_PROPERTY_VALUE(Score, InScore);
}
