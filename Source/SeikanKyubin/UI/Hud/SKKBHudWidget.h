#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBHudWidget.generated.h"

class USKKBSpeedMeterViewModel;
class USKKBSpeedMeterWidget;

/** The new HUD layer. It owns the viewmodels, feeds them from the player's ship each tick and hands them to the child views. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidget))
	TObjectPtr<USKKBSpeedMeterWidget> SpeedMeter;

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USKKBSpeedMeterViewModel> SpeedMeterViewModel;
};
