#pragma once

#include "CoreMinimal.h"
#include "Rendering/DrawElements.h"

struct FSlateFontInfo;

/**
 * Slate drawing primitives, all in local coordinates (see FHudMetrics). A painter lasts one NativePaint call;
 * it holds no state the HUD needs between frames.
 */
class FHudPainter
{
public:
	FHudPainter(FSlateWindowElementList& InElements, const FGeometry& InGeo);

	void Lines(uint32 Layer, TArray<FVector2f> Points, const FLinearColor& Color, float Thickness) const;

	/** Solid convex polygon as a triangle fan. */
	void Fill(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color) const;

	void Rect(uint32 Layer, const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color) const;

	FVector2f Measure(const FString& Text, const FSlateFontInfo& Font) const;

	/** Top left of the text box; TextScale grows it from that corner (the caller centres first). */
	void Text(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FLinearColor& Color, float TextScale = 1.f) const;

private:
	FSlateWindowElementList& Elements;
	const FGeometry& Geo;
};
