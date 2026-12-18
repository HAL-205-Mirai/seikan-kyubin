#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/SKKBHudShiftCardWidget.h"
#include "SKKBHudShiftCardWidgetTestDouble.generated.h"

/** A shift card with no widget tree: every part is optional, so Apply runs on its own. */
UCLASS()
class USKKBHudShiftCardWidgetTestDouble : public USKKBHudShiftCardWidget
{
	GENERATED_BODY()

public:
	void SetFooterAndGuide(UWidget* InFooter, UWidget* InGuide)
	{
		Footer = InFooter;
		Guide = InGuide;
	}

	void RunPreConstruct() { NativePreConstruct(); }
};
