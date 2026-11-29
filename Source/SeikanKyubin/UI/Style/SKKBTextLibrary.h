#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SKKBTextLibrary.generated.h"

UCLASS()
class SEIKANKYUBIN_API USKKBTextLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** FDateTime::ToFormattedString: %a weekday, %b month, %e day, %H hour, %M minute; other characters are kept. */
	UFUNCTION(BlueprintPure, Category="Text")
	static FText FormatDateTime(const FDateTime& DateTime, const FString& Format);

	/** The score as the flight HUD writes it: floored, with thousands separators. */
	UFUNCTION(BlueprintPure, Category="Text")
	static FText FormatScore(double Score);
};
