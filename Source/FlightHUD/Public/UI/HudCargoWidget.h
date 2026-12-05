#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudCargoWidget.generated.h"

/** Cargo count box with its caption; drawn against the bottom right corner of its own slot. */
UCLASS()
class FLIGHTHUD_API UHudCargoWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudCargoWidget();

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo ValueFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName ValueFontRole = TEXT("NumberLarge");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo LabelFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName LabelFontRole = TEXT("Tag");

	/** Design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float EdgeThickness = 1.f;

	/** Outline width of the full-load glow rings, in design units; the design scale applies, the slot's stretch does not. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float GlowThickness = 2.f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0))
	float MinBoxWidth = 88.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor BoxFillColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor EdgeColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor ValueColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor LabelColor;

	/** Edge, value and glow when the cargo is full; the glow rings scale its alpha. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor FullLoadColor;
};
