#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/UI/FlightText.h"
#include "Flight/UI/PauseMenuInput.h"
#include "InputCoreTypes.h"
#include "PauseMenuWidget.generated.h"

class UFlightInputSettings;
class UTextBlock;

/**
 * The pause menu: choose the language and the graphics quality, then resume. Builds its widget tree in C++
 * (no widget Blueprint). Opened and closed by ASKKBPlayerController.
 */
UCLASS()
class SEIKANKYUBIN_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call when the menu is shown: forgets presses from before and refreshes it. */
	void OnOpened();

	/** Re-reads the settings: highlights and texts. Safe before the tree is built. */
	void Refresh();

	/** The widget to focus on open: the active language's button (null before the tree is built). */
	UWidget* GetInitialFocus() const;

	/** The label of the menu button the owning player has focused, or "" when focus is elsewhere (for the PIE smoke). */
	UFUNCTION(BlueprintPure, Category = "Pause")
	FString GetFocusedLabel() const;

	/**
	 * Presses the d-pad button for Direction (Up / Down / Left / Right) as the owning player, through Slate's input
	 * pipeline, and returns GetFocusedLabel() afterwards (for the PIE smoke).
	 */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	FString NavigateFocus(EUINavigation Direction);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION()
	void HandleEnglishClicked();

	UFUNCTION()
	void HandleJapaneseClicked();

	UFUNCTION()
	void HandleGraphicsAutoClicked();

	UFUNCTION()
	void HandleGraphicsLowClicked();

	UFUNCTION()
	void HandleGraphicsMediumClicked();

	UFUNCTION()
	void HandleGraphicsHighClicked();

	UFUNCTION()
	void HandleResumeClicked();

	void Resume();
	void SelectLanguage(EFlightLanguage Language);
	void SelectGraphicsPreset(EFlightGraphicsPreset Preset);
	EFlightLanguage CurrentLanguage() const;
	UFlightInputSettings* GetSettings() const;
	UFlightGraphicsSettings* GetGraphicsSettings() const;
	UButton* MakeButton(const FString& Label, UTextBlock** OutLabel = nullptr);
	UTextBlock* MakeText(const FString& Text, int32 Size, const FLinearColor& Color = FLinearColor::White);

	/** Restores the tracked button's frame and tracks Button, whose frame takes the focus colour; nullptr restores and tracks nothing. */
	void SetFocusedButton(UButton* Button);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LanguageCaption;

	UPROPERTY(Transient)
	TObjectPtr<UButton> EnglishButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> JapaneseButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GraphicsCaption;

	UPROPERTY(Transient)
	TObjectPtr<UButton> GraphicsAutoButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> GraphicsLowButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> GraphicsMediumButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> GraphicsHighButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GraphicsAutoText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GraphicsLowText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GraphicsMediumText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GraphicsHighText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResumeText;

	TWeakObjectPtr<UButton> FocusedButton;

	PauseMenuInput::FCloseKeyLatch CloseKeys;
};
