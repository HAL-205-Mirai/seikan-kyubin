#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "SKKBResultWidget.generated.h"

class USKKBButtonWidget;
class USKKBResultCardWidget;

/** The screen logic of the result: the action back out of the screen, and the card's time stamp when the reveal starts. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBResultWidget : public USKKBFlowViewWidget
{
	GENERATED_BODY()

public:
	/** The view that the action goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Result")
	FName ActionView = TEXT("main");

	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;
	virtual UWidget* GetFlowDefaultFocus_Implementation() override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Action;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<USKKBResultCardWidget> Card;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> HeaderContent;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> StickerContent;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> ActionContent;

	UPROPERTY(BlueprintReadOnly, Category="Result", meta=(BindWidget))
	TObjectPtr<UWidget> CardContent;

	virtual TArray<UWidget*> GetRevealContents() const override;

	virtual void NativeConstruct() override;

	/** Goes to the action view. */
	UFUNCTION()
	void HandleActionClicked();
};
