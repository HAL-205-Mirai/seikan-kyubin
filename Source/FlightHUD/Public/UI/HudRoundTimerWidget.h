#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudRoundTimerWidget.generated.h"

/** The round time caption and the time left, both right aligned: the score's mirror on the left of the view. */
UCLASS()
class FLIGHTHUD_API UHudRoundTimerWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudRoundTimerWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	UPROPERTY(EditAnywhere, Category = "HUD")
	FText Label;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo LabelFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName LabelFontRole = TEXT("Tag");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo ValueFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName ValueFontRole = TEXT("NumberLarge");

	/** From the bottom of the label's line box to the top of the time's, in local pixels; negative pulls it up. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float LabelValueGap = -2.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor LabelColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor ValueColor;
};
