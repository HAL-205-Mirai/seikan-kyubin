#pragma once

#include "CoreMinimal.h"
#include "UI/Input/SKKBPadKeyWidget.h"
#include "SKKBPadKeyWidgetTestDouble.generated.h"

/** A pad key with a widget tree built in C++: an overlay that holds the frame and the key name. */
UCLASS()
class USKKBPadKeyWidgetTestDouble : public USKKBPadKeyWidget
{
	GENERATED_BODY()

public:
	using USKKBPadKeyWidget::Key;
	using USKKBPadKeyWidget::Normal;
	using USKKBPadKeyWidget::Active;
	using USKKBPadKeyWidget::TravelPx;
	using USKKBPadKeyWidget::Img_Frame;
	using USKKBPadKeyWidget::Txt_Key;

	void Assemble();
	void RunPreConstruct() { NativePreConstruct(); }
};
