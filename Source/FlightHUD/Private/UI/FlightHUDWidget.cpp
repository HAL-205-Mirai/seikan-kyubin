#include "UI/FlightHUDWidget.h"

#include "Engine/FontFace.h"
#include "UI/HudPainter.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "UObject/SoftObjectPtr.h"
#include "Widgets/InvalidateWidgetReason.h"

namespace
{
	DEFINE_LOG_CATEGORY_STATIC(LogFlightHUD, Log, All);

	static TAutoConsoleVariable<int32> CVarHudDemo(
		TEXT("seikan.HudDemo"),
		0,
		TEXT("1 = drive the HUD from its own demo feed, 18 s a cycle: 0-3 normal flight, 3-6 combo build, ")
		TEXT("6-8 auto settle, 8-10 interrupt settle, 10-12 full cargo, 12-15 aiming, 15-18 free cam."),
		ECVF_Cheat);

	constexpr float DemoCycle = 18.f;
	constexpr float DemoComboStart = 3.f;
	constexpr float DemoSettleStart = 6.f;
	constexpr float DemoInterruptStart = 8.f;
	constexpr float DemoCargoStart = 10.f;
	constexpr float DemoAimStart = 12.f;
	constexpr float DemoFreeCamStart = 15.f;

	struct FDemoScoreEvent
	{
		float Time = 0.f;
		FHudEventLine Line;
	};

	const FDemoScoreEvent DemoScoreEvents[] =
	{
		{ 3.4f, { TEXT("納品"), 200.f, EHudEventKind::Delivery, 3 } },
		{ 4.1f, { TEXT("ニアミス"), 120.f, EHudEventKind::NearMiss, 1 } },
		{ 4.8f, { TEXT("連続納品"), 300.f, EHudEventKind::Delivery, 2 } },
	};

	void TextCenter(const FHudPainter& Painter, uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& Center, const FLinearColor& Color, float TextScale = 1.f)
	{
		const FVector2f Size = Painter.Measure(Text, Font);
		Painter.Text(Layer, Text, Font, Center - Size * TextScale * 0.5f, Color, TextScale);
	}

	void TextRightTop(const FHudPainter& Painter, uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& RightTop, const FLinearColor& Color)
	{
		Painter.Text(Layer, Text, Font, RightTop - FVector2f(Painter.Measure(Text, Font).X, 0.f), Color);
	}

	void TextRightCenter(const FHudPainter& Painter, uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& RightCenter, const FLinearColor& Color)
	{
		const FVector2f Size = Painter.Measure(Text, Font);
		Painter.Text(Layer, Text, Font, RightCenter - FVector2f(Size.X, Size.Y * 0.5f), Color);
	}

	void TextLeftCenter(const FHudPainter& Painter, uint32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& LeftCenter, const FLinearColor& Color)
	{
		const FVector2f Size = Painter.Measure(Text, Font);
		Painter.Text(Layer, Text, Font, LeftCenter - FVector2f(0.f, Size.Y * 0.5f), Color);
	}

	void ClosedLoop(const FHudPainter& Painter, uint32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness)
	{
		TArray<FVector2f> Loop = Points;
		if (Loop.Num() > 1)
		{
			Loop.Add(Points[0]);
		}
		Painter.Lines(Layer, MoveTemp(Loop), Color, Thickness);
	}

	FVector2f Polar(const FVector2f& Center, float Radius, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return Center + FVector2f(FMath::Cos(Radians), FMath::Sin(Radians)) * Radius;
	}

	/** Appends a quadratic curve, 8 segments as the contract asks; Out must already end at its start point. */
	void AppendQuad(TArray<FVector2f>& Out, const FVector2f& Control, const FVector2f& To, int32 Segments)
	{
		const FVector2f From = Out.Last();
		for (int32 Step = 1; Step <= Segments; ++Step)
		{
			const float T = float(Step) / float(Segments);
			const float U = 1.f - T;
			Out.Add(From * (U * U) + Control * (2.f * U * T) + To * (T * T));
		}
	}

	/**
	 * A composite font is valid before anything has read its file, so the evidence that the face parses is a glyph
	 * width. Slate draws a missing glyph from its fallback font, so Japanese coverage is asked of the face itself.
	 */
	bool IsUsableHudFont(const TSharedPtr<const FCompositeFont>& Font, const FFontData& FaceData)
	{
		// No renderer means no measurement, so the probe cannot pass and the HUD takes the engine font.
		FSlateRenderer* const Renderer = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetRenderer() : nullptr;
		if (!Renderer)
		{
			return false;
		}
		const FSlateFontInfo Probe(Font, 24.f);
		const bool bParses = Renderer->GetFontMeasureService()->Measure(FStringView(TEXT("W0")), Probe).X > 0.f;
		return bParses && Renderer->GetFontCache()->CanLoadCodepoint(FaceData, U'あ', EFontFallback::FF_NoFallback);
	}
}

void UFlightHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Style = StyleAsset.LoadSynchronous();
	if (!Style)
	{
		// The CDO is never written to, only read.
		Style = GetMutableDefault<UHudStyle>();
		UE_LOG(LogFlightHUD, Warning, TEXT("HUD style asset '%s' is missing: every colour, size and stroke is the class default."), *StyleAsset.ToString());
	}

	LoadFont();

	// Ticking needs nothing else; a collapsed widget would stop ticking, so it stays on and click-through.
	SetVisibility(ESlateVisibility::HitTestInvisible);

	UE_LOG(LogFlightHUD, Log, TEXT("HUD is on stub data: score, eligibility, energy, cargo and mode have no game source yet. "
		"seikan.HudDemo 1 replays the HUD's own demo feed."));
}

void UFlightHUDWidget::LoadFont()
{
	FontFace = Style->Typography.Font.LoadSynchronous();
	if (FontFace)
	{
		FTypefaceEntry Entry;
		Entry.Name = NAME_None;
		Entry.Font = FFontData(FontFace);
		const TSharedRef<FCompositeFont> FaceFont = MakeShared<FCompositeFont>();
		FaceFont->DefaultTypeface.Fonts.Add(Entry);
		if (IsUsableHudFont(FaceFont, Entry.Font))
		{
			CompositeFont = FaceFont;
			return;
		}
	}

	CompositeFont = FCoreStyle::GetDefaultFont();
	UE_LOG(LogFlightHUD, Warning, TEXT("HUD font '%s' is missing, does not parse, or has no Japanese glyphs: the engine default font is used."), *Style->Typography.Font.ToString());
}

void UFlightHUDWidget::BuildFonts()
{
	if (!CompositeFont.IsValid() || !Style)
	{
		return;
	}

	FontScale = Metrics.S;
	for (int32 Index = 0; Index < int32(EHudFont::Count); ++Index)
	{
		const FHudFontSpec& Spec = Style->GetFontSpec(EHudFont(Index));
		const float SizeLocal = Spec.bScreenPx ? Metrics.ScreenLen(Spec.Size) : Metrics.FontSize(Spec.Size);

		FFontOutlineSettings Outline;
		if (Spec.Outline > 0.f)
		{
			const float Unit = Spec.bScreenPx ? 1.f : Metrics.S;
			Outline.OutlineSize = FMath::Max(1, FMath::RoundToInt(0.35f * Spec.Outline * Unit / Metrics.SlateScale));
			Outline.OutlineColor = Style->Colors.Background;
			Outline.bSeparateFillAlpha = false;
		}

		FSlateFontInfo& Info = Fonts[Index];
		Info = FSlateFontInfo(CompositeFont, SizeLocal, NAME_None, Outline);
		Info.LetterSpacing = FMath::RoundToInt(Spec.Tracking * SizeLocal);
	}
}

void UFlightHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	Metrics.Update(MyGeometry);
	if (Metrics.S <= 0.f)
	{
		return; // not laid out yet
	}
	if (!FMath::IsNearlyEqual(FontScale, Metrics.S))
	{
		BuildFonts();
	}

	// UMG ticks widgets while the game is paused; the HUD's clock must not.
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}

	LastDemoTime = DemoTime;
	const float AdvancedDemoTime = FMath::Fmod(DemoTime + InDeltaTime, DemoCycle);
	if (AdvancedDemoTime < DemoTime && CVarHudDemo.GetValueOnGameThread() != 0)
	{
		// A new cycle starts from nothing: without this the total drops from its peak and old rows cross the seam.
		ResetHud();
	}
	else
	{
		DemoTime = AdvancedDemoTime;
	}

	Frame = GatherFrameInput();

	Instrument.Update(Frame.Energy01, InDeltaTime);
	for (const FHudEventLine& Line : Frame.NewEvents)
	{
		Combo.Push(Line);
	}
	if (Frame.bSettle)
	{
		Combo.Settle(Frame.Settle.Score, Frame.Settle.bInterrupt);
	}
	Combo.Update(InDeltaTime, Frame.Score, Frame.Mult);

	const TConstArrayView<FHudAimRing> Feed = Frame.Mode == EHudMode::FreeCam ? TConstArrayView<FHudAimRing>() : TConstArrayView<FHudAimRing>(Frame.Rings);
	Aim.Update(InDeltaTime, Feed);

	// SObjectWidget does not repaint a widget that only paints, so the next frame has to be asked for.
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UFlightHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!Style || !CompositeFont.IsValid() || Metrics.S <= 0.f)
	{
		return Layer;
	}

	FHudPainter Painter(OutDrawElements, AllottedGeometry);
	if (Style->Behaviour.bShowDesignGrid)
	{
		PaintGrid(Painter, uint32(++Layer));
	}
	PaintInstruments(Painter, uint32(++Layer));
	PaintScore(Painter, uint32(++Layer));
	PaintCrosshair(Painter, uint32(++Layer));
	PaintTrackFrame(Painter, uint32(++Layer));
	PaintRings(Painter, uint32(++Layer));
	PaintCargo(Painter, uint32(++Layer));
	PaintMode(Painter, uint32(++Layer));
	PaintStatus(Painter, uint32(++Layer));
	return Layer;
}

void UFlightHUDWidget::ResetHud()
{
	Combo.Reset();
	Aim.Reset();
	Frame = FHudFrameInput();
	Instrument.Reset(Frame.Energy01);
	DemoTime = 0.f;
	LastDemoTime = 0.f;
	Invalidate(EInvalidateWidgetReason::Paint);
}

FHudFrameInput UFlightHUDWidget::GatherFrameInput() const
{
	FHudFrameInput In;
	if (CVarHudDemo.GetValueOnGameThread() == 0)
	{
		// Distance 18 / energy 1 / cargo 5 of 5 are the frame input's defaults: the static screen before real data.
		In.Status = TEXT("TELEMETRY STUB / 計分・エネルギー・貨物は仮値");
		return In;
	}

	const float Time = DemoTime;

	In.HeadingDeg = FMath::Fmod(Time * 37.f, 360.f);
	In.Speed = 62.5f;
	In.Distance = 18.f + 60.f * FMath::Frac(Time / 6.f);
	In.Energy01 = 1.f - 0.55f * FMath::Frac(Time / 9.f);
	In.Score = Time < DemoSettleStart ? 850.f : (Time < DemoInterruptStart ? 1250.f : 1500.f);
	In.Mode = Time >= DemoFreeCamStart ? EHudMode::FreeCam : (Time >= DemoAimStart ? EHudMode::Aiming : EHudMode::Flight);
	In.Status = TEXT("NAV / 航路維持");

	if (Time >= DemoComboStart && Time < DemoSettleStart)
	{
		const float Build = Time - DemoComboStart;
		In.bComboActive = true;
		In.Mult = FMath::Min(FHudComboState::MultCap, 1.f + Build * 1.4f);
		In.Pool = 120 + int32(Build * 140.f);
		In.ComboTimeLeft = FMath::Max(0.f, 3.f - Build);
	}
	if (Time >= DemoCargoStart && Time < DemoAimStart)
	{
		In.CargoCount = In.CargoMax;
		In.bCargoFull = true;
	}
	if (In.Mode == EHudMode::Aiming)
	{
		// One target that has been held long enough to lock, one that has just appeared.
		In.Rings.Add(FHudAimRing{ 1, FVector2f(Metrics.ViewportPx.X * 0.5f - 150.f * Metrics.S, Metrics.ViewportPx.Y * 0.5f - 40.f * Metrics.S), 46.f * Metrics.S, 1.2f });
		In.Rings.Add(FHudAimRing{ 2, FVector2f(Metrics.ViewportPx.X * 0.5f + 170.f * Metrics.S, Metrics.ViewportPx.Y * 0.5f + 50.f * Metrics.S), 28.f * Metrics.S, 0.f });
		In.Status = TEXT("TARGETING / 2 目標");
	}
	if (In.Mode == EHudMode::FreeCam)
	{
		In.Status = TEXT("FREE CAM / 操縦停止");
	}

	for (const FDemoScoreEvent& Event : DemoScoreEvents)
	{
		if (LastDemoTime < Event.Time && Time >= Event.Time)
		{
			In.NewEvents.Add(Event.Line);
		}
	}
	if (LastDemoTime < DemoSettleStart && Time >= DemoSettleStart)
	{
		In.bSettle = true;
		In.Settle = { 400.f, false };
	}
	if (LastDemoTime < DemoInterruptStart && Time >= DemoInterruptStart)
	{
		In.bSettle = true;
		In.Settle = { 250.f, true };
	}

	return In;
}

void UFlightHUDWidget::PaintGrid(FHudPainter& Painter, uint32 Layer) const
{
	const FHudMetrics& M = Metrics;
	const auto D = [&M](float X, float Y) { return M.FromDesign(X, Y); };
	const FLinearColor GridColor = Style->Colors.Line.CopyWithNewOpacity(0.35f);
	const float Thin = M.ScreenLen(Style->Lines.GridPx);

	ClosedLoop(Painter, Layer, { D(0.f, 0.f), D(FHudMetrics::DesignW, 0.f), D(FHudMetrics::DesignW, FHudMetrics::DesignH), D(0.f, FHudMetrics::DesignH) }, GridColor, Thin);
	Painter.Lines(Layer, { D(FHudMetrics::DesignW * 0.5f, 0.f), D(FHudMetrics::DesignW * 0.5f, FHudMetrics::DesignH) }, GridColor, Thin);
	Painter.Lines(Layer, { D(0.f, FHudMetrics::DesignH * 0.5f), D(FHudMetrics::DesignW, FHudMetrics::DesignH * 0.5f) }, GridColor, Thin);
	for (float X = 0.f; X <= FHudMetrics::DesignW; X += 60.f)
	{
		Painter.Lines(Layer, { D(X, 0.f), D(X, FHudMetrics::DesignH) }, GridColor, Thin);
	}
	for (float Y = 0.f; Y <= FHudMetrics::DesignH; Y += 60.f)
	{
		Painter.Lines(Layer, { D(0.f, Y), D(FHudMetrics::DesignW, Y) }, GridColor, Thin);
	}

	const FString Readout = FString::Printf(TEXT("s=%.4f offsetX=%.1f offsetY=%.1f"), M.S, M.Offset.X, M.Offset.Y);
	Painter.Text(Layer, Readout, FCoreStyle::GetDefaultFontStyle("Regular", M.ScreenLen(12.f)), D(4.f, 4.f), FLinearColor::White);
}

void UFlightHUDWidget::PaintInstruments(FHudPainter& Painter, uint32 Layer) const
{
	if (Frame.Mode == EHudMode::FreeCam)
	{
		return;
	}

	const FHudMetrics& M = Metrics;
	const FHudColors& Colors = Style->Colors;
	const FHudLines& Lines = Style->Lines;
	const auto D = [&M](float X, float Y) { return M.FromDesign(X, Y); };

	// Frame: two uprights with their end caps, and the short inward spikes at y=189.
	const FLinearColor FrameColor = Colors.Line;
	const float FrameThickness = M.DesignLen(Lines.Frame);
	const float HeadingThickness = M.DesignLen(Lines.Heading);
	Painter.Lines(Layer, { D(240.f, 135.f), D(240.f, 405.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(720.f, 135.f), D(720.f, 405.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(240.f, 135.f), D(250.f, 135.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(240.f, 405.f), D(250.f, 405.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(720.f, 135.f), D(710.f, 135.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(720.f, 405.f), D(710.f, 405.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(240.f, 189.f), D(246.f, 189.f) }, FrameColor, FrameThickness);
	Painter.Lines(Layer, { D(720.f, 189.f), D(714.f, 189.f) }, FrameColor, FrameThickness);

	// Heading ruler: 11 fixed slots of 9 degrees, only the majors labelled.
	const float Yaw = FMath::Fmod(FMath::Fmod(Frame.HeadingDeg, 360.f) + 360.f, 360.f);
	const float First = FMath::CeilToFloat((Yaw - 44.f) / 9.f) * 9.f;
	const float Last = FMath::FloorToFloat((Yaw + 44.f) / 9.f) * 9.f;
	int32 Slots = 0;
	for (float Value = First; Value <= Last + KINDA_SMALL_NUMBER && Slots < 11; Value += 9.f, ++Slots)
	{
		const float X = 480.f + FHudMath::Wrap180(Value - Yaw) * 3.196f;
		const float Remainder = FMath::Fmod(FMath::Fmod(Value, 45.f) + 45.f, 45.f);
		const bool bMajor = FMath::Abs(Remainder) < 0.01f || FMath::Abs(Remainder - 45.f) < 0.01f;
		Painter.Lines(Layer, { D(X, 79.5f), D(X, bMajor ? 70.5f : 75.f) }, Colors.Ink.CopyWithNewOpacity(bMajor ? 1.f : 0.65f), HeadingThickness);
		if (bMajor)
		{
			TextCenter(Painter, Layer, FHudFormat::Compass(Value), Font(EHudFont::Compass), D(X, 62.3f), Colors.Muted);
		}
	}

	TextCenter(Painter, Layer, FHudFormat::Heading(Frame.HeadingDeg), Font(EHudFont::Heading), D(480.f, 48.f), Colors.Hot);

	const TArray<FVector2f> Caret = { D(475.f, 90.5f), D(485.f, 90.5f), D(480.f, 84.4f) };
	Painter.Fill(Layer, Caret, Colors.Background);
	ClosedLoop(Painter, Layer, Caret, Colors.Ink, M.DesignLen(Lines.Caret));

	// Speed and radius scales. Their titles sit at 0.65 of the muted colour.
	const FLinearColor GroupColor = Colors.Muted.CopyWithNewOpacity(Colors.Muted.A * 0.65f);
	const float TickThickness = M.DesignLen(Lines.Tick);
	for (int32 Value = 0; Value <= 120; Value += 10)
	{
		const float Y = 351.5f - Value * 1.3f;
		const bool bMajor = Value % 50 == 0 || Value == 120;
		Painter.Lines(Layer, { D(bMajor ? 213.3f : 222.6f, Y), D(232.f, Y) }, Colors.Muted, TickThickness);
		if (bMajor)
		{
			TextRightCenter(Painter, Layer, FString::FromInt(Value), Font(EHudFont::TickLabel), D(200.6f, Y), Colors.Muted);
		}
	}
	TextCenter(Painter, Layer, TEXT("SPD / U·S-1"), Font(EHudFont::Caption), D(210.9f, 173.4f), GroupColor);

	for (int32 Value = 0; Value <= 260; Value += 20)
	{
		const float Y = 351.5f - Value * 0.6f;
		const bool bMajor = Value % 100 == 0;
		Painter.Lines(Layer, { D(728.f, Y), D(bMajor ? 746.f : 736.6f, Y) }, Colors.Muted, TickThickness);
		if (bMajor)
		{
			TextLeftCenter(Painter, Layer, FString::FromInt(Value), Font(EHudFont::TickLabel), D(752.f, Y), Colors.Muted);
		}
	}
	TextCenter(Painter, Layer, TEXT("RAD / U"), Font(EHudFont::Caption), D(750.5f, 172.5f), GroupColor);

	// Value boxes: a rectangle with a pointed inner end, filled so the ticks behind do not show through.
	const float SpeedY = 351.5f - FMath::Clamp(Frame.Speed, 0.f, 120.f) * 1.3f;
	const float RadiusY = 351.5f - FMath::Clamp(Frame.Distance, 0.f, 260.f) * 0.6f;
	const float BoxThickness = M.DesignLen(Lines.ValueBox);

	const TArray<FVector2f> SpeedBox = { D(111.6f, SpeedY - 10.5f), D(164.6f, SpeedY - 10.5f), D(175.f, SpeedY), D(164.6f, SpeedY + 10.5f), D(111.6f, SpeedY + 10.5f) };
	Painter.Fill(Layer, SpeedBox, Colors.Background);
	ClosedLoop(Painter, Layer, SpeedBox, Colors.Ink, BoxThickness);
	TextCenter(Painter, Layer, FHudFormat::Speed(Frame.Speed), Font(EHudFont::Readout), D(138.f, SpeedY), Colors.Hot);

	const TArray<FVector2f> RadiusBox = { D(852.6f, RadiusY - 10.5f), D(800.4f, RadiusY - 10.5f), D(790.f, RadiusY), D(800.4f, RadiusY + 10.5f), D(852.6f, RadiusY + 10.5f) };
	Painter.Fill(Layer, RadiusBox, Colors.Background);
	ClosedLoop(Painter, Layer, RadiusBox, Colors.Ink, BoxThickness);
	TextCenter(Painter, Layer, FHudFormat::Radius(Frame.Distance), Font(EHudFont::Readout), D(821.3f, RadiusY), Colors.Hot);

	// Energy bar: track, then the true ratio, then the lagged fill on top of it.
	const float Ratio = FMath::Clamp(Frame.Energy01, 0.f, 1.f);
	Painter.Rect(Layer, D(246.f, 147.f), D(250.f, 393.f), Colors.BarTrack);
	Painter.Rect(Layer, D(246.f, 147.f + 246.f * (1.f - Ratio)), D(250.f, 393.f), Colors.BarDesired);
	Painter.Rect(Layer, D(246.f, 147.f + 246.f * (1.f - FMath::Clamp(Instrument.DisplayEnergy, 0.f, 1.f))), D(250.f, 393.f), Colors.Ink);
}

void UFlightHUDWidget::PaintScore(FHudPainter& Painter, uint32 Layer) const
{
	const FHudMetrics& M = Metrics;
	const FHudColors& Colors = Style->Colors;
	const auto D = [&M](float X, float Y) { return M.FromDesign(X, Y); };

	TextRightTop(Painter, Layer, TEXT("SCORE"), Font(EHudFont::ScoreLabel), D(777.2f, 100.f), Colors.Muted);
	TextRightTop(Painter, Layer, FHudFormat::Score(Combo.DisplayTotal), Font(EHudFont::ScoreValue), D(777.2f, 120.f), Colors.Hot);

	if (!Frame.bComboActive && !Combo.bGhost)
	{
		return;
	}

	if (!Combo.bGhost)
	{
		// The combo row is one centred run of pool, separator and mult; the mult grows from its own centre.
		const FString PoolText = FHudFormat::Score(float(Frame.Pool));
		const FString SeparatorText = TEXT("\u00A0×\u00A0");
		const FString MultText = FHudFormat::Mult(Frame.Mult);
		const FSlateFontInfo& ComboFont = Font(EHudFont::Combo);

		const float PoolWidth = Painter.Measure(PoolText, ComboFont).X;
		const float SeparatorWidth = Painter.Measure(SeparatorText, ComboFont).X;
		const float MultWidth = Painter.Measure(MultText, ComboFont).X;
		const float Total = PoolWidth + SeparatorWidth + MultWidth;
		const float Left = D(FHudComboState::RowX, FHudComboState::RowY).X - Total * 0.5f;
		const float Top = D(FHudComboState::RowX, FHudComboState::RowY).Y - Painter.Measure(MultText, ComboFont).Y * 0.5f;

		const bool bAtCap = Frame.Mult >= FHudComboState::MultCap - KINDA_SMALL_NUMBER;
		const FLinearColor MultColor = bAtCap ? Colors.Hot : Colors.Ink;

		Painter.Text(Layer, PoolText, ComboFont, FVector2f(Left, Top), Colors.Ink);
		Painter.Text(Layer, SeparatorText, ComboFont, FVector2f(Left + PoolWidth, Top), Colors.Ink);

		const float MultScale = 1.f + 0.25f * Combo.Punch;
		const FVector2f MultSize = Painter.Measure(MultText, ComboFont) * MultScale;
		const FVector2f MultCenter(Left + PoolWidth + SeparatorWidth + MultWidth * 0.5f, Top + Painter.Measure(MultText, ComboFont).Y * 0.5f);
		Painter.Text(Layer, MultText, ComboFont, MultCenter - MultSize * 0.5f, MultColor, MultScale);

		// The timer bar blinks at 4 Hz during its last second.
		Painter.Rect(Layer, D(428.75f, 436.f), D(520.75f, 438.f), Colors.BarDesired);
		const float Filled = FMath::Clamp(Frame.ComboTimeLeft / 3.f, 0.f, 1.f);
		if (Filled > 0.f)
		{
			const bool bBlinkOn = FMath::Fmod(Combo.Blink, 0.25f) < 0.125f;
			const float Alpha = Frame.ComboTimeLeft > 0.f && Frame.ComboTimeLeft < 1.f && !bBlinkOn ? 0.2f : 1.f;
			Painter.Rect(Layer, D(428.75f, 436.f), D(428.75f + 92.f * Filled, 438.f), Colors.Ink.CopyWithNewOpacity(Alpha));
		}
	}

	for (const FHudComboEvent& Event : Combo.Events)
	{
		const float Ladder = Event.Index == 0 ? 1.f : (Event.Index == 1 ? 0.7f : 0.45f);
		const float Alpha = FHudComboEvent::Opacity(Event.Age) * Ladder;
		// Y follows the slot; the entry offset rides on top of it, so a new row slides in over the chase.
		const float LineY = Event.Y + FHudComboEvent::Offset(Event.Age);
		TextCenter(Painter, Layer, Event.Text, Font(EHudFont::Event), D(FHudComboState::RowX, LineY), Colors.Ink.CopyWithNewOpacity(Alpha), FHudComboEvent::Scale(Event.Age));
	}

	if (Combo.bGhost)
	{
		const FString GhostText = FHudFormat::Ghost(Combo.GhostScore);
		const FSlateFontInfo& GhostFont = Font(EHudFont::Settle);
		const float HalfWidthDesign = Painter.Measure(GhostText, GhostFont).X / M.DesignLen(1.f);
		const FVector2f Center = D(Combo.GhostX(HalfWidthDesign), Combo.GhostY());
		const FLinearColor GhostColor = (Combo.bGhostInterrupt ? Colors.Interrupt : Colors.Ink).CopyWithNewOpacity(Combo.GhostOpacity());
		TextCenter(Painter, Layer, GhostText, GhostFont, Center, GhostColor);
	}
}

void UFlightHUDWidget::PaintCrosshair(FHudPainter& Painter, uint32 Layer) const
{
	if (Frame.Mode == EHudMode::Flight)
	{
		return;
	}

	const FHudMetrics& M = Metrics;
	const FHudColors& Colors = Style->Colors;
	const float Size = FMath::Min(0.0259f * M.ViewportPx.Y, 0.0461f * M.ViewportPx.X);
	const float Thickness = FMath::Max(1.f, Size * 1.5f / 14.f);

	const FVector2f Center = M.FromScreen(M.ViewportPx.X * 0.5f, M.ViewportPx.Y * 0.5f);
	const float HalfWidth = M.ScreenLen(Size) * 0.5f;
	const float HalfThickness = M.ScreenLen(Thickness) * 0.5f;
	const FVector2f Shadow(0.f, M.ScreenLen(1.f));

	Painter.Rect(Layer, Center - FVector2f(HalfWidth, HalfThickness) + Shadow, Center + FVector2f(HalfWidth, HalfThickness) + Shadow, Colors.Background);
	Painter.Rect(Layer, Center - FVector2f(HalfThickness, HalfWidth) + Shadow, Center + FVector2f(HalfThickness, HalfWidth) + Shadow, Colors.Background);
	Painter.Rect(Layer, Center - FVector2f(HalfWidth, HalfThickness), Center + FVector2f(HalfWidth, HalfThickness), Colors.Hot);
	Painter.Rect(Layer, Center - FVector2f(HalfThickness, HalfWidth), Center + FVector2f(HalfThickness, HalfWidth), Colors.Hot);
}

void UFlightHUDWidget::PaintTrackFrame(FHudPainter& Painter, uint32 Layer) const
{
	if (Frame.Mode == EHudMode::Flight)
	{
		return;
	}

	const FHudMetrics& M = Metrics;
	const FLinearColor Color = Style->Colors.BluePale.CopyWithNewOpacity(0.55f);
	const float Thickness = M.ScreenLen(Style->Lines.TrackFramePx);

	const FVector2f Center = M.FromScreen(M.ViewportPx.X * 0.5f, M.ViewportPx.Y * 0.5f);
	const float Left = Center.X - M.DesignLen(180.f);
	const float Right = Center.X + M.DesignLen(180.f);
	const float Top = Center.Y - M.DesignLen(101.25f);
	const float Bottom = Center.Y + M.DesignLen(101.25f);
	const float Corner = M.DesignLen(14.f);

	// Only the two side brackets: a top-left corner, a straight edge, a bottom-left corner.
	TArray<FVector2f> LeftBracket = { FVector2f(Left + 2.f * Corner, Top), FVector2f(Left + Corner, Top) };
	AppendQuad(LeftBracket, FVector2f(Left, Top), FVector2f(Left, Top + Corner), 8);
	LeftBracket.Add(FVector2f(Left, Bottom - Corner));
	AppendQuad(LeftBracket, FVector2f(Left, Bottom), FVector2f(Left + Corner, Bottom), 8);
	LeftBracket.Add(FVector2f(Left + 2.f * Corner, Bottom));
	Painter.Lines(Layer, MoveTemp(LeftBracket), Color, Thickness);

	TArray<FVector2f> RightBracket = { FVector2f(Right - 2.f * Corner, Top), FVector2f(Right - Corner, Top) };
	AppendQuad(RightBracket, FVector2f(Right, Top), FVector2f(Right, Top + Corner), 8);
	RightBracket.Add(FVector2f(Right, Bottom - Corner));
	AppendQuad(RightBracket, FVector2f(Right, Bottom), FVector2f(Right - Corner, Bottom), 8);
	RightBracket.Add(FVector2f(Right - 2.f * Corner, Bottom));
	Painter.Lines(Layer, MoveTemp(RightBracket), Color, Thickness);

	const FVector2f LabelCenter = M.FromScreen(M.ViewportPx.X * 0.5f, M.ViewportPx.Y * 0.5f - 89.25f * M.S);
	TextCenter(Painter, Layer, TEXT("TRACK"), Font(EHudFont::TrackLabel), LabelCenter, Style->Colors.Blue);
}

void UFlightHUDWidget::PaintRings(FHudPainter& Painter, uint32 Layer) const
{
	if (Frame.Mode == EHudMode::Flight)
	{
		return;
	}

	const FHudMetrics& M = Metrics;
	const FHudColors& Colors = Style->Colors;
	const float Thickness = M.ScreenLen(Style->Lines.RingPx);

	for (const FHudAimRing& Ring : Aim.Rings)
	{
		const FVector2f Center = M.FromScreen(Ring.ScreenPos.X, Ring.ScreenPos.Y);
		const float Radius = M.ScreenLen(FHudAimState::Radius(Ring.ProjectedRadiusPx)) * FHudAimState::Scale(Ring.Age);
		const float Spin = FHudAimState::Spin(Ring.Age);
		const FLinearColor Color = (FHudAimState::IsLocked(Ring.Age) ? Colors.RingLocked : Colors.RingAcquiring).CopyWithNewOpacity(FHudAimState::Opacity(Ring.Age));

		for (int32 Arc = 0; Arc < 4; ++Arc)
		{
			TArray<FVector2f> Points;
			Points.Reserve(9);
			for (int32 Step = 0; Step <= 8; ++Step)
			{
				Points.Add(Polar(Center, Radius, Arc * 90.f + Spin - 38.f + 76.f * Step / 8.f));
			}
			Painter.Lines(Layer, MoveTemp(Points), Color, Thickness);
		}
		for (int32 Spike = 0; Spike < 4; ++Spike)
		{
			const float Degrees = 45.f * (2 * Spike + 1) + Spin;
			Painter.Lines(Layer, { Polar(Center, Radius - M.ScreenLen(10.f), Degrees), Polar(Center, Radius + M.ScreenLen(10.f), Degrees) }, Color, Thickness);
		}

		const float Cross = M.ScreenLen(5.f);
		Painter.Lines(Layer, { Center - FVector2f(Cross, 0.f), Center + FVector2f(Cross, 0.f) }, Color, Thickness);
		Painter.Lines(Layer, { Center - FVector2f(0.f, Cross), Center + FVector2f(0.f, Cross) }, Color, Thickness);
	}
}

void UFlightHUDWidget::PaintCargo(FHudPainter& Painter, uint32 Layer) const
{
	const FHudMetrics& M = Metrics;
	const FHudColors& Colors = Style->Colors;

	const FString Label = FString::Printf(TEXT("CARGO / %d"), Frame.CargoMax);
	const FString Value = FString::Printf(TEXT("%d/%d"), Frame.CargoCount, Frame.CargoMax);
	const FVector2f ValueSize = Painter.Measure(Value, Font(EHudFont::CargoValue));

	const float Right = M.ScreenLen(M.ViewportPx.X - 28.f);
	const float Bottom = M.ScreenLen(M.ViewportPx.Y - 26.f);
	const float BoxWidth = FMath::Max(M.ScreenLen(88.f), ValueSize.X + M.ScreenLen(20.f));
	const float BoxHeight = ValueSize.Y + M.ScreenLen(2.f);
	const FVector2f BoxMax(Right, Bottom);
	const FVector2f BoxMin = BoxMax - FVector2f(BoxWidth, BoxHeight);

	// Three or four growing outlines stand in for the glow; the total spread is 8 px.
	if (Frame.bCargoFull)
	{
		for (int32 Ring = 4; Ring >= 1; --Ring)
		{
			const float Spread = M.ScreenLen(8.f) * Ring / 4.f;
			const FLinearColor Glow = Colors.FullLoad.CopyWithNewOpacity(0.65f * (1.f - 0.25f * (Ring - 1)));
			Painter.Lines(Layer, { BoxMin - FVector2f(Spread, Spread), FVector2f(BoxMax.X + Spread, BoxMin.Y - Spread), BoxMax + FVector2f(Spread, Spread), FVector2f(BoxMin.X - Spread, BoxMax.Y + Spread), BoxMin - FVector2f(Spread, Spread) }, Glow, M.ScreenLen(Style->Lines.CargoGlowPx));
		}
	}

	Painter.Rect(Layer, BoxMin, BoxMax, Colors.CargoBoxFill);
	const FLinearColor Edge = Frame.bCargoFull ? Colors.FullLoad : Colors.Line;
	Painter.Lines(Layer, { BoxMin, FVector2f(BoxMax.X, BoxMin.Y), BoxMax, FVector2f(BoxMin.X, BoxMax.Y), BoxMin }, Edge, M.ScreenLen(Style->Lines.CargoEdgePx));
	Painter.Text(Layer, Value, Font(EHudFont::CargoValue), BoxMin + FVector2f((BoxWidth - ValueSize.X) * 0.5f, M.ScreenLen(1.f)), Frame.bCargoFull ? Colors.FullLoad : Colors.Ink);

	const FVector2f LabelSize = Painter.Measure(Label, Font(EHudFont::CargoLabel));
	Painter.Text(Layer, Label, Font(EHudFont::CargoLabel), FVector2f(Right - LabelSize.X, BoxMin.Y - M.ScreenLen(6.f) - LabelSize.Y), Colors.Muted);
}

void UFlightHUDWidget::PaintMode(FHudPainter& Painter, uint32 Layer) const
{
	const FString Text = Frame.Mode == EHudMode::FreeCam ? TEXT("FREE CAM / SHIP PARKED") : TEXT("NAV / CARGO DELIVERY");
	Painter.Text(Layer, Text, Font(EHudFont::Mode), FVector2f(Metrics.ScreenLen(28.f), Metrics.ScreenLen(24.f)), Style->Colors.Muted);
}

void UFlightHUDWidget::PaintStatus(FHudPainter& Painter, uint32 Layer) const
{
	if (Frame.Status.IsEmpty())
	{
		return;
	}
	const FHudMetrics& M = Metrics;
	const FVector2f Size = Painter.Measure(Frame.Status, Font(EHudFont::Status));
	Painter.Text(Layer, Frame.Status, Font(EHudFont::Status), FVector2f(M.ScreenLen(28.f), M.ScreenLen(M.ViewportPx.Y - 18.f) - Size.Y), Style->Colors.Muted);
}
