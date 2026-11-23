#pragma once

#include "CoreMinimal.h"
#include "SKKBFlowButtonTestListener.generated.h"

/** Counts the On Clicked broadcasts of a button: a dynamic delegate needs a UFUNCTION target. */
UCLASS()
class USKKBFlowButtonTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnClicked()
	{
		++ClickCount;
	}

	int32 ClickCount = 0;
};
