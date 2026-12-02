#pragma once

#include "CoreMinimal.h"
#include "UI/Components/SKKBKeyHintWidget.h"
#include "SKKBKeyHintWidgetTestDouble.generated.h"

/** A key hint with a widget tree built in C++: a vertical box that holds the two texts. */
UCLASS()
class USKKBKeyHintWidgetTestDouble : public USKKBKeyHintWidget
{
	GENERATED_BODY()

public:
	using USKKBKeyHintWidget::Txt_Key;
	using USKKBKeyHintWidget::Txt_Hint;

	void Assemble();
	void RunPreConstruct() { NativePreConstruct(); }
};
