#pragma once

#include "CoreMinimal.h"
#include "Fonts/ShapedTextFwd.h"
#include "Rendering/DrawElements.h"

struct FSlateFontInfo;

/** Stroke geometry for sharp corners; pure, so it is testable without a renderer. */
namespace HudLineJoin
{
	/** Thickness is in local units; Lines() converts it to the screenspace width MakeLines takes. */
	float LocalHalfWidth(float Thickness);

	/** A zero-length segment has no direction, so repeated points are dropped first. */
	TArray<FVector2f> WithoutRepeats(TArray<FVector2f> Points);

	/** Left and right edge point for each input point, mitred at corners; a mitre is clamped to MitreLimit half widths. */
	TArray<FVector2f> StrokeEdges(const TArray<FVector2f>& Points, bool bClosed, float HalfWidth);

	constexpr float MitreLimit = 4.f;
}

/**
 * Slate drawing primitives, all in local coordinates (see FHudMetrics). A painter lasts one NativePaint call;
 * it holds no state the HUD needs between frames.
 *
 * Shapes go on the layer they are given and text one layer above it, so a filled box never hides its own label.
 * An outlined text uses that layer and the next, so a caller reserves Layer + 2.
 */
class FHudPainter
{
public:
	FHudPainter(FSlateWindowElementList& InElements, const FGeometry& InGeo, const FLinearColor& InTint = FLinearColor::White);

	/** Half of a line's drawn width, in local units. */
	float LineHalfWidth(float Thickness) const;

	/** Antialiased; Slate splits corners sharper than about 103 degrees, so sharp shapes use Stroke. */
	void Lines(uint32 Layer, TArray<FVector2f> Points, const FLinearColor& Color, float Thickness) const;

	/** Solid convex polygon as a triangle fan. */
	void Fill(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color) const;

	void Rect(uint32 Layer, const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color) const;

	/** The brush's image stretched over the box; Color multiplies it, so a white image takes Color as it is. */
	void Image(uint32 Layer, const FSlateBrush& Brush, const FVector2f& TopLeft, const FVector2f& Size, const FLinearColor& Color) const;

	/** Shaped size, so letter spacing counts. */
	FVector2f Measure(const FString& Text, const FSlateFontInfo& Font) const;

	/** Top left of the text box; TextScale grows it from that corner (the caller centres first). */
	void Text(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FLinearColor& Color, float TextScale = 1.f) const;

	void TextCenter(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& Center, const FLinearColor& Color, float TextScale = 1.f) const;
	void TextRightTop(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& RightTop, const FLinearColor& Color) const;
	void TextRightCenter(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& RightCenter, const FLinearColor& Color) const;
	void TextLeftCenter(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& LeftCenter, const FLinearColor& Color) const;

	/** One solid mesh mitred at every corner: no seam and no overlap, so a translucent colour stays even; not antialiased. */
	void Stroke(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness, bool bClosed = false) const;

	void ClosedLoop(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness) const;

	/** Triangles with one colour per point, blended across each triangle; not antialiased. */
	void GradientMesh(uint32 Layer, const TArray<FVector2f>& Points, const TArray<FLinearColor>& Colors, const TArray<SlateIndex>& Indexes) const;

private:
	/** MakeText ignores letter spacing; only the shaper applies it. */
	FShapedGlyphSequenceRef Shape(const FString& Text, const FSlateFontInfo& Font, float TextScale) const;

	/** Size of an already-shaped run in local units; the run's own scale counts. */
	FVector2f ShapedSize(const FShapedGlyphSequenceRef& Shaped) const;

	/** Draws an already-shaped run at a top left; its box and glyphs both carry TextScale from there. */
	void DrawShaped(uint32 Layer, const FShapedGlyphSequenceRef& Shaped, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FLinearColor& Color, float TextScale) const;

	float LayoutScale() const;

	/** Every colour leaves through here, so the widget style's tint and opacity reach hand-drawn shapes too. */
	FLinearColor ApplyTint(const FLinearColor& Color) const;

	void Mesh(uint32 Layer, const TArray<FVector2f>& Points, const TArray<SlateIndex>& Indexes, const FLinearColor& Color) const;

	FSlateWindowElementList& Elements;
	const FGeometry& Geo;
	const FLinearColor Tint;
};
