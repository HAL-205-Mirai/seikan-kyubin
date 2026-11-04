#include "UI/HudScaleColumnWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace
{
	// Design units. X is measured outward from the frame upright, so one table serves both sides.
	constexpr float FrameLeftX = 140.f;
	constexpr float FrameRightX = 20.f;
	constexpr float FrameTop = 135.f;
	constexpr float FrameBottom = 405.f;
	constexpr float SpikeY = 189.f;
	constexpr float CapInward = 10.f;
	constexpr float SpikeInward = 6.f;

	constexpr float TickLabelGap = 9.5f;

	constexpr float BoxShoulder = 10.4f;
	constexpr float BoxLength = 63.5f;
	constexpr float BoxHalfHeight = 10.5f;

	/** The sweep overshoots both ends so the readout's clamp at Min and Max is visible too. */
	constexpr float SweepOvershoot = 0.1f;
}

UHudScaleColumnWidget::UHudScaleColumnWidget()
{
	// Y stays in screen design units; X is local, so both sides share NaturalSize.
	DesignOrigin = FVector2f(0.f, 130.f);
	NaturalSize = FVector2f(160.f, 280.f);
	Caption = FText::FromString(TEXT("SPD / U·S⁻¹"));
	TickLabelFont = MakeHudFont(7.5f, 0, true);
	CaptionFont = MakeHudFont(7.125f, 0, true);
	ReadoutFont = MakeHudFont(10.5f, 0, true);

	const FHudColors Palette;
	FrameColor = Palette.Line;
	TickColor = Palette.Muted;
	TickLabelColor = Palette.Muted;
	CaptionColor = Palette.Muted.CopyWithNewOpacity(Palette.Muted.A * 0.65f);
	BoxFillColor = Palette.Background;
	BoxLineColor = Palette.Ink;
	ReadoutColor = Palette.Hot;
	BarTrackColor = Palette.BarTrack;
	BarTargetColor = Palette.BarDesired;
	BarFillColor = Palette.Ink;
}

void UHudScaleColumnWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudFrameInput& Frame = Hud.GetFrame();
	if (Frame.Mode == EHudMode::FreeCam || Max <= Min)
	{
		return;
	}
	const bool bLeft = Side == EHudColumnSide::Left;
	const float FrameX = bLeft ? FrameLeftX : FrameRightX;
	const float Outward = bLeft ? -1.f : 1.f;
	const auto At = [&](float FromFrame, float Y) { return Place(FrameX + Outward * FromFrame, Y); };

	// The scale's ends sit fixed local pixels inside the frame, so stretching the slot only widens the tick spacing.
	const float FrameHalfWidth = Painter.LineHalfWidth(FrameThickness);
	const float ScaleTopY = Place(0.f, FrameTop).Y + FrameHalfWidth + TickTopGap;
	const float ScaleBottomY = Place(0.f, FrameBottom).Y - FrameHalfWidth - TickBottomGap;
	const auto ScaleY = [&](float Value) { return FMath::Lerp(ScaleBottomY, ScaleTopY, FMath::Clamp((Value - Min) / float(Max - Min), 0.f, 1.f)); };
	const auto OnScale = [&](float FromFrame, float Value) { return FVector2f(At(FromFrame, 0.f).X, ScaleY(Value)); };
	const auto TextOutward = [&](const FString& Text, const FSlateFontInfo& Font, const FVector2f& NearEdge, const FLinearColor& Color)
	{
		if (bLeft)
		{
			Painter.TextRightCenter(Layer, Text, Font, NearEdge, Color);
		}
		else
		{
			Painter.TextLeftCenter(Layer, Text, Font, NearEdge, Color);
		}
	};

	// One stroke so both corners are mitred; the spike starts at the upright's inner edge so a translucent frame does not double.
	Painter.Stroke(Layer, { At(-CapInward, FrameTop), At(0.f, FrameTop), At(0.f, FrameBottom), At(-CapInward, FrameBottom) }, FrameColor, FrameThickness);
	const FVector2f InnerEdge(-Outward * Painter.LineHalfWidth(FrameThickness), 0.f);
	Painter.Stroke(Layer, { At(0.f, SpikeY) + InnerEdge, At(-SpikeInward, SpikeY) }, FrameColor, FrameThickness);

	const FSlateFontInfo TickLabel = ResolveFont(Hud, TickLabelFont);
	const auto Tick = [&](int32 Step, bool bMajor)
	{
		const float Value = float(Step);
		const float Length = bMajor ? MajorTickLength : MinorTickLength;
		Painter.Lines(Layer, { OnScale(TickGap, Value), OnScale(TickGap + Length, Value) }, TickColor, bMajor ? MajorTickThickness : MinorTickThickness);
		if (bMajor)
		{
			TextOutward(FString::FromInt(Step), TickLabel, OnScale(TickGap + MajorTickLength + TickLabelGap, Value), TickLabelColor);
		}
	};
	if (ScaleBottomY > ScaleTopY)
	{
		for (int32 Value = Min; Value <= Max; Value += MinorStep)
		{
			Tick(Value, (Value - Min) % MajorStep == 0 || (bLabelMax && Value == Max));
		}
		if (bLabelMax && (Max - Min) % MinorStep != 0)
		{
			Tick(Max, true);
		}
	}

	TextOutward(Caption.ToString(), ResolveFont(Hud, CaptionFont), At(CaptionX, CaptionY), CaptionColor);

	// The box keeps its shape when the slot stretches: its tip follows the scale and the major ticks' far end.
	const bool bSpeed = Readout == EHudColumnReadout::Speed;
	const float Range = float(Max - Min);
	const TOptional<float> Sweep = Hud.GetPreviewSweep();
	const float Value = Sweep ? FMath::Lerp(Min - Range * SweepOvershoot, Max + Range * SweepOvershoot, *Sweep) : (bSpeed ? Frame.Speed : Frame.Distance);
	const FVector2f Tip = OnScale(TickGap + MajorTickLength + ReadoutGap, Value);
	const FVector2f Shoulder(Outward * BoxShoulder, BoxHalfHeight);
	const FVector2f End(Outward * (BoxShoulder + BoxLength), BoxHalfHeight);
	const TArray<FVector2f> Box = { Tip, Tip + FVector2f(Shoulder.X, -Shoulder.Y), Tip + FVector2f(End.X, -End.Y), Tip + End, Tip + Shoulder };
	Painter.Fill(Layer, Box, BoxFillColor);
	Painter.ClosedLoop(Layer, Box, BoxLineColor, BoxThickness);
	const FString ValueText = bSpeed ? FHudFormat::Speed(Value) : FHudFormat::Radius(Value);
	Painter.TextCenter(Layer, ValueText, ResolveFont(Hud, ReadoutFont), Tip + FVector2f(Outward * (BoxShoulder + BoxLength * 0.5f), 0.f), ReadoutColor);

	if (bShowEnergyBar)
	{
		// Gaps are local pixels from the frame's inner edges, so stretching the slot keeps them.
		const float NearX = At(0.f, 0.f).X - Outward * (FrameHalfWidth + EnergyBarGapX);
		const float FarX = NearX - Outward * EnergyBarWidth;
		const float FullTopY = Place(0.f, FrameTop).Y + FrameHalfWidth + EnergyBarGapY;
		const float BottomY = Place(0.f, FrameBottom).Y - FrameHalfWidth - EnergyBarGapY;

		// Track, then the true ratio, then the lagged fill on top of it.
		const auto Bar = [&](float Ratio, const FLinearColor& Color)
		{
			const float TopY = FMath::Lerp(BottomY, FullTopY, FMath::Clamp(Ratio, 0.f, 1.f));
			Painter.Rect(Layer, FVector2f(NearX, TopY), FVector2f(FarX, BottomY), Color);
		};
		Bar(1.f, BarTrackColor);
		Bar(Frame.Energy01, BarTargetColor);
		Bar(Hud.GetInstrument().DisplayEnergy, BarFillColor);
	}
}
