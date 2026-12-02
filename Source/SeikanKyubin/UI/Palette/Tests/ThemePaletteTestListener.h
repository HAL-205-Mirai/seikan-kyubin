#pragma once

#include "CoreMinimal.h"
#include "ThemePaletteTestListener.generated.h"

/** Counts the OnPaletteChanged broadcasts: a dynamic delegate needs a UFUNCTION target. */
UCLASS()
class UThemePaletteTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnPaletteChanged()
	{
		++BroadcastCount;
	}

	int32 BroadcastCount = 0;
};
