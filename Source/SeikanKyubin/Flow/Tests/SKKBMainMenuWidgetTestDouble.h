#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBMainMenuWidget.h"
#include "Flow/Tests/SKKBSettingsPanelWidgetTestDouble.h"
#include "SKKBMainMenuWidgetTestDouble.generated.h"

/** A main menu with a widget tree built in C++: the title box, the three buttons, the two switchers with the settings panel, the tilt box and the content border. */
UCLASS()
class USKKBMainMenuWidgetTestDouble : public USKKBMainMenuWidget
{
	GENERATED_BODY()

public:
	using USKKBMainMenuWidget::Btn_Start;
	using USKKBMainMenuWidget::Btn_Setting;
	using USKKBMainMenuWidget::Btn_Exit;
	using USKKBMainMenuWidget::Box_Title;
	using USKKBMainMenuWidget::Switcher_Title;
	using USKKBMainMenuWidget::Switcher_Deck;
	using USKKBMainMenuWidget::Panel_Settings;
	using USKKBMainMenuWidget::TiltBox;
	using USKKBMainMenuWidget::TiltContent;

	using USKKBMainMenuWidget::AdvancePageFade;
	using USKKBMainMenuWidget::IsPageFading;

	/** Runs the page fade to its end: the old page out, the new page in. */
	void FinishPageFade()
	{
		AdvancePageFade(10.f);
		AdvancePageFade(10.f);
	}

	/** What the menu asked to focus last, and how often it asked to quit: the editor keeps its focus and its session. */
	UPROPERTY() TObjectPtr<UWidget> FocusedWidget;
	int32 QuitCount = 0;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	bool StartClickIsBound() const;
	USKKBSettingsPanelWidgetTestDouble* GetPanel() const;

protected:
	virtual bool FocusFlowWidget(UWidget* Widget) override
	{
		FocusedWidget = Widget;
		return true;
	}

	virtual void QuitGame() override { ++QuitCount; }
};
