#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudComboWidget.generated.h"

/** Combo row (pool × mult), its timer bar, the score event list and the settle ghost that flies to the score. */
UCLASS()
class FLIGHTHUD_API UHudComboWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudComboWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo ComboFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName ComboFontRole = TEXT("Number");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo EventFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName EventFontRole = TEXT("Tag");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo SettleFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName SettleFontRole = TEXT("Number");

	/** Pool, separator and mult below the cap. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor ComboColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor MultAtCapColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TimerTrackColor;

	/** Its alpha drops to 20 % on the off beats of the last second's blink. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TimerFillColor;

	/** The newest row; older rows and fading rows scale its alpha. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor EventColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor GhostColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor GhostInterruptColor;
};
