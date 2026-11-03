#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Flight/Control/ShipControlMode.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/Input/BindingCatalog.h"
#include "Flight/Input/KeyRebind.h"
#include "Flight/UI/FlightText.h"
#include "Flight/UI/PauseMenuInput.h"
#include "InputCoreTypes.h"
#include "PauseMenuWidget.generated.h"

class UFlightInputSettings;
class UGridPanel;
class UHorizontalBox;
class USizeBox;
class USlider;
class UTextBlock;

/** A key-table cell's button: remembers its mapping and reports clicks with itself. */
UCLASS()
class SEIKANKYUBIN_API UKeyCellButton : public UButton
{
	GENERATED_BODY()

public:
	FName Mapping;
	EBindingDevice Device = EBindingDevice::KeyboardMouse;
	TDelegate<void(UKeyCellButton*)> OnCellClicked;

	UFUNCTION()
	void HandleClicked() { OnCellClicked.ExecuteIfBound(this); }
};

/**
 * The pause menu: pick the control mode and the language, switch the key overlay, rebind the current mode's keys
 * and resume. Builds its widget tree in C++ (no widget Blueprint). Opened and closed by AFCSPlayerController.
 */
UCLASS()
class SEIKANKYUBIN_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call when the menu is shown: forgets presses and captures from before and refreshes it. */
	void OnOpened();

	/** Re-reads the ship's mode and the settings: highlights, key table and texts. Safe before the tree is built. */
	void Refresh();

	/**
	 * True while the pawn answers IFlightShipQuery with the prototype's control modes; a ship without them (the
	 * plugin ship) hides the mode, key overlay, invert and sensitivity rows, the key table and the reset button.
	 */
	UFUNCTION(BlueprintPure, Category = "Pause")
	bool ShowsControlModes() const;

	/**
	 * The widget to focus on open: the active mode's button when the control modes show, the active language's button
	 * when they are hidden (null before the tree is built).
	 */
	UWidget* GetInitialFocus() const;

	/**
	 * The key table as shown, one "label | keyboard/mouse | gamepad" line per row (empty before the tree is built, and
	 * while the table is hidden because the control modes are).
	 */
	UFUNCTION(BlueprintPure, Category = "Pause")
	FString GetTableText() const;

	/** True when the key table is taller than its box, so some rows are only reachable by scrolling (for the PIE smoke). */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	bool IsKeyTableClipped();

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
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UFUNCTION()
	void HandleOuterWildsClicked();

	UFUNCTION()
	void HandleJetClicked();

	UFUNCTION()
	void HandleDriveClicked();

	UFUNCTION()
	void HandleEnglishClicked();

	UFUNCTION()
	void HandleJapaneseClicked();

	UFUNCTION()
	void HandleOverlayClicked();

	UFUNCTION()
	void HandleFlightPitchClicked();

	UFUNCTION()
	void HandleFreeLookClicked();

	UFUNCTION()
	void HandleSensitivityChanged(float Value);

	UFUNCTION()
	void HandleSensitivityCommitted();

	UFUNCTION()
	void HandleGraphicsAutoClicked();

	UFUNCTION()
	void HandleGraphicsLowClicked();

	UFUNCTION()
	void HandleGraphicsMediumClicked();

	UFUNCTION()
	void HandleGraphicsHighClicked();

	UFUNCTION()
	void HandleResetClicked();

	UFUNCTION()
	void HandleResumeClicked();

	/** False for a click in the moment after a capture ended on a mouse button (see FClickGuard). */
	bool ClickAllowed() const;
	void Resume();
	void SelectMode(EShipControlMode Mode);
	void SelectLanguage(EFlightLanguage Language);
	void SelectGraphicsPreset(EFlightGraphicsPreset Preset);
	void BeginCapture(UKeyCellButton* Cell);
	void FinishCapture(const PauseMenuInput::FKeyCapture::FResult& Result, const FKey& Pressed);
	void BuildTable(EShipControlMode Mode);
	EShipControlMode CurrentMode() const;
	EFlightLanguage CurrentLanguage() const;
	UFlightInputSettings* GetSettings() const;
	UFlightGraphicsSettings* GetGraphicsSettings() const;
	UButton* MakeButton(const FString& Label, UTextBlock** OutLabel = nullptr);
	UTextBlock* MakeText(const FString& Text, int32 Size, const FLinearColor& Color = FLinearColor::White);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ModeCaption;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LanguageCaption;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OverlayCaption;

	UPROPERTY(Transient)
	TObjectPtr<UButton> OuterWildsButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> JetButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> DriveButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> EnglishButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> JapaneseButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> OverlayButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OverlayButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InvertCaption;

	/** Invert Y of the current mode (each mode has its own): lit while it is on. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> FlightPitchButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FlightPitchText;

	/** Invert Y of the Jet free look; shown in Jet mode only. */
	UPROPERTY(Transient)
	TObjectPtr<UButton> FreeLookButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FreeLookText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SensitivityCaption;

	UPROPERTY(Transient)
	TObjectPtr<USlider> SensitivitySlider;

	/** The multiplier as a number, "1.00×". */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SensitivityValue;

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
	TObjectPtr<UTextBlock> TableHeader;

	UPROPERTY(Transient)
	TObjectPtr<UGridPanel> KeyTable;

	/** The mode, key overlay, invert and sensitivity rows' boxes: hidden with their captions when the ship has no control modes. */
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ModeBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> OverlayBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> InvertBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SensitivityBox;

	/** The key table's size box: hidden with its header on a ship without control modes. */
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> TableBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> KeyboardMouseHeader;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GamepadHeader;

	/** One per key-table row. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> RowLabels;

	/** Two per key-table row: [2 * Row] keyboard/mouse, [2 * Row + 1] gamepad. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> CellTexts;

	/** Same layout as CellTexts; null for a fixed or empty cell. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UKeyCellButton>> CellButtons;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ResetButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResetText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResumeText;

	/** The rows KeyTable shows, and the mode they belong to. */
	TArray<FBindingMenuRow> TableRows;
	TOptional<EShipControlMode> TableMode;

	/** The last action's message (rebind, reserved key, reset); cleared when the mode or the language changes. */
	FString Hint;

	PauseMenuInput::FCloseKeyLatch CloseKeys;
	PauseMenuInput::FKeyCapture Capture;
	PauseMenuInput::FClickGuard Clicks;

	/** The slider moved since the last save: saved when the drag or the controller adjustment ends, or the menu closes. */
	bool bSensitivityUnsaved = false;
};
