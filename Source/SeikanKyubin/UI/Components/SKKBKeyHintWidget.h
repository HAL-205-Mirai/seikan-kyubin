#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBKeyHintWidget.generated.h"

class UTextBlock;

/** A key and what it does, for example ENTER and CONFIRM. The widget blueprint holds only the layout. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBKeyHintWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hint")
	FText KeyText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hint")
	FText HintText;

	UFUNCTION(BlueprintCallable, Category="Hint") void SetKeyText(FText InKeyText);
	UFUNCTION(BlueprintCallable, Category="Hint") void SetHintText(FText InHintText);

protected:
	UPROPERTY(BlueprintReadOnly, Category="Hint", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Key;

	UPROPERTY(BlueprintReadOnly, Category="Hint", meta=(BindWidget))
	TObjectPtr<UTextBlock> Txt_Hint;

	virtual void NativePreConstruct() override;

private:
	void PushProps();
};
