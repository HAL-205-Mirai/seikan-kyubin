#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBMainMenuWidget.h"
#include "SKKBMainMenuWidgetTestDouble.generated.h"

/** A main menu with a widget tree built in C++: the title box, the five buttons, the tilt box and the content border. */
UCLASS()
class USKKBMainMenuWidgetTestDouble : public USKKBMainMenuWidget
{
	GENERATED_BODY()

public:
	using USKKBMainMenuWidget::Btn_Start;
	using USKKBMainMenuWidget::Btn_Tutorial;
	using USKKBMainMenuWidget::Btn_Data;
	using USKKBMainMenuWidget::Btn_Setting;
	using USKKBMainMenuWidget::Btn_Exit;
	using USKKBMainMenuWidget::Box_Title;
	using USKKBMainMenuWidget::TiltBox;
	using USKKBMainMenuWidget::TiltContent;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	bool StartClickIsBound() const;
};
