#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBSettingsPanelWidget.h"
#include "SKKBSettingsPanelWidgetTestDouble.generated.h"

class USKKBAudioSettings;
class USKKBSettingLevelRowWidgetTestDouble;
class USKKBSettingRowWidgetTestDouble;

/** A settings panel with a widget tree built in C++: the tab row, the three pages of rows and Back; the settings are bare objects and the window mode is a flag. */
UCLASS()
class USKKBSettingsPanelWidgetTestDouble : public USKKBSettingsPanelWidget
{
	GENERATED_BODY()

public:
	using USKKBSettingsPanelWidget::Row_Tabs;
	using USKKBSettingsPanelWidget::Row_Fullscreen;
	using USKKBSettingsPanelWidget::Row_Quality;
	using USKKBSettingsPanelWidget::Row_FrameLimit;
	using USKKBSettingsPanelWidget::Row_VSync;
	using USKKBSettingsPanelWidget::Row_MotionBlur;
	using USKKBSettingsPanelWidget::Row_RoundTime;
	using USKKBSettingsPanelWidget::Row_InvertY;
	using USKKBSettingsPanelWidget::Row_Sensitivity;
	using USKKBSettingsPanelWidget::Row_MasterVolume;
	using USKKBSettingsPanelWidget::Row_BgmVolume;
	using USKKBSettingsPanelWidget::Row_SfxVolume;
	using USKKBSettingsPanelWidget::Switcher_Pages;
	using USKKBSettingsPanelWidget::Btn_Back;

	UPROPERTY() TObjectPtr<UFlightInputSettings> InputSettings;
	UPROPERTY() TObjectPtr<UFlightGraphicsSettings> GraphicsSettings;
	UPROPERTY() TObjectPtr<USKKBAudioSettings> AudioSettings;
	UPROPERTY() TObjectPtr<USKKBRoundTimeSettings> RoundTimeSettings;

	/** Stands in for the window mode, so a spec never changes the editor's window. */
	bool bFullscreen = false;

	/** Stands in for the focus: what IsFocusOnTabs answers, and the widget FocusWidget was last asked for. */
	bool bTabsFocused = false;
	UPROPERTY() TObjectPtr<UWidget> FocusedWidget;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	FReply PressKey(const FKey& Key, bool bRepeat = false);
	FReply ReleaseKey(const FKey& Key);

	USKKBSettingRowWidgetTestDouble* Option(USKKBSettingRowWidget* Row) const;
	USKKBSettingLevelRowWidgetTestDouble* Level(USKKBSettingLevelRowWidget* Row) const;

protected:
	virtual UFlightInputSettings* GetInputSettings() const override { return InputSettings; }
	virtual UFlightGraphicsSettings* GetGraphicsSettings() const override { return GraphicsSettings; }
	virtual USKKBAudioSettings* GetAudioSettings() const override { return AudioSettings; }
	virtual USKKBRoundTimeSettings* GetRoundTimeSettings() const override { return RoundTimeSettings; }
	virtual bool ReadFullscreen() const override { return bFullscreen; }
	virtual void WriteFullscreen(bool bInFullscreen) override { bFullscreen = bInFullscreen; }
	virtual bool IsFocusOnTabs() const override { return bTabsFocused; }
	virtual void FocusWidget(UWidget* Widget) override { FocusedWidget = Widget; }
};
