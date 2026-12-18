#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "SKKBPregameWidget.generated.h"

class UFlightInputSettings;
class USKKBButtonWidget;
class USKKBHeroButtonWidget;
class USKKBRankingBadgeWidget;
class USKKBRoundTimeSettings;
class USKKBSettingRowWidget;

/** The screen logic of the pregame: navigation between the two setting rows, Start and Back, the two actions and the saved settings. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBPregameWidget : public USKKBFlowViewWidget
{
	GENERATED_BODY()

public:
	/** The option of Row_InvertY that means the inverted pitch; the other option is the normal pitch. */
	static constexpr int32 InvertedOptionIndex = 0;
	static constexpr int32 NormalOptionIndex = 1;

	/** The view that Start goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pregame")
	FName ActionView = TEXT("gameplay");

	/** The view that Back goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pregame")
	FName BackView = TEXT("main");

	virtual UWidget* GetFlowDefaultFocus_Implementation() override;
	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<USKKBHeroButtonWidget> Btn_Start;

	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Back;

	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<USKKBRankingBadgeWidget> HeaderRankingBadge;

	/** Its options are USKKBRoundTimeSettings::MinuteOptions. */
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_RoundTime;

	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<USKKBSettingRowWidget> Row_InvertY;

	/** The content of the left tilt box. It fades, not the retainer around it. */
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<UWidget> LeftContent;

	/** The content of the right tilt box. It fades, not the retainer around it. */
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<UWidget> RightContent;

	/** The START and BACK column. */
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<UWidget> Buttons;

	virtual TArray<UWidget*> GetRevealContents() const override;

	/** The saved settings of the owning player; null without a local player or its subsystem. */
	virtual UFlightInputSettings* GetInputSettings() const;

	/** The saved round time of the game instance; null without one. */
	virtual USKKBRoundTimeSettings* GetRoundTimeSettings() const;

	virtual void NativeConstruct() override;

	/** Goes to the action view. */
	UFUNCTION()
	void HandleStartClicked();

	/** Goes to the back view. */
	UFUNCTION()
	void HandleBackClicked();

	/** Saves the round time the player chose; the round that Start begins reads it. */
	UFUNCTION()
	void HandleRoundTimeChanged(int32 NewIndex);

	/** Saves the inversion the player chose. */
	UFUNCTION()
	void HandleInvertChanged(int32 NewIndex);

private:
	void ShowSavedSettings();
};
