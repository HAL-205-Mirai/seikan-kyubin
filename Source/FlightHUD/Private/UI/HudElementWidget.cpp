#include "UI/HudElementWidget.h"

#include "Engine/World.h"
#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "Widgets/InvalidateWidgetReason.h"

void UHudElementWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Nothing this HUD paints can change while the world is paused; the root freezes its state.
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}

	// SObjectWidget does not repaint a widget that only paints, so the next frame has to be asked for.
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UHudElementWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	UFlightHUDWidget* const Hud = GetTypedOuter<UFlightHUDWidget>();
	if (!Hud)
	{
		return Layer;
	}
	Hud->TickInDesigner();

	const FVector2f LocalSize(AllottedGeometry.GetLocalSize());
	FPlacement Place;
	Place.DesignOrigin = DesignOrigin;
	Place.Stretch = FVector2f(
		NaturalSize.X > 0.f ? LocalSize.X / NaturalSize.X : 1.f,
		NaturalSize.Y > 0.f ? LocalSize.Y / NaturalSize.Y : 1.f);

	// InWidgetStyle already carries the render opacity blended from the whole tree; only the round's reveal adds to it.
	FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	if (FollowsHudReveal())
	{
		Tint.A *= Hud->GetHudReveal();
	}
	FHudPainter Painter(OutDrawElements, AllottedGeometry, Tint);
	PaintElement(*Hud, Painter, uint32(++Layer), AllottedGeometry, Place);
	return Layer + 2;
}

#if WITH_EDITOR
const FText UHudElementWidget::GetPaletteCategory()
{
	return NSLOCTEXT("FlightHUD", "PaletteCategory", "Flight HUD");
}
#endif

FSlateFontInfo UHudElementWidget::ResolveFont(const UFlightHUDWidget& Hud, const FSlateFontInfo& Font, FName FontRole) const
{
	return Font.FontObject ? Font : Hud.WithRoleFace(Font, FontRole);
}

FSlateFontInfo UHudElementWidget::MakeHudFont(float SizePt, int32 LetterSpacing, bool bOutline)
{
	FSlateFontInfo Font;
	Font.Size = SizePt;
	Font.LetterSpacing = LetterSpacing;
	if (bOutline)
	{
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FHudColors().Background;
		Font.OutlineSettings.bSeparateFillAlpha = false;
	}
	return Font;
}
