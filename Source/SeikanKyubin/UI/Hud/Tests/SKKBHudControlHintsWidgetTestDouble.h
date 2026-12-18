#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/SKKBHudControlHintsWidget.h"
#include "SKKBHudControlHintsWidgetTestDouble.generated.h"

/** Control hints with a vertical box for Rows, built in C++. */
UCLASS()
class USKKBHudControlHintsWidgetTestDouble : public USKKBHudControlHintsWidget
{
	GENERATED_BODY()

public:
	void Assemble();
	UPanelWidget* GetRows() const { return Rows; }
};
