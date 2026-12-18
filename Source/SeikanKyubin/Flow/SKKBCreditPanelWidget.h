#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBCreditPanelWidget.generated.h"

class UScrollBox;
class USKKBButtonWidget;
struct FSKKBPadState;

/** The WBP owns the credits and layout. This panel handles scrolling and Back. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBCreditPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Esc and the gamepad B ask to go back; P and the Menu button do not. */
	static bool IsBackKey(const FKey& Key);

	/** Fires on Btn_Back and on the release of a back key. */
	FSimpleMulticastDelegate OnBackRequested;

	/** Call when the page is shown: shows the first line of the text. */
	void OnOpened();

	/** The widget to focus when the page is shown: the hit button of Back. */
	UWidget* GetInitialFocus() const;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Credit Panel", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Back;

	UPROPERTY(BlueprintReadOnly, Category="Credit Panel", meta=(BindWidgetOptional))
	TObjectPtr<UScrollBox> Scroll_Body;

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	void ScrollFromPad(const FSKKBPadState& Pad, float DeltaSeconds);
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;

	UFUNCTION() void HandleBackClicked();

private:
	void ScrollBy(float Delta);
	float ScrollCooldownS = 0.f;

	/** The back key whose press the panel saw; it acts on its release. */
	FKey PressedBackKey;
};
