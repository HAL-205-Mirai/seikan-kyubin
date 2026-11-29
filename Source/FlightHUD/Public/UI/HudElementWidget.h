#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "HudElementWidget.generated.h"

class FHudPainter;
class UFlightHUDWidget;

/**
 * One painted HUD element. It reads everything per frame from the UFlightHUDWidget that owns it, paints in its own
 * geometry, and is placed and sized by its slot in that widget's tree.
 */
UCLASS(Abstract)
class FLIGHTHUD_API UHudElementWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** Design-unit point to local: subtract DesignOrigin, then stretch by slot size over NaturalSize. */
	struct FPlacement
	{
		FVector2f DesignOrigin;
		FVector2f Stretch;

		FVector2f operator()(float X, float Y) const { return (FVector2f(X, Y) - DesignOrigin) * Stretch; }
	};

	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const PURE_VIRTUAL(UHudElementWidget::PaintElement, );

	/** True for every element the round opening and closing hide and then fade in. */
	virtual bool FollowsHudReveal() const { return true; }

	/** Font as set when it names its own Font Family; otherwise with the family the owner gives FontRole (no role: the HUD font). */
	FSlateFontInfo ResolveFont(const UFlightHUDWidget& Hud, const FSlateFontInfo& Font, FName FontRole = NAME_None) const;

	/** Size in points, tracking in 1/1000 em; an outlined role gets a one-unit background outline. */
	static FSlateFontInfo MakeHudFont(float SizePt, int32 LetterSpacing, bool bOutline);

	/** The element's box in design units at Scale 1; the slot in the HUD tree starts at this size. */
	FVector2f DesignOrigin = FVector2f::ZeroVector;
	FVector2f NaturalSize = FVector2f::ZeroVector;
};
