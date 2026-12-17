#include "UI/Style/SKKBTextLibrary.h"

#include "UI/Hud/SKKBHudFormat.h"

FText USKKBTextLibrary::FormatDateTime(const FDateTime& DateTime, const FString& Format)
{
	return FText::FromString(DateTime.ToFormattedString(*Format));
}

FText USKKBTextLibrary::FormatScore(double Score)
{
	return FText::FromString(FHudFormat::Score(static_cast<float>(Score)));
}
