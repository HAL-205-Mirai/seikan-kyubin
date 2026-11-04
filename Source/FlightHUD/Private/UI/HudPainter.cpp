#include "UI/HudPainter.h"

#include "Styling/SlateBrush.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/SlateResourceHandle.h"
#include "Styling/CoreStyle.h"

FHudPainter::FHudPainter(FSlateWindowElementList& InElements, const FGeometry& InGeo)
	: Elements(InElements)
	, Geo(InGeo)
{
}

void FHudPainter::Lines(uint32 Layer, TArray<FVector2f> Points, const FLinearColor& Color, float Thickness) const
{
	if (Points.Num() < 2)
	{
		return;
	}
	FSlateDrawElement::MakeLines(Elements, Layer, Geo.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
}

void FHudPainter::Fill(uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color) const
{
	if (Points.Num() < 3)
	{
		return;
	}
	// Filled shapes go through the vertex path: Slate has no polygon element, and a box brush would only give a rect.
	const FSlateBrush* const Brush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	if (!Brush)
	{
		return;
	}
	// Fetched per call: the renderer owns the handle, so a cached one dangles after a device loss or renderer re-init.
	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);

	const FSlateRenderTransform& Transform = Geo.GetAccumulatedRenderTransform();
	const FColor VertexColor = Color.ToFColor(true);

	TArray<FSlateVertex> Verts;
	Verts.Reserve(Points.Num());
	for (const FVector2f& Point : Points)
	{
		Verts.Add(FSlateVertex::Make(Transform, Point, FVector2f(0.5f, 0.5f), VertexColor));
	}

	TArray<SlateIndex> Indexes;
	Indexes.Reserve((Points.Num() - 2) * 3);
	for (SlateIndex Index = 1; Index + 1 < SlateIndex(Points.Num()); ++Index)
	{
		Indexes.Add(0);
		Indexes.Add(Index);
		Indexes.Add(Index + 1);
	}

	FSlateDrawElement::MakeCustomVerts(Elements, Layer, White, Verts, Indexes, nullptr, 0, 0);
}

void FHudPainter::Rect(uint32 Layer, const FVector2f& Min, const FVector2f& Max, const FLinearColor& Color) const
{
	Fill(Layer, { Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y) }, Color);
}

FVector2f FHudPainter::Measure(const FString& Text, const FSlateFontInfo& Font) const
{
	return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
}

void FHudPainter::Text(uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FLinearColor& Color, float TextScale) const
{
	if (Text.IsEmpty())
	{
		return;
	}
	const FVector2f Size = Measure(Text, Font);
	FSlateDrawElement::MakeText(Elements, Layer, Geo.ToPaintGeometry(Size, FSlateLayoutTransform(TextScale, TopLeft)), Text, Font, ESlateDrawEffect::None, Color);
}
