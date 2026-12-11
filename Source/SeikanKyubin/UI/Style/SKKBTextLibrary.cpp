#include "UI/Style/SKKBTextLibrary.h"

FText USKKBTextLibrary::FormatDateTime(const FDateTime& DateTime, const FString& Format)
{
	return FText::FromString(DateTime.ToFormattedString(*Format));
}
