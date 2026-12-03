#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBPregameWidget.h"
#include "SKKBPregameWidgetTestDouble.generated.h"

/** A pregame with a widget tree built in C++: the two buttons and the content border. */
UCLASS()
class USKKBPregameWidgetTestDouble : public USKKBPregameWidget
{
	GENERATED_BODY()

public:
	using USKKBPregameWidget::Btn_Start;
	using USKKBPregameWidget::Btn_Back;
	using USKKBPregameWidget::Content;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	bool StartClickIsBound() const;
	bool BackClickIsBound() const;
};
