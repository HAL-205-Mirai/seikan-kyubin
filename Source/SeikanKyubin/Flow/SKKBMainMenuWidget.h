#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "UI/Style/SKKBStyleProfile.h"
#include "SKKBMainMenuWidget.generated.h"

class UButton;
class USKKBBox;
class USKKBButtonWidget;
class USKKBHeroButtonWidget;
class UViewFlowTiltBox;

/** The screen logic of the main menu: navigation, the Start action, the fill and reveal cues of the flow and the lift of the title. */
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

	virtual void SetFlowFill_Implementation(FName Target, float Progress) override;
	virtual UWidget* GetFlowDefaultFocus_Implementation() override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBHeroButtonWidget> Btn_Start;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Tutorial;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Data;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Setting;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBButtonWidget> Btn_Exit;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<USKKBBox> Box_Title;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<UViewFlowTiltBox> TiltBox;

	UPROPERTY(BlueprintReadOnly, Category="Menu", meta=(BindWidget))
	TObjectPtr<UWidget> TiltContent;

	virtual TArray<UWidget*> GetRevealContents() const override { return { TiltContent }; }

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Goes to the action view. */
	UFUNCTION()
	void HandleStartClicked();
};
