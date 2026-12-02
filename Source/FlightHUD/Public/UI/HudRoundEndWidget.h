#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudRoundEndWidget.generated.h"

/**
 * The round's closing over the view: the shift subtitle, the slam-in title and the closing message, centred. The rest
 * of the HUD fades out before it and comes back after it; this element does not follow that.
 */
UCLASS()
class FLIGHTHUD_API UHudRoundEndWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudRoundEndWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;
	virtual bool FollowsHudReveal() const override { return false; }

private:
	void PaintTitle(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FPlacement& Place) const;

	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText Subtitle;

	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText Title;

	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText Message;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo SubtitleFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName SubtitleFontRole = TEXT("Subtitle");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo TitleFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName TitleFontRole = TEXT("Display");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo MessageFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName MessageFontRole = TEXT("Action");

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TextColor = FLinearColor::White;
};
