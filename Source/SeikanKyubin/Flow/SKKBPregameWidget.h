#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "SKKBPregameWidget.generated.h"

class USKKBButtonWidget;
class USKKBHeroButtonWidget;

/** The screen logic of the pregame: navigation between Start and Back, and the two actions. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBPregameWidget : public USKKBFlowViewWidget
{
	GENERATED_BODY()

public:
	/** The view that Start goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pregame")
	FName ActionView = TEXT("gameplay");

	/** The view that Back goes to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pregame")
	FName BackView = TEXT("main");

	virtual UWidget* GetFlowDefaultFocus_Implementation() override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<USKKBHeroButtonWidget> Btn_Start;

	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Back;

	/** The root of everything that fades with the reveal. */
	UPROPERTY(BlueprintReadOnly, Category="Pregame", meta=(BindWidget))
	TObjectPtr<UWidget> Content;

	virtual TArray<UWidget*> GetRevealContents() const override;

	virtual void NativeConstruct() override;

	/** Goes to the action view. */
	UFUNCTION()
	void HandleStartClicked();

	/** Goes to the back view. */
	UFUNCTION()
	void HandleBackClicked();
};
