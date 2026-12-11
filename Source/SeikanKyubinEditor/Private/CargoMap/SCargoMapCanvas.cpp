#include "CargoMap/SCargoMapCanvas.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/SlateResourceHandle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace
{
	constexpr float MinBodyRadiusPx = 4.f;
	constexpr int32 CircleSegmentCount = 32;
	constexpr int32 RangeRingSegmentCount = 96;
	constexpr double WheelZoomPerNotch = 1.15;
	constexpr double ClickSlopPx = 4.0;
	constexpr float ScaleBarTargetPx = 150.f;
	constexpr float ScaleBarMarginPx = 16.f;
	constexpr float LabelGapPx = 4.f;
	constexpr float AreaFillAlpha = 0.25f;
	constexpr float AreaOutlineAlpha = 0.9f;
	constexpr float SelectionRingGapPx = 4.f;

	const FLinearColor BackgroundColor(0.02f, 0.02f, 0.03f);
	const FLinearColor OrbitColor(0.35f, 0.35f, 0.4f);
	const FLinearColor StarColor(1.f, 0.85f, 0.3f);
	const FLinearColor LabelColor(0.9f, 0.9f, 0.9f);
	const FLinearColor SelectionColor(1.f, 0.95f, 0.4f);
	const FLinearColor ShootRangeColor(0.55f, 0.8f, 1.f);
	const FLinearColor AutoSendRangeColor(0.8f, 1.f, 1.f);

	FLinearColor ColourOf(EPlanetColour Colour)
	{
		switch (Colour)
		{
		case EPlanetColour::Red: return FLinearColor(0.9f, 0.25f, 0.25f);
		case EPlanetColour::Green: return FLinearColor(0.3f, 0.85f, 0.35f);
		case EPlanetColour::Blue: return FLinearColor(0.3f, 0.5f, 0.95f);
		default: return FLinearColor(0.6f, 0.6f, 0.6f);
		}
	}

	FLinearColor WithAlpha(FLinearColor Color, float Alpha)
	{
		Color.A = Alpha;
		return Color;
	}

	void FillTriangles(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const TArray<FVector2f>& Points,
		const TArray<SlateIndex>& Indexes, const FLinearColor& Color)
	{
		const FSlateBrush* const Brush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		if (!Brush)
		{
			return;
		}
		// Fetched per call: the renderer owns the handle, so a cached one dangles after a renderer re-init.
		const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);
		const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
		const FColor VertexColor = Color.ToFColor(true);

		TArray<FSlateVertex> Verts;
		for (const FVector2f& Point : Points)
		{
			Verts.Add(FSlateVertex::Make(Transform, Point, FVector2f(0.5f, 0.5f), VertexColor));
		}
		FSlateDrawElement::MakeCustomVerts(Elements, Layer, White, Verts, Indexes, nullptr, 0, 0);
	}

	TArray<FVector2f> CirclePoints(const FVector2f& Centre, float Radius, int32 SegmentCount = CircleSegmentCount)
	{
		TArray<FVector2f> Points;
		for (int32 Segment = 0; Segment < SegmentCount; ++Segment)
		{
			const float Angle = UE_TWO_PI * Segment / SegmentCount;
			Points.Add(Centre + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
		return Points;
	}

	void FillCircle(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const FVector2f& Centre, float Radius, const FLinearColor& Color)
	{
		TArray<FVector2f> Points = CirclePoints(Centre, Radius);
		Points.Insert(Centre, 0);
		TArray<SlateIndex> Indexes;
		for (int32 Segment = 0; Segment < CircleSegmentCount; ++Segment)
		{
			Indexes.Append({0, SlateIndex(1 + Segment), SlateIndex(1 + (Segment + 1) % CircleSegmentCount)});
		}
		FillTriangles(Elements, Geometry, Layer, Points, Indexes, Color);
	}

	TArray<FVector2f> ToScreenPoints(const TArray<FVector2D>& PointsCm, const FCargoMapView& View, const FVector2D& Size)
	{
		TArray<FVector2f> Points;
		for (const FVector2D& PointCm : PointsCm)
		{
			Points.Add(FVector2f(View.WorldToScreen(PointCm, Size)));
		}
		return Points;
	}

	void FillBand(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const FCargoMapBand& Band,
		const FCargoMapView& View, const FVector2D& Size, const FLinearColor& Color)
	{
		const TArray<FVector2f> Inner = ToScreenPoints(Band.InnerCm, View, Size);
		const int32 PointCount = Inner.Num();
		TArray<FVector2f> Points = Inner;
		Points.Append(ToScreenPoints(Band.OuterCm, View, Size));
		TArray<SlateIndex> Indexes;
		const int32 QuadCount = Band.bClosed ? PointCount : PointCount - 1;
		for (int32 Quad = 0; Quad < QuadCount; ++Quad)
		{
			const int32 Next = (Quad + 1) % PointCount;
			Indexes.Append({SlateIndex(Quad), SlateIndex(Next), SlateIndex(PointCount + Next)});
			Indexes.Append({SlateIndex(Quad), SlateIndex(PointCount + Next), SlateIndex(PointCount + Quad)});
		}
		FillTriangles(Elements, Geometry, Layer, Points, Indexes, Color);
	}

	void DrawClosedLine(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const TArray<FVector2f>& Points,
		const FLinearColor& Color, float Thickness)
	{
		TArray<FVector2f> Distinct;
		for (const FVector2f& Point : Points)
		{
			if (Distinct.IsEmpty() || FVector2f::DistSquared(Distinct.Last(), Point) > 0.01f)
			{
				Distinct.Add(Point);
			}
		}
		if (Distinct.Num() > 1)
		{
			const FVector2f First = Distinct[0];
			Distinct.Add(First);
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Distinct, ESlateDrawEffect::None, Color, true, Thickness);
		}
	}

	void DrawBandOutline(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const FCargoMapBand& Band,
		const FCargoMapView& View, const FVector2D& Size, const FLinearColor& Color, float Thickness)
	{
		const TArray<FVector2f> Inner = ToScreenPoints(Band.InnerCm, View, Size);
		const TArray<FVector2f> Outer = ToScreenPoints(Band.OuterCm, View, Size);
		if (Band.bClosed)
		{
			DrawClosedLine(Elements, Geometry, Layer, Inner, Color, Thickness);
			DrawClosedLine(Elements, Geometry, Layer, Outer, Color, Thickness);
			return;
		}
		// An open strip is outlined as one loop: along the inner edge, then back along the outer edge.
		TArray<FVector2f> Loop = Inner;
		for (int32 Point = Outer.Num() - 1; Point >= 0; --Point)
		{
			Loop.Add(Outer[Point]);
		}
		DrawClosedLine(Elements, Geometry, Layer, Loop, Color, Thickness);
	}

	void DrawAreaOutline(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const FCargoMapArea& Area,
		const FCargoMapView& View, const FVector2D& Size, const FLinearColor& Color, float Thickness)
	{
		for (const FCargoMapBand& Band : Area.Bands)
		{
			DrawBandOutline(Elements, Geometry, Layer, Band, View, Size, Color, Thickness);
		}
	}

	FSlateFontInfo LabelFont()
	{
		return FCoreStyle::GetDefaultFontStyle("Regular", 10);
	}

	FVector2f TextSize(const FString& Text)
	{
		return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, LabelFont()));
	}

	void DrawLabel(FSlateWindowElementList& Elements, const FGeometry& Geometry, uint32 Layer, const FString& Text, const FVector2f& TopLeft, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(TextSize(Text), FSlateLayoutTransform(TopLeft)), Text, LabelFont(), ESlateDrawEffect::None, Color);
	}
}

void SCargoMapCanvas::Construct(const FArguments& InArgs)
{
	Selection = InArgs._Selection;
	OnSelectionPicked = InArgs._OnSelectionPicked;
}

void SCargoMapCanvas::SetModel(FCargoMapModel NewModel)
{
	Model = MoveTemp(NewModel);
}

void SCargoMapCanvas::FitToModel()
{
	bFitPending = true;
}

int32 SCargoMapCanvas::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size(AllottedGeometry.GetLocalSize());
	if (bFitPending && Size.X > 1.0 && Size.Y > 1.0)
	{
		View = FCargoMapView::FittingRadius(Model.BoundsCentreCm, Model.BoundsRadiusCm, Size);
		bFitPending = false;
	}
	const auto ToScreen = [this, &Size](const FVector2D& WorldCm) { return FVector2f(View.WorldToScreen(WorldCm, Size)); };
	const FCargoMapSelection Selected = Selection.Get();

	const uint32 BackgroundLayer = LayerId;
	const uint32 AreaLayer = LayerId + 1;
	const uint32 OrbitLayer = LayerId + 2;
	const uint32 BodyLayer = LayerId + 3;
	const uint32 SelectionLayer = LayerId + 4;
	const uint32 TextLayer = LayerId + 5;

	FSlateDrawElement::MakeBox(OutDrawElements, BackgroundLayer, AllottedGeometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("GenericWhiteBox"),
		ESlateDrawEffect::None, BackgroundColor);

	static const TArray<FCargoMapArea> NoAreas;
	static const TArray<FCargoMapOrbit> NoOrbits;
	for (const FCargoMapArea& Area : Layers.bAreas ? Model.Areas : NoAreas)
	{
		const FLinearColor AreaColor = ColourOf(Area.Colour);
		for (const FCargoMapBand& Band : Area.Bands)
		{
			if (!Band.bOutlineOnly)
			{
				FillBand(OutDrawElements, AllottedGeometry, AreaLayer, Band, View, Size, WithAlpha(AreaColor, AreaFillAlpha));
			}
		}
		DrawAreaOutline(OutDrawElements, AllottedGeometry, AreaLayer, Area, View, Size, WithAlpha(AreaColor, AreaOutlineAlpha), 1.f);
		if (Selected.Selects(Area))
		{
			DrawAreaOutline(OutDrawElements, AllottedGeometry, SelectionLayer, Area, View, Size, SelectionColor, 3.f);
		}
	}

	for (const FCargoMapOrbit& Orbit : Layers.bOrbits ? Model.Orbits : NoOrbits)
	{
		TArray<FVector2f> Points;
		for (const FVector2D& PointCm : Orbit.PointsCm)
		{
			Points.Add(ToScreen(PointCm));
		}
		FSlateDrawElement::MakeLines(OutDrawElements, OrbitLayer, AllottedGeometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, OrbitColor, true, 1.f);
	}

	for (const FCargoMapStar& Star : Model.Stars)
	{
		FillCircle(OutDrawElements, AllottedGeometry, BodyLayer, ToScreen(Star.CentreCm),
			FMath::Max(float(Star.RadiusCm * View.PixelsPerCm), MinBodyRadiusPx), StarColor);
	}

	for (const FCargoMapPlanet& Planet : Model.Planets)
	{
		const FVector2f Centre = ToScreen(Planet.CentreCm);
		const float RadiusPx = FMath::Max(float(Planet.RadiusCm * View.PixelsPerCm), MinBodyRadiusPx);
		FillCircle(OutDrawElements, AllottedGeometry, BodyLayer, Centre, RadiusPx, ColourOf(Planet.Colour));
		if (Selected.Selects(Planet))
		{
			DrawClosedLine(OutDrawElements, AllottedGeometry, SelectionLayer, CirclePoints(Centre, RadiusPx + SelectionRingGapPx), SelectionColor, 3.f);
		}
		if (Layers.bLabels)
		{
			const FVector2f LabelTopLeft(Centre.X + RadiusPx + LabelGapPx, Centre.Y - TextSize(Planet.Label).Y * 0.5f);
			DrawLabel(OutDrawElements, AllottedGeometry, TextLayer, Planet.Label, LabelTopLeft, LabelColor);
		}
	}

	for (const FCargoMapRangeRing& Ring : ListCargoMapRangeRings(Model, Selected))
	{
		const FVector2f Centre = ToScreen(Ring.CentreCm);
		const float RadiusPx = float(Ring.RadiusCm * View.PixelsPerCm);
		const FLinearColor RingColor = Ring.bShoot ? ShootRangeColor : AutoSendRangeColor;
		DrawClosedLine(OutDrawElements, AllottedGeometry, SelectionLayer, CirclePoints(Centre, RadiusPx, RangeRingSegmentCount), RingColor, Ring.bShoot ? 1.5f : 2.f);
		if (Layers.bLabels)
		{
			// Under the ring: the planet's own label sits to its right.
			const FVector2f LabelTopLeft(Centre.X - TextSize(Ring.Label).X * 0.5f, Centre.Y + RadiusPx + LabelGapPx);
			DrawLabel(OutDrawElements, AllottedGeometry, TextLayer, Ring.Label, LabelTopLeft, RingColor);
		}
	}

	const double PixelsPerMetre = View.PixelsPerCm * 100.0;
	const double BarMetres = CargoMapGeometry::PickScaleBarMetres(ScaleBarTargetPx / PixelsPerMetre);
	const float BarLengthPx = float(BarMetres * PixelsPerMetre);
	const FVector2f BarRight(float(Size.X) - ScaleBarMarginPx, float(Size.Y) - ScaleBarMarginPx);
	const FVector2f BarLeft(BarRight.X - BarLengthPx, BarRight.Y);
	const FVector2f TickUp(0.f, -5.f);
	FSlateDrawElement::MakeLines(OutDrawElements, TextLayer, AllottedGeometry.ToPaintGeometry(),
		TArray<FVector2f>{BarLeft + TickUp, BarLeft, BarRight, BarRight + TickUp}, ESlateDrawEffect::None, LabelColor, true, 1.f);
	const FString BarLabel = FString::Printf(TEXT("%.0f m"), BarMetres);
	const FVector2f BarLabelSize = TextSize(BarLabel);
	DrawLabel(OutDrawElements, AllottedGeometry, TextLayer, BarLabel, FVector2f(BarRight.X - BarLabelSize.X, BarRight.Y - 8.f - BarLabelSize.Y), LabelColor);

	return TextLayer;
}

FVector2D SCargoMapCanvas::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(640.0, 480.0);
}

FReply SCargoMapCanvas::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const FVector2D CursorPoint(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
	View = View.ZoomedAbout(CursorPoint, FVector2D(MyGeometry.GetLocalSize()), FMath::Pow(WheelZoomPerNotch, double(MouseEvent.GetWheelDelta())));
	return FReply::Handled();
}

FReply SCargoMapCanvas::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		LeftPressPoint = FVector2D(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SCargoMapCanvas::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const FVector2D ReleasePoint(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
		if (FVector2D::Distance(ReleasePoint, LeftPressPoint) <= ClickSlopPx)
		{
			const FVector2D PointCm = View.ScreenToWorld(ReleasePoint, FVector2D(MyGeometry.GetLocalSize()));
			OnSelectionPicked.ExecuteIfBound(PickCargoMapItem(Model, PointCm, MinBodyRadiusPx / View.PixelsPerCm, Layers.bAreas));
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply SCargoMapCanvas::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!HasMouseCapture() || !MouseEvent.IsMouseButtonDown(EKeys::RightMouseButton))
	{
		return FReply::Unhandled();
	}
	const FVector2D DragPx(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()) - MyGeometry.AbsoluteToLocal(MouseEvent.GetLastScreenSpacePosition()));
	View.CentreCm -= DragPx / View.PixelsPerCm;
	return FReply::Handled();
}
