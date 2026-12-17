#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Flight/UI/PauseMenuInput.h"
#include "UI/Motion/SKKBMotionProfile.h"
#include "PauseMenuWidget.generated.h"

class UFlightInputSettings;
class USKKBButtonWidget;
class USKKBSettingRowWidget;

/**
 * The pause menu: the Y-axis and full screen rows, Resume and Quit. The layout is WBP_PauseMenu; this class holds the
 * logic. Opened and closed by ASKKBPlayerController.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The option of a row that means on (inverted, full screen); the other option means off. */
	static constexpr int32 OnOptionIndex = 0;
	static constexpr int32 OffOptionIndex = 1;

	/** Call when the menu is shown: forgets presses from before, starts the open guard and shows the current values. */
	void OnOpened();

	/** Call when the menu is dismissed: it stops taking clicks, fades out and then leaves the viewport. */
	void OnClosed();

	/** True from OnClosed until the next OnOpened. */
	bool IsClosing() const { return bClosing; }

	/** The widget to focus on open: the hit button of Resume. */
	UWidget* GetInitialFocus() const;

protected:
	/** The fade of the whole menu, in and out, in real time (the world is paused). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pause")
	FSKKBTransition Fade{ .Duration = ESKKBDurationToken::Medium, .Easing = ESKKBEasingToken::Out };

	UPROPERTY(BlueprintReadOnly, Category="Pause", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_InvertY;

	UPROPERTY(BlueprintReadOnly, Category="Pause", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_Fullscreen;

	UPROPERTY(BlueprintReadOnly, Category="Pause", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Resume;

	UPROPERTY(BlueprintReadOnly, Category="Pause", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Quit;

	/** The saved settings of the owning player; null without a local player or its subsystem. */
	virtual UFlightInputSettings* GetInputSettings() const;

	virtual bool ReadFullscreen() const;
	virtual void WriteFullscreen(bool bFullscreen);

	/** Moves the fade on by DeltaSeconds; a closing menu leaves the viewport at the end of it. */
	void AdvanceFade(float DeltaSeconds);

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleQuitClicked();

	UFUNCTION()
	void HandleInvertChanged(int32 NewIndex);

	UFUNCTION()
	void HandleFullscreenChanged(int32 NewIndex);

private:
	// Up and Down keep the column: the On options are above Resume, the Off options above Quit.
	UFUNCTION() UWidget* HandleInvertDown(EUINavigation Direction);
	UFUNCTION() UWidget* HandleFullscreenUp(EUINavigation Direction);
	UFUNCTION() UWidget* HandleFullscreenDown(EUINavigation Direction);
	UFUNCTION() UWidget* HandleResumeUp(EUINavigation Direction);
	UFUNCTION() UWidget* HandleQuitUp(EUINavigation Direction);

	void ShowCurrentValues();
	void ShowFade();

	/** Handles a click that must press nothing and keeps the focus in the menu. */
	FReply HandledOnResume() const;

	PauseMenuInput::FCloseKeyLatch CloseKeys;
	PauseMenuInput::FOpenGuard OpenGuard;

	/** The share of the fade that is shown: 0 is gone, 1 is fully shown. */
	float FadeShare = 0.f;
	bool bClosing = false;
};
