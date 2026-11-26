#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UI/HudElementWidget.h"
#include "HudRoundIntroWidget.generated.h"

/**
 * The round opening over the view: the shift subtitle, the slam-in title, the time limit with its stopwatch and the
 * hint, centred above the ship. The rest of the HUD stays hidden until the opening ends; this element does not.
 */
UCLASS()
class FLIGHTHUD_API UHudRoundIntroWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudRoundIntroWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;
	virtual bool FollowsHudReveal() const override { return false; }

private:
	void PaintTitle(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FPlacement& Place) const;
	void PaintTimeLimit(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FPlacement& Place) const;

	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText Subtitle;

	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText Title;

	/** Put before the round length, which the game hands over: "制限時間：" + "3分". */
	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText TimeLimitLabel;

	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText Hint;

	/** Drawn left of the time limit at the line's height; a white image takes TextColor. */
	UPROPERTY(EditAnywhere, Category = "HUD|Icon")
	FSlateBrush StopwatchIcon;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo SubtitleFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName SubtitleFontRole = TEXT("Subtitle");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo TitleFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName TitleFontRole = TEXT("Display");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo TimeLimitFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName TimeLimitFontRole = TEXT("Action");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo HintFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName HintFontRole = TEXT("Hint");

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TextColor = FLinearColor::White;
};
