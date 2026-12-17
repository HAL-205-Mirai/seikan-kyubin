#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "Record/SKKBRecordTypes.h"
#include "UI/Motion/SKKBMotionProfile.h"
#include "UI/Style/SKKBStyleProfile.h"
#include "SKKBMainMenuWidget.generated.h"

class UButton;
class USKKBBox;
class USKKBButtonWidget;
class USKKBCreditPanelWidget;
class USKKBHeroButtonWidget;
class USKKBRecordSubsystem;
class USKKBSettingsPanelWidget;
class UTextBlock;
class UViewFlowTiltBox;
class UWidgetSwitcher;

/**
 * The screen logic of the main menu: navigation, the Start, Setting and Exit actions, the settings page that replaces the buttons and the title,
 * the fill and reveal cues of the flow and the lift of the title.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBMainMenuWidget : public USKKBFlowViewWidget
{
	GENERATED_BODY()

public:
	/** The view that Start goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FName ActionView = TEXT("pregame");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	ESKKBElevation TitleElevation = ESKKBElevation::High;

	/** The fade out of the old page, and again the fade in of the new one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu")
	FSKKBTransition PageFade;

	virtual void SetFlowFill_Implementation(FName Target, float Progress) override;
	virtual UWidget* GetFlowDefaultFocus_Implementation() override;
	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBHeroButtonWidget> Btn_Start;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Setting;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Exit;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBBox> Box_Title;

	/** Page 0 is the title, page 1 the settings title. */
	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<UWidgetSwitcher> Switcher_Title;

	/** Page 0 is the buttons, page 1 the settings page. */
	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<UWidgetSwitcher> Switcher_Deck;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBSettingsPanelWidget> Panel_Settings;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBCreditPanelWidget> Panel_Credit;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Credit;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<UViewFlowTiltBox> TiltBox;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<UWidget> TiltContent;

	/** Bottom-left corner: the project version and the online suffix. */
	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Version;

	virtual TArray<UWidget*> GetRevealContents() const override { return { TiltContent }; }

	/** The version text with its online suffix; the record subsystem's state changes rewrite it. */
	void UpdateVersionText();

	/** Test seam: the owning game instance's record subsystem; null without one. */
	virtual USKKBRecordSubsystem* FindRecordSubsystem() const;

	/** Test seam for the suffix: true only while the record client is Online. */
	virtual bool IsRecordOnline() const;

	/** Moves the page fade on by DeltaSeconds; the pages change when the old one is gone. */
	void AdvancePageFade(float DeltaSeconds);

	bool IsPageFading() const { return TargetPage != GetShownPage() || PageShare < 1.f; }

	/** Ends the game. */
	virtual void QuitGame();

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION()
	void HandleOnlineStateChanged(ESKKBOnlineState State);

	/** Goes to the action view. */
	UFUNCTION()
	void HandleStartClicked();

	/** Fades to the settings page. */
	UFUNCTION()
	void HandleSettingClicked();

	/** Fades to the credit page. */
	UFUNCTION()
	void HandleCreditClicked();

	UFUNCTION()
	void HandleExitClicked();

private:
	void HandleSettingsBack();
	void HandleCreditBack();

	void BindRecordSubsystem();
	void UnbindRecordSubsystem();

	/** Starts the fade to the buttons (page 0) or the settings page (page 1); nothing can be clicked until it ends. */
	void FadeToPage(int32 Page);

	/** Shows the page of both switchers at once, without a fade. */
	void ShowPage(int32 Page);

	void SetPageShare(float Share);

	int32 GetShownPage() const;

	int32 TargetPage = 0;

	/** The share of the shown page's fade: 0 is gone, 1 is fully shown. */
	float PageShare = 1.f;

	TWeakObjectPtr<USKKBRecordSubsystem> BoundRecord;
};
