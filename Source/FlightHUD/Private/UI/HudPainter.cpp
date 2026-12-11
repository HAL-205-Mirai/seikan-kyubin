#include "UI/HudPainter.h"

#include "Styling/SlateBrush.h"
#include "Fonts/FontCache.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/SlateResourceHandle.h"
#include "Styling/CoreStyle.h"

namespace
{
	FVector2f Perpendicular(const FVector2f& V)
	{
		return FVector2f(-V.Y, V.X);
	}
}

float HudLineJoin::LocalHalfWidth(float Thickness)
{
	return 0.5f * Thickness;
}

TArray<FVector2f> HudLineJoin::WithoutRepeats(TArray<FVector2f> Points)
{
	TArray<FVector2f> Kept;
	Kept.Reserve(Points.Num());
	for (const FVector2f& Point : Points)
	{
		if (Kept.IsEmpty() || !Kept.Last().Equals(Point, 0.01f))
		{
			Kept.Add(Point);
		}
	}
	return Kept;
}

TArray<FVector2f> HudLineJoin::StrokeEdges(const TArray<FVector2f>& Points, bool bClosed, float HalfWidth)
{
	const int32 Count = Points.Num();
	TArray<FVector2f> Edges;
	Edges.Reserve(Count * 2);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const bool bHasPrev = bClosed || Index > 0;
		const bool bHasNext = bClosed || Index + 1 < Count;
		const FVector2f& Point = Points[Index];
		const FVector2f InDir = bHasPrev ? (Point - Points[(Index + Count - 1) % Count]).GetSafeNormal() : FVector2f::ZeroVector;
		const FVector2f OutDir = bHasNext ? (Points[(Index + 1) % Count] - Point).GetSafeNormal() : FVector2f::ZeroVector;

		// The mitre runs along the bisector of the two edge normals, long enough to keep each edge HalfWidth away.
		const FVector2f InNormal = Perpendicular(bHasPrev ? InDir : OutDir);
		const FVector2f OutNormal = Perpendicular(bHasNext ? OutDir : InDir);
		const FVector2f Sum = InNormal + OutNormal;
		const FVector2f Bisector = Sum.SizeSquared() > SMALL_NUMBER ? Sum.GetSafeNormal() : InNormal;
		const float Length = FMath::Min(HalfWidth / FMath::Max(FVector2f::DotProduct(Bisector, InNormal), KINDA_SMALL_NUMBER), MitreLimit * HalfWidth);
		Edges.Add(Point + Bisector * Length);
		Edges.Add(Point - Bisector * Length);
	}
	return Edges;
}

FHudPainter::FHudPainter(FSlateWindowElementList& InElements, const FGeometry& InGeo, const FLinearColor& InTint)
	: Elements(InElements)
	, Geo(InGeo)
	, Tint(InTint)
{
}

float FHudPainter::LineHalfWidth(float Thickness) const
{
	return HudLineJoin::LocalHalfWidth(Thickness);
}

void FHudPainter::Lines(uint32 Layer, TArray<FVector2f> Points, const FLinearColor& Color, float Thickness) const
{
	if (Points.Num() < 2)
	{
		return;
	}
	// MakeLines takes screenspace pixels and the batcher divides by the paint geometry's DrawScale, so the drawn
	// width is Thickness * DrawScale; handing it the local width keeps a design unit's weight at every resolution.
	const FPaintGeometry PaintGeometry = Geo.ToPaintGeometry();
	FSlateDrawElement::MakeLines(Elements, Layer, PaintGeometry, MoveTemp(Points), ESlateDrawEffect::None, ApplyTint(Color), true,
		Thickness * PaintGeometry.DrawScale);
}

void FHudPainter::Stroke(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness, bool bClosed) const
{
	TArray<FVector2f> Kept = HudLineJoin::WithoutRepeats(Points);
	if (bClosed && Kept.Num() > 2 && Kept.Last().Equals(Kept[0], 0.01f))
	{
		Kept.Pop();
	}
	const int32 Count = Kept.Num();
	if (Count < 2)
	{
		return;
	}
	// Each edge point pair (2i, 2i+1) joins the next pair with one quad; a closed stroke also joins the last pair to the first.
	const int32 Quads = bClosed ? Count : Count - 1;
	TArray<SlateIndex> Indexes;
	Indexes.Reserve(Quads * 6);
	for (int32 Quad = 0; Quad < Quads; ++Quad)
	{
		const SlateIndex A = SlateIndex(2 * Quad);
		const SlateIndex B = SlateIndex(2 * ((Quad + 1) % Count));
		Indexes.Append({ A, SlateIndex(A + 1), B, B, SlateIndex(A + 1), SlateIndex(B + 1) });
	}
	Mesh(Layer, HudLineJoin::StrokeEdges(Kept, bClosed, LineHalfWidth(Thickness)), Indexes, Color);
}

void FHudPainter::Fill(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color) const
{
	if (Points.Num() < 3)
	{
		return;
	}
	TArray<SlateIndex> Indexes;
	Indexes.Reserve((Points.Num() - 2) * 3);
	for (SlateIndex Index = 1; Index + 1 < SlateIndex(Points.Num()); ++Index)
	{
		Indexes.Append({ 0, Index, SlateIndex(Index + 1) });
	}
	Mesh(Layer, Points, Indexes, Color);
}

void FHudPainter::Mesh(uint32 Layer, const TArray<FVector2f>& Points, const TArray<SlateIndex>& Indexes, const FLinearColor& Color) const
{
	TArray<FLinearColor> Colors;
	Colors.Init(Color, Points.Num());
	GradientMesh(Layer, Points, Colors, Indexes);
}

void FHudPainter::GradientMesh(uint32 Layer, const TArray<FVector2f>& Points, const TArray<FLinearColor>& Colors, const TArray<SlateIndex>& Indexes) const
{
	check(Points.Num() == Colors.Num());
	// Filled shapes go through the vertex path: Slate has no polygon element, and a box brush would only give a rect.
	const FSlateBrush* const Brush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	if (!Brush)
	{
		return;
	}
	// Fetched per call: the renderer owns the handle, so a cached one dangles after a device loss or renderer re-init.
	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);

	const FSlateRenderTransform& Transform = Geo.GetAccumulatedRenderTransform();
	TArray<FSlateVertex> Verts;
	Verts.Reserve(Points.Num());
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		Verts.Add(FSlateVertex::Make(Transform, Points[Index], FVector2f(0.5f, 0.5f), ApplyTint(Colors[Index]).ToFColor(true)));
	}
	FSlateDrawElement::MakeCustomVerts(Elements, Layer, White, Verts, Indexes, nullptr, 0, 0);
}

void FHudPainter::Rect(uint32 Layer, const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color) const
{
	Fill(Layer, { Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y) }, Color);
}

void FHudPainter::Image(uint32 Layer, const FSlateBrush& Brush, const FVector2f& TopLeft, const FVector2f& Size, const FLinearColor& Color) const
{
	FSlateDrawElement::MakeBox(Elements, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), &Brush, ESlateDrawEffect::None, ApplyTint(Color));
}

float FHudPainter::LayoutScale() const
{
	return FMath::Max(Geo.GetAccumulatedLayoutTransform().GetScale(), KINDA_SMALL_NUMBER);
}

FLinearColor FHudPainter::ApplyTint(const FLinearColor& Color) const
{
	return Color * Tint;
}

FShapedGlyphSequenceRef FHudPainter::Shape(const FString& Text, const FSlateFontInfo& Font, float TextScale) const
{
	return FSlateApplication::Get().GetRenderer()->GetFontCache()->ShapeBidirectionalText(
		Text, Font, LayoutScale() * TextScale, TextBiDi::ETextDirection::LeftToRight, ETextShapingMethod::Auto);
}

FVector2f FHudPainter::ShapedSize(const FShapedGlyphSequenceRef& Shaped) const
{
	return FVector2f(float(Shaped->GetMeasuredWidth()), float(Shaped->GetMaxTextHeight())) / LayoutScale();
}

FVector2f FHudPainter::Measure(const FString& Text, const FSlateFontInfo& Font) const
{
	return ShapedSize(Shape(Text, Font, 1.f));
}

void FHudPainter::DrawShaped(uint32 Layer, const FShapedGlyphSequenceRef& Shaped, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FLinearColor& Color, float TextScale) const
{
	if (Shaped->GetGlyphsToRender().IsEmpty())
	{
		return;
	}
	// Shaped glyphs are pre-scaled pixels; the batcher divides by this paint geometry's scale.
	const FVector2f Size = ShapedSize(Shaped) / TextScale;
	const FLinearColor Fill = ApplyTint(Color);
	const FLinearColor Outline = Font.OutlineSettings.OutlineColor.CopyWithNewOpacity(Font.OutlineSettings.OutlineColor.A * Fill.A);
	FSlateDrawElement::MakeShapedText(Elements, Layer + 1, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(TextScale, TopLeft)), Shaped, ESlateDrawEffect::None, Fill, Outline);
}

void FHudPainter::Text(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FLinearColor& Color, float TextScale) const
{
	if (Text.IsEmpty())
	{
		return;
	}
	DrawShaped(Layer, Shape(Text, Font, TextScale), Font, TopLeft, Color, TextScale);
}

void FHudPainter::TextCenter(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& Center, const FLinearColor& Color, float TextScale) const
{
	const FShapedGlyphSequenceRef Shaped = Shape(Text, Font, TextScale);
	DrawShaped(Layer, Shaped, Font, Center - ShapedSize(Shaped) * 0.5f, Color, TextScale);
}

void FHudPainter::TextRightTop(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& RightTop, const FLinearColor& Color) const
{
	const FShapedGlyphSequenceRef Shaped = Shape(Text, Font, 1.f);
	DrawShaped(Layer, Shaped, Font, RightTop - FVector2f(ShapedSize(Shaped).X, 0.f), Color, 1.f);
}

void FHudPainter::TextRightCenter(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& RightCenter, const FLinearColor& Color) const
{
	const FShapedGlyphSequenceRef Shaped = Shape(Text, Font, 1.f);
	const FVector2f Size = ShapedSize(Shaped);
	DrawShaped(Layer, Shaped, Font, RightCenter - FVector2f(Size.X, Size.Y * 0.5f), Color, 1.f);
}

void FHudPainter::TextLeftCenter(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& LeftCenter, const FLinearColor& Color) const
{
	const FShapedGlyphSequenceRef Shaped = Shape(Text, Font, 1.f);
	DrawShaped(Layer, Shaped, Font, LeftCenter - FVector2f(0.f, ShapedSize(Shaped).Y * 0.5f), Color, 1.f);
}

void FHudPainter::ClosedLoop(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness) const
{
	Stroke(Layer, Points, Color, Thickness, true);
}
