#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/StaticArray.h"
#include "Fonts/SlateFontInfo.h"
#include "UI/HudState.h"
#include "UI/HudStyle.h"
#include "UI/HudTypes.h"
#include "FlightHUDWidget.generated.h"

class FHudPainter;
class UFontFace;

/**
 * The delivery HUD. Every pixel is drawn in NativePaint: no control tree, no text blocks, no borders, so the whole
 * screen costs one draw pass and one font cache. NativeTick owns all mutable state; NativePaint only reads it,
 * which is why the two are separate functions rather than one.
 */
UCLASS()
class FLIGHTHUD_API UFlightHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Back to the pristine HUD: zero total, combo, events, ghost and readouts. */
	UFUNCTION(BlueprintCallable, Category = "Flight|HUD")
	void ResetHud();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void LoadFont();
	void BuildFonts();
	const FSlateFontInfo& Font(EHudFont Id) const { return Fonts[int32(Id)]; }

	/** This frame's values: the demo cycle when seikan.HudDemo is on, the stub otherwise. */
	FHudFrameInput GatherFrameInput() const;

	void PaintGrid(FHudPainter& Painter, uint32 Layer) const;
	void PaintInstruments(FHudPainter& Painter, uint32 Layer) const;
	void PaintScore(FHudPainter& Painter, uint32 Layer) const;
	void PaintCrosshair(FHudPainter& Painter, uint32 Layer) const;
	void PaintTrackFrame(FHudPainter& Painter, uint32 Layer) const;
	void PaintRings(FHudPainter& Painter, uint32 Layer) const;
	void PaintCargo(FHudPainter& Painter, uint32 Layer) const;
	void PaintMode(FHudPainter& Painter, uint32 Layer) const;
	void PaintStatus(FHudPainter& Painter, uint32 Layer) const;

	/** Read on initialise; unset or unloadable falls back to the UHudStyle class defaults. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSoftObjectPtr<UHudStyle> StyleAsset;

	UPROPERTY(Transient)
	TObjectPtr<UHudStyle> Style;

	/** The style only holds the face softly; without this the GC would free it under the composite font. */
	UPROPERTY(Transient)
	TObjectPtr<UFontFace> FontFace;

	/** Kept alive by this widget: FSlateFontInfo only refers to it, and Slate reads it while drawing. */
	TSharedPtr<const FCompositeFont> CompositeFont;

	TStaticArray<FSlateFontInfo, int32(EHudFont::Count)> Fonts;

	/** The S the fonts were built for; a resize rebuilds them. */
	float FontScale = 0.f;

	FHudMetrics Metrics;
	FHudFrameInput Frame;

	FHudInstrumentState Instrument;
	FHudComboState Combo;
	FHudAimState Aim;

	float DemoTime = 0.f;
	float LastDemoTime = 0.f;
};
