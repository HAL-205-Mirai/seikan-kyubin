#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Components/SKKBSettingOptionMotion.h"
#include "SKKBSettingOptionWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DELEGATE(FSKKBSettingOptionClicked);
DECLARE_DELEGATE_OneParam(FSKKBSettingOptionHoverChanged, bool /*bHovered*/);

/**
 * One option plate of a setting row: a label, a selected state, an outline and a flash. It is not focusable; the row owns the focus.
 * Body scales about its centre; Btn_Hit is its unscaled sibling, so the hit rectangle stays the same.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBSettingOptionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	FSKKBSettingOptionClicked OnClicked;
	FSKKBSettingOptionHoverChanged OnHoverChanged;

	void SetLabel(FText InLabel);

	/** Tells Active or Default at once to every SKKB Box in this widget's own tree. */
	void SetSelected(bool bInSelected);

	void SetOutlined(bool bOutlined);

	/** Fills the plate pink with the Active label colour and holds it compressed until the release or the cancel. */
	void PlayPressed();

	/** The rebound after a press, in the option's own colour. */
	void PlayReleased();

	void CancelPress();

protected:
	UPROPERTY(BlueprintReadOnly, Category="Setting Option", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Label;

	UPROPERTY(BlueprintReadOnly, Category="Setting Option", meta=(BindWidget))
	TObjectPtr<UButton> Btn_Hit;

	UPROPERTY(BlueprintReadOnly, Category="Setting Option", meta=(BindWidget))
	TObjectPtr<UWidget> Body;

	UPROPERTY(BlueprintReadOnly, Category="Setting Option", meta=(BindWidget))
	TObjectPtr<UWidget> Outline;

	UPROPERTY(BlueprintReadOnly, Category="Setting Option", meta=(BindWidget))
	TObjectPtr<UWidget> Flash;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Setting Option")
	FSKKBSettingOptionMotion Motion;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandleHitPressed();
	UFUNCTION() void HandleHitReleased();
	UFUNCTION() void HandleHitClicked();
	UFUNCTION() void HandleHitHovered();
	UFUNCTION() void HandleHitUnhovered();

	void ApplyMotion();
	void ApplyPlateState();

	bool bSelected = false;
	bool bPressed = false;
	bool bPressCancelled = false;
};
