#include "UI/HudSpeedRequirementWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudState.h"

namespace HudSpeedRequirementLayout
{
	constexpr float CenterX = 480.f;
	constexpr float TitleY = 63.f;
	constexpr float BarY = 90.f;
	constexpr float AlertY = 122.f;

	FLinearColor Faded(const FLinearColor& Color, float Opacity)
	{
		return Color.CopyWithNewOpacity(Color.A * Opacity);
	}

	/** How far behind the head the streak's centre sits, as a share of its half length. */
	constexpr float StreakBackShare = 0.3f;
	/** Where the streak turns from white to the fill colour, as a share of its radii. */
	constexpr float StreakColorShare = 0.45f;
	constexpr float StreakColorAlpha = 0.9f;
	/** Strip stops along the fill; enough for the taper to read as a curve. */
	constexpr int32 FillStops = 16;

	using FPlace = TFunctionRef<FVector2f(float X, float Y)>;

	/** One cross-section of a strip: solid within CoreHalf of its centre line, fading out at GlowHalf. */
	struct FStripStop
	{
		float X = 0.f;
		float Alpha = 0.f;
		float CoreHalf = 0.f;
		float GlowHalf = 0.f;
	};

	/** A horizontal strip at Y through the stops, blended between them. */
	void PaintGlowStrip(const FHudPainter& Painter, uint32 Layer, FPlace Place, float Y, const TArray<FStripStop>& Stops, const FLinearColor& Color)
	{
		constexpr float RowAlphas[] = { 0.f, 1.f, 1.f, 0.f };
		constexpr int32 Rows = UE_ARRAY_COUNT(RowAlphas);

		TArray<FVector2f> Points;
		TArray<FLinearColor> Colors;
		TArray<SlateIndex> Indexes;
		for (const FStripStop& Stop : Stops)
		{
			const float RowOffsets[] = { -Stop.GlowHalf, -Stop.CoreHalf, Stop.CoreHalf, Stop.GlowHalf };
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				Points.Add(Place(Stop.X, Y + RowOffsets[Row]));
				Colors.Add(Faded(Color, Stop.Alpha * RowAlphas[Row]));
			}
		}
		for (int32 Stop = 0; Stop + 1 < Stops.Num(); ++Stop)
		{
			for (int32 Row = 0; Row + 1 < Rows; ++Row)
			{
				const SlateIndex A = SlateIndex(Stop * Rows + Row);
				const SlateIndex B = SlateIndex(A + Rows);
				Indexes.Append({ A, SlateIndex(A + 1), B, B, SlateIndex(A + 1), SlateIndex(B + 1) });
			}
		}
		Painter.GradientMesh(Layer, Points, Colors, Indexes);
	}

	/** One ring of an ellipse glow: its share of the ellipse's radii and its colour. */
	struct FGlowRing
	{
		float Share = 1.f;
		FLinearColor Color;
	};

	/** An ellipse around (X, Y), CentreColor at the centre and blended out through the rings. */
	void PaintGlowEllipse(const FHudPainter& Painter, uint32 Layer, FPlace Place, float X, float Y, float RadiusX, float RadiusY,
		const FLinearColor& CentreColor, const TArray<FGlowRing>& Rings)
	{
		constexpr int32 Segments = 24;
		const auto Ring = [](int32 RingIndex, int32 Segment) { return SlateIndex(1 + RingIndex * Segments + Segment % Segments); };

		TArray<FVector2f> Points = { Place(X, Y) };
		TArray<FLinearColor> Colors = { CentreColor };
		for (const FGlowRing& GlowRing : Rings)
		{
			for (int32 Segment = 0; Segment < Segments; ++Segment)
			{
				const float Angle = UE_TWO_PI * Segment / Segments;
				Points.Add(Place(X + RadiusX * GlowRing.Share * FMath::Cos(Angle), Y + RadiusY * GlowRing.Share * FMath::Sin(Angle)));
				Colors.Add(GlowRing.Color);
			}
		}
		TArray<SlateIndex> Indexes;
		for (int32 Segment = 0; Segment < Segments; ++Segment)
		{
			Indexes.Append({ 0, Ring(0, Segment), Ring(0, Segment + 1) });
			for (int32 RingIndex = 0; RingIndex + 1 < Rings.Num(); ++RingIndex)
			{
				const SlateIndex A = Ring(RingIndex, Segment);
				const SlateIndex B = Ring(RingIndex, Segment + 1);
				const SlateIndex C = Ring(RingIndex + 1, Segment);
				const SlateIndex D = Ring(RingIndex + 1, Segment + 1);
				Indexes.Append({ A, C, B, B, C, D });
			}
		}
		Painter.GradientMesh(Layer, Points, Colors, Indexes);
	}
}

UHudSpeedRequirementWidget::UHudSpeedRequirementWidget()
{
	DesignOrigin = FVector2f(300.f, 40.f);
	NaturalSize = FVector2f(360.f, 100.f);
	IntroFormat = NSLOCTEXT("FlightHUD", "SpeedRequirementIntro", "速度を{0}以上維持する");
	TitleFormat = NSLOCTEXT("FlightHUD", "SpeedRequirementTitle", "冷凍便：速度 {0} 以上");
	AlertFormat = NSLOCTEXT("FlightHUD", "SpeedRequirementAlert", "—  残り {0}秒  —");
	FailedText = NSLOCTEXT("FlightHUD", "SpeedRequirementFailedText", "冷凍便 失敗");
	TimeLimitIntroFormat = NSLOCTEXT("FlightHUD", "TimeLimitIntro", "制限時間{0}秒");
	TimeLimitTitleFormat = NSLOCTEXT("FlightHUD", "TimeLimitTitle", "特急便：残り {0}秒");
	TimeLimitFailedText = NSLOCTEXT("FlightHUD", "TimeLimitFailedText", "特急便 失敗");
	TitleFont = MakeHudFont(12.f, 0, true);
	AlertFont = MakeHudFont(12.f, 0, true);
	MessageFont = MakeHudFont(14.f, 0, true);

	TitleColor = FHudColors::Hex(0xffffff);
	SafeColor = FHudColors::Hex(0x7cff8a);
	RiskyColor = FHudColors::Hex(0xffd84d);
	HeadCoreColor = FHudColors::Hex(0xffffff);
	PulseColor = FHudColors::Hex(0xffffff);
	TickColor = FHudColors::Hex(0xffffff);
	WarningColor = FHudColors::Hex(0xff4d4d);
	IntroColor = FHudColors::Hex(0xffffff);
	TrackColor = FHudColors::Hex(0xffffff, 0.3f);
}

void UHudSpeedRequirementWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	using namespace HudSpeedRequirementLayout;
	const FHudSpeedRequirementState& State = Hud.GetSpeedRequirement();
	if (!State.IsVisible())
	{
		return;
	}
	const FHudSpeedRequirement& Requirement = State.Shown;
	const FSlateFontInfo Message = ResolveFont(Hud, MessageFont, MessageFontRole);

	if (const float Opacity = State.Intro.Opacity; Opacity > 0.f)
	{
		Painter.TextCenter(Layer, IntroTextOf(Requirement).ToString(), Message, Place(CenterX, BarY), Faded(IntroColor, Opacity));
	}
	if (const float Opacity = State.Bar.Opacity; Opacity > 0.f)
	{
		if (Requirement.bTextOnly)
		{
			Painter.TextCenter(Layer, TitleTextOf(Requirement).ToString(), Message, Place(CenterX, BarY), Faded(TitleColor, Opacity));
		}
		else
		{
			Painter.TextCenter(Layer, TitleTextOf(Requirement).ToString(), ResolveFont(Hud, TitleFont, TitleFontRole), Place(CenterX, TitleY), Faded(TitleColor, Opacity));
			PaintBar(State, Hud.GetFrame().Speed, Painter, Layer, Place, Opacity);
		}
	}
	if (const float Opacity = State.Alert.Opacity; Opacity > 0.f)
	{
		Painter.TextCenter(Layer, AlertTextOf(Requirement, State.ShownGraceLeftS).ToString(), ResolveFont(Hud, AlertFont, AlertFontRole), Place(CenterX, AlertY), Faded(WarningColor, Opacity));
	}
	if (const float Opacity = State.Failed.Opacity; Opacity > 0.f)
	{
		Painter.TextCenter(Layer, FailedTextOf(Requirement).ToString(), Message, Place(CenterX, BarY), Faded(WarningColor, Opacity));
	}
}

FText UHudSpeedRequirementWidget::IntroTextOf(const FHudSpeedRequirement& Requirement) const
{
	if (!Requirement.IntroText.IsEmpty())
	{
		return Requirement.IntroText;
	}
	return Requirement.TimeLeftS.IsSet()
		? FText::Format(TimeLimitIntroFormat, FText::AsNumber(FMath::RoundToInt(Requirement.TimeLimitS)))
		: FText::Format(IntroFormat, FText::AsNumber(FMath::RoundToInt(Requirement.ThresholdSpeed)));
}

FText UHudSpeedRequirementWidget::TitleTextOf(const FHudSpeedRequirement& Requirement) const
{
	if (!Requirement.TitleText.IsEmpty())
	{
		return Requirement.TitleText;
	}
	return Requirement.TimeLeftS.IsSet()
		? FText::Format(TimeLimitTitleFormat, FText::AsNumber(FMath::Max(0, FMath::CeilToInt(Requirement.TimeLeftS.GetValue()))))
		: FText::Format(TitleFormat, FText::AsNumber(FMath::RoundToInt(Requirement.ThresholdSpeed)));
}

FText UHudSpeedRequirementWidget::AlertTextOf(const FHudSpeedRequirement& Requirement, float GraceLeftS) const
{
	const FText& Format = Requirement.AlertFormat.IsEmpty() ? AlertFormat : Requirement.AlertFormat;
	return FText::Format(Format, FText::FromString(FString::Printf(TEXT("%.1f"), GraceLeftS)));
}

FText UHudSpeedRequirementWidget::FailedTextOf(const FHudSpeedRequirement& Requirement) const
{
	if (!Requirement.FailedText.IsEmpty())
	{
		return Requirement.FailedText;
	}
	return Requirement.TimeLeftS.IsSet() ? TimeLimitFailedText : FailedText;
}

void UHudSpeedRequirementWidget::PaintBar(const FHudSpeedRequirementState& State, float Speed, FHudPainter& Painter, uint32 Layer, const FPlacement& Place, float Opacity) const
{
	using namespace HudSpeedRequirementLayout;
	const float ThresholdSpeed = State.Shown.ThresholdSpeed;
	const bool bTimeLimit = State.Shown.TimeLeftS.IsSet();
	const float Left = CenterX - BarWidth * 0.5f;
	const float Right = Left + BarWidth;
	const auto BarX = [this, Left](float AtSpeed) { return Left + BarWidth * FMath::Clamp(AtSpeed / MaxSpeed, 0.f, 1.f); };

	const float EndFade = BarWidth * TrackEndFadeShare;
	const float TrackCore = TrackThickness * 0.5f;
	const float TrackGlow = TrackCore + TrackGlowWidth;
	PaintGlowStrip(Painter, Layer, Place, BarY,
		{ { Left, 0.f, TrackCore, TrackGlow }, { Left + EndFade, 1.f, TrackCore, TrackGlow }, { Right - EndFade, 1.f, TrackCore, TrackGlow },
			{ Right, 0.f, TrackCore, TrackGlow } },
		Faded(TrackColor, Opacity));

	const FLinearColor* FillColor = &WarningColor;
	const EHudSpeedMargin Margin = bTimeLimit
		? FHudSpeedMargin::OfTimeLeft(State.TimeLeftFraction(), State.Tuning.TimeLimitSafeFraction, State.Tuning.TimeLimitWarningFraction)
		: FHudSpeedMargin::Of(State.IsWarning(), Speed, ThresholdSpeed, RiskyMarginSpeed);
	switch (Margin)
	{
	case EHudSpeedMargin::Safe:
		FillColor = &SafeColor;
		break;
	case EHudSpeedMargin::Risky:
		FillColor = &RiskyColor;
		break;
	case EHudSpeedMargin::Warning:
		break;
	}
	const float FillOpacity = Opacity * State.FillBlinkAlpha();
	const float HeadX = bTimeLimit ? Left + BarWidth * State.TimeLeftFraction() : BarX(Speed);
	const float FillLength = HeadX - Left;
	if (FillLength > 0.f)
	{
		const auto TailStop = [this, Left, FillLength](float X, float Alpha)
		{
			const float Share = FMath::Clamp((X - Left) / FillLength, 0.f, 1.f);
			const float CoreHalf = 0.5f * FMath::Lerp(TailThickness, FillThickness, FMath::Pow(Share, TailTaperExponent));
			const float GlowHalf = CoreHalf + FillGlowWidth * CoreHalf / FMath::Max(0.5f * FillThickness, KINDA_SMALL_NUMBER);
			return FStripStop{ X, Alpha, CoreHalf, GlowHalf };
		};
		TArray<FStripStop> Tail;
		for (int32 Stop = 0; Stop <= FillStops; ++Stop)
		{
			const float Share = float(Stop) / FillStops;
			Tail.Add(TailStop(Left + FillLength * Share, Share));
		}
		PaintGlowStrip(Painter, Layer, Place, BarY, Tail, Faded(*FillColor, FillOpacity));

		for (const float Front : FHudEnergyFlow::PulseFronts(State.Clock, PulseRate, PulseSpacing, Left, HeadX))
		{
			const float FrontAlpha = (Front - Left) / FillLength;
			PaintGlowStrip(Painter, Layer, Place, BarY, { TailStop(FMath::Max(Left, Front - PulseLength), 0.f), TailStop(Front, FrontAlpha) },
				Faded(PulseColor, FillOpacity * PulseAlpha));
		}
	}

	if (!bTimeLimit)
	{
		const float TickX = BarX(ThresholdSpeed);
		const float HalfTick = ThresholdTickLength * 0.5f;
		Painter.Lines(Layer, { Place(TickX, BarY - HalfTick), Place(TickX, BarY + HalfTick) }, Faded(TickColor, Opacity), ThresholdTickThickness);
	}

	const float Swell = FMath::Exp(-FHudEnergyFlow::SinceArrival(State.Clock, PulseRate) * HeadPulseDecay);
	const float GlowRadius = HeadGlowRadius * (1.f + HeadPulseScale * Swell);
	const FLinearColor GlowCentre = Faded(*FillColor, FillOpacity * FMath::Min(1.f, HeadGlowAlpha + HeadPulseGlowAlpha * Swell));
	PaintGlowEllipse(Painter, Layer, Place, HeadX, BarY, GlowRadius, GlowRadius, GlowCentre, { { 1.f, GlowCentre.CopyWithNewOpacity(0.f) } });

	const FLinearColor Core = Faded(HeadCoreColor, FillOpacity);
	const FLinearColor StreakColor = Faded(*FillColor, FillOpacity * StreakColorAlpha);
	PaintGlowEllipse(Painter, Layer, Place, HeadX - HeadStreakLength * StreakBackShare, BarY, HeadStreakLength, HeadStreakHalfHeight, Core,
		{ { StreakColorShare, StreakColor }, { 1.f, StreakColor.CopyWithNewOpacity(0.f) } });
	PaintGlowEllipse(Painter, Layer, Place, HeadX, BarY, HeadRadius, HeadStreakHalfHeight * 0.5f, Core, { { 1.f, Core } });
}
