#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBPregameWidget.h"
#include "SKKBPregameWidgetTestDouble.generated.h"

class UFlightInputSettings;
class USKKBSettingRowWidgetTestDouble;

/** A pregame with a widget tree built in C++: the two buttons, the setting row and the three reveal contents. */
UCLASS()
class USKKBPregameWidgetTestDouble : public USKKBPregameWidget
{
	GENERATED_BODY()

public:
	using USKKBPregameWidget::Btn_Start;
	using USKKBPregameWidget::Btn_Back;
	using USKKBPregameWidget::Row_InvertY;
	using USKKBPregameWidget::LeftContent;
	using USKKBPregameWidget::RightContent;
	using USKKBPregameWidget::Buttons;

	/** The settings the pregame reads and writes: a bare object, so no save slot is touched. */
	UPROPERTY() TObjectPtr<UFlightInputSettings> Settings;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	bool StartClickIsBound() const;
	bool BackClickIsBound() const;
	USKKBSettingRowWidgetTestDouble* GetRow() const;

protected:
	virtual UFlightInputSettings* GetInputSettings() const override { return Settings; }
};
