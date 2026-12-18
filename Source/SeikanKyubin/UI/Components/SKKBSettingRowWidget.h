#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBSettingRowWidget.generated.h"

class UButton;
class UHorizontalBox;
class UTextBlock;
class USKKBSettingOptionWidget;
class USKKBRankingBadgeWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSKKBSettingRowValueChanged, int32, NewIndex);

/**
 * One setting with one focus stop: Left, Right and the pointer move the highlight, confirm and click select the highlighted option.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBSettingRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Row")
	FText Caption;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Row")
	TArray<FText> Options;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Row")
	TSubclassOf<USKKBSettingOptionWidget> OptionClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Row")
	float OptionGap = 8.f;

	/** Set by the owner through SetSelectedIndex. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Setting Row")
	int32 SelectedIndex = 0;

	/** Whether a player's change plays Confirm; false where the owner plays its own sound for the change. A pick of the selected option always plays Confirm. */
	bool bConfirmOnChange = true;

	/** Fires once per change by the player, never from SetSelectedIndex. */
	UPROPERTY(BlueprintAssignable, Category="Setting Row")
	FSKKBSettingRowValueChanged OnValueChanged;

	/** Clamps the index and shows it; does not broadcast. */
	UFUNCTION(BlueprintCallable, Category="Setting Row")
	void SetSelectedIndex(int32 NewIndex);

	void ShowRankingBadge(float DurationSeconds);

	/** The focus target, for a view that sets a navigation rule or a default focus. */
	UFUNCTION(BlueprintPure, Category="Setting Row")
	UButton* GetHit() const { return Hit; }

	/** For a custom navigation rule into the row: the focus that follows starts on this option, not on the selected one. */
	UWidget* EnterAt(int32 Index);

	int32 GetHighlightedIndex() const { return HighlightedIndex; }

protected:
	UPROPERTY(BlueprintReadOnly, Category="Setting Row", meta=(BindWidget))
	TObjectPtr<UButton> Hit;

	UPROPERTY(BlueprintReadOnly, Category="Setting Row", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Caption;

	UPROPERTY(BlueprintReadOnly, Category="Setting Row", meta=(BindWidget))
	TObjectPtr<UHorizontalBox> Box_Options;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

private:
	UPROPERTY(meta=(BindWidgetOptional))
	TObjectPtr<USKKBRankingBadgeWidget> RankingBadge;

	UFUNCTION() UWidget* HandleNavigateLeft(EUINavigation Direction);
	UFUNCTION() UWidget* HandleNavigateRight(EUINavigation Direction);
	UFUNCTION() void HandleHitPressed();
	UFUNCTION() void HandleHitReleased();
	UFUNCTION() void HandleHitClicked();

	void HandleOptionClicked(int32 Index);
	void HandleOptionHoverChanged(bool bInHovered, int32 Index);
	void MoveHighlight(int32 Step);
	void SelectByPlayer(int32 Index);
	void RebuildOptions();
	void ShowOptionStates();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USKKBSettingOptionWidget>> OptionWidgets;

	bool bFocused = false;
	bool bHovered = false;
	int32 HighlightedIndex = 0;
	/** Set by EnterAt and used up by the next focus. */
	TOptional<int32> EntryIndex;
};
