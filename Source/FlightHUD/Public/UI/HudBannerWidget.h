#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudBannerWidget.generated.h"

enum class EHudBannerKind : uint8;

/** One banner kind's title and colour; the trail copies take the same colour. */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudBannerLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "HUD")
	FText Text;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Color = FLinearColor::White;
};

/** The pop-up title above the combo row: it slams in, shakes as it lands, holds and fades. Only the title moves. */
UCLASS()
class FLIGHTHUD_API UHudBannerWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudBannerWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	const FHudBannerLook& LookOf(EHudBannerKind Kind) const;

	UPROPERTY(EditAnywhere, Category = "HUD|Banner")
	FHudBannerLook Pickup;

	UPROPERTY(EditAnywhere, Category = "HUD|Banner")
	FHudBannerLook Delivery;

	UPROPERTY(EditAnywhere, Category = "HUD|Banner")
	FHudBannerLook PerfectDelivery;

	/** The pickup of cargo with a requirement. */
	UPROPERTY(EditAnywhere, Category = "HUD|Banner")
	FHudBannerLook RulePickup;

	/** The delivery of cargo whose requirement failed. */
	UPROPERTY(EditAnywhere, Category = "HUD|Banner")
	FHudBannerLook RuleFailedDelivery;

	/** The pickup of cargo with a time limit. */
	UPROPERTY(EditAnywhere, Category = "HUD|Banner")
	FHudBannerLook TimeLimitPickup;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo BannerFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName BannerFontRole = TEXT("Headline");
};
