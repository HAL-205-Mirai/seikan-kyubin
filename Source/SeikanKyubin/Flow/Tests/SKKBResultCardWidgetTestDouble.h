#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBResultCardWidget.h"
#include "SKKBResultCardWidgetTestDouble.generated.h"

/** A result card with a widget tree built in C++: the three stamped texts and the three coloured images. */
UCLASS()
class USKKBResultCardWidgetTestDouble : public USKKBResultCardWidget
{
	GENERATED_BODY()

public:
	using USKKBResultCardWidget::Txt_DateValue;
	using USKKBResultCardWidget::Txt_TimeValue;
	using USKKBResultCardWidget::Txt_SlipValue;
	using USKKBResultCardWidget::Txt_ScoreValue;
	using USKKBResultCardWidget::Img_Barcode;
	using USKKBResultCardWidget::Img_Qr;
	using USKKBResultCardWidget::Img_TearLine;

	void Assemble();
	void RunPreConstruct() { NativePreConstruct(); }
};
