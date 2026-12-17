#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "SKKBSettingsPanelWidget.generated.h"

class UButton;
class UFlightInputSettings;
class UWidgetSwitcher;
class USKKBAudioSettings;
class USKKBButtonWidget;
class USKKBRoundTimeSettings;
class USKKBSettingLevelRowWidget;
class USKKBSettingRowWidget;

/**
 * The settings page of the main menu: a tab row and three pages (graphics, gameplay, audio) of setting rows, and Back. The layout is
 * WBP_SettingsPanel; this class holds the navigation, the tab switching and the reading and writing of the settings.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBSettingsPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 TabCount = 3;

	/** The option of a row that means on (full screen, vertical sync, motion blur, inverted); the other option means off. */
	static constexpr int32 OnOptionIndex = 0;
	static constexpr int32 OffOptionIndex = 1;

	/** The options of Row_FrameLimit, in order: frames per second, 0 = no limit. */
	static constexpr int32 FrameLimitOptions[] = { 30, 60, 120, 0 };

	/** The frame limit of an option; the default limit for an index outside the options. */
	static int32 FrameLimitForIndex(int32 Index);

	/** The option of a frame limit; the option of the default limit for a value that is not offered. */
	static int32 IndexForFrameLimit(int32 FrameLimit);

	/** Esc and the gamepad B ask to go back; P and the Menu button do not. */
	static bool IsBackKey(const FKey& Key);

	/** The tab to go to from Tab by a step of -1 or +1; wraps. */
	static int32 NextTab(int32 Tab, int32 Direction);

	/** Fires on Btn_Back and on the release of a back key. */
	FSimpleMulticastDelegate OnBackRequested;

	/** Call when the page is shown: shows the first tab and the current values. */
	void OnOpened();

	/** The widget to focus when the page is shown: the hit button of the first row of the shown tab. */
	UWidget* GetInitialFocus() const;

	int32 GetShownTab() const { return ShownTab; }

protected:
	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_Tabs;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_Fullscreen;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_Quality;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_FrameLimit;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_VSync;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_MotionBlur;

	/** Its options are USKKBRoundTimeSettings::MinuteOptions. */
	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_RoundTime;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_InvertY;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingLevelRowWidget> Row_Sensitivity;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingLevelRowWidget> Row_MasterVolume;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingLevelRowWidget> Row_BgmVolume;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBSettingLevelRowWidget> Row_SfxVolume;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<UWidgetSwitcher> Switcher_Pages;

	UPROPERTY(BlueprintReadOnly, Category="Settings Panel", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Back;

	/** The settings of the owning player and of the game instance; null without them. */
	virtual UFlightInputSettings* GetInputSettings() const;
	virtual UFlightGraphicsSettings* GetGraphicsSettings() const;
	virtual USKKBAudioSettings* GetAudioSettings() const;
	virtual USKKBRoundTimeSettings* GetRoundTimeSettings() const;

	virtual bool ReadFullscreen() const;
	virtual void WriteFullscreen(bool bFullscreen);

	/** True while the tab row has the focus. */
	virtual bool IsFocusOnTabs() const;
	virtual void FocusWidget(UWidget* Widget);

	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION() void HandleTabChanged(int32 NewIndex);
	UFUNCTION() void HandleBackClicked();
	UFUNCTION() void HandleFullscreenChanged(int32 NewIndex);
	UFUNCTION() void HandleQualityChanged(int32 NewIndex);
	UFUNCTION() void HandleFrameLimitChanged(int32 NewIndex);
	UFUNCTION() void HandleVSyncChanged(int32 NewIndex);
	UFUNCTION() void HandleMotionBlurChanged(int32 NewIndex);
	UFUNCTION() void HandleRoundTimeChanged(int32 NewIndex);
	UFUNCTION() void HandleInvertChanged(int32 NewIndex);
	UFUNCTION() void HandleSensitivityChanged(int32 NewValue);
	UFUNCTION() void HandleMasterVolumeChanged(int32 NewValue);
	UFUNCTION() void HandleBgmVolumeChanged(int32 NewValue);
	UFUNCTION() void HandleSfxVolumeChanged(int32 NewValue);

private:
	UFUNCTION() UWidget* HandleTabsDown(EUINavigation Direction);
	UFUNCTION() UWidget* HandleBackUp(EUINavigation Direction);

	/** The hit buttons of the rows of a tab, top to bottom. */
	TArray<UButton*> RowHitsOf(int32 Tab) const;

	void ConstructNavigation();
	void ShowTab(int32 Tab);
	void ShowCurrentValues();
	void MoveToTab(int32 Direction);

	int32 ShownTab = 0;
	/** The back key whose press the panel saw; it acts on its release. */
	FKey PressedBackKey;
};
