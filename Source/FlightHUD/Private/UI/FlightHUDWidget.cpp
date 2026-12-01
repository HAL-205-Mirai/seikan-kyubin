#include "UI/FlightHUDWidget.h"

#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "UI/HudAnimationConfig.h"
#include "UI/HudDataSource.h"
#include "UI/HudScoreWidget.h"

namespace
{
	DEFINE_LOG_CATEGORY_STATIC(LogFlightHUD, Log, All);

	static TAutoConsoleVariable<int32> CVarHudDemo(
		TEXT("skkb.HudDemo"),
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

	const FHudEventLine PreviewSharpTurn = { TEXT("SHARP TURN"), 100.f, EHudEventKind::NearMiss, 1 };
	const FHudEventLine PreviewDelivery = { TEXT("DELIVERY"), 400.f, EHudEventKind::Delivery, 1 };
	const FHudEventLine PreviewNearMiss = { TEXT("BOOST NEAR MISS"), 300.f, EHudEventKind::NearMiss, 1 };
	constexpr float PreviewMultStep = 0.4f;
	constexpr float PreviewComboTime = 3.f;
	constexpr float PreviewSweepPeriod = 6.f;
	constexpr float PreviewRoundIntroDuration = 5.f;
	/** The preview opening ends this long after its end, once the HUD's reveal is over. */
	constexpr float PreviewRoundIntroTail = 2.f;
	/** The preview closing ends after the default timeline's HUD has come back, plus a second. */
	constexpr float PreviewRoundEndLength = 7.f;

	/** Slate draws no glyph for a typeface name the family does not have, so take the family's own first name. */
	FName FirstTypefaceName(const FCompositeFont* Composite)
	{
		return Composite && !Composite->DefaultTypeface.Fonts.IsEmpty() ? Composite->DefaultTypeface.Fonts[0].Name : NAME_None;
	}
}

FSlateFontInfo UFlightHUDWidget::WithHudFace(FSlateFontInfo FontInfo) const
{
	if (Font)
	{
		FontInfo.FontObject = Font;
		FontInfo.CompositeFont.Reset();
		FontInfo.TypefaceFontName = FirstTypefaceName(Font->GetCompositeFont());
	}
	else
	{
		FontInfo.FontObject = nullptr;
		FontInfo.CompositeFont = FCoreStyle::GetDefaultFont();
		FontInfo.TypefaceFontName = FirstTypefaceName(FontInfo.CompositeFont.Get());
	}
	return FontInfo;
}

FSlateFontInfo UFlightHUDWidget::WithRoleFace(FSlateFontInfo FontInfo, FName Role) const
{
	return WithHudFace(MoveTemp(FontInfo));
}

void UFlightHUDWidget::SetDataSource(UHudDataSource* InDataSource)
{
	DataSource = InDataSource;
	UE_LOG(LogFlightHUD, Log, TEXT("HUD data source: %s."), DataSource ? *DataSource->GetClass()->GetName() : TEXT("none, stub values"));
}

void UFlightHUDWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	ApplyFontToTextBlocks();

	// A collapsed widget stops ticking, so only lift a visibility that can still be hit; Collapsed stays as set.
	if (GetVisibility() != ESlateVisibility::Collapsed)
	{
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UFlightHUDWidget::ApplyFontToTextBlocks()
{
	const auto ApplyRoleFace = [this](UTextBlock* Text, FName Role)
	{
		if (Text)
		{
			Text->SetFont(WithRoleFace(Text->GetFont(), Role));
		}
	};
	ApplyRoleFace(ModeText, ModeTextFontRole);
	ApplyRoleFace(StatusText, StatusTextFontRole);
}

bool UFlightHUDWidget::IsPreview() const
{
	const UWorld* const World = GetWorld();
	return IsDesignTime() || (World && World->WorldType == EWorldType::EditorPreview);
}

bool UFlightHUDWidget::UsesDemoCycle() const
{
	return IsPreview() ? PreviewSource == EHudPreviewSource::Cycle : CVarHudDemo.GetValueOnGameThread() != 0;
}

void UFlightHUDWidget::PreviewEventSharpTurn()
{
	QueuePreviewEvent(PreviewSharpTurn);
}

void UFlightHUDWidget::PreviewEventDelivery()
{
	QueuePreviewEvent(PreviewDelivery);
}

void UFlightHUDWidget::PreviewEventNearMiss()
{
	QueuePreviewEvent(PreviewNearMiss);
}

void UFlightHUDWidget::PreviewSettle()
{
	QueuePreviewSettle(false);
}

void UFlightHUDWidget::PreviewInterrupt()
{
	QueuePreviewSettle(true);
}

void UFlightHUDWidget::PreviewReset()
{
	ResetHud();
}

void UFlightHUDWidget::PreviewBannerPickup()
{
	PendingPreviewBanners.Add(EHudBannerKind::Pickup);
}

void UFlightHUDWidget::PreviewBannerDelivery()
{
	PendingPreviewBanners.Add(EHudBannerKind::Delivery);
}

void UFlightHUDWidget::PreviewBannerPerfectDelivery()
{
	PendingPreviewBanners.Add(EHudBannerKind::PerfectDelivery);
}

void UFlightHUDWidget::PreviewBannerRulePickup()
{
	PendingPreviewBanners.Add(EHudBannerKind::RulePickup);
}

void UFlightHUDWidget::PreviewBannerRuleFailedDelivery()
{
	PendingPreviewBanners.Add(EHudBannerKind::RuleFailedDelivery);
}

void UFlightHUDWidget::PreviewBannerTimeLimitPickup()
{
	PendingPreviewBanners.Add(EHudBannerKind::TimeLimitPickup);
}

void UFlightHUDWidget::PreviewRoundIntro()
{
	PreviewRoundIntroAge = 0.f;
}

void UFlightHUDWidget::PreviewRoundEnd()
{
	PreviewRoundEndAge = 0.f;
}

void UFlightHUDWidget::PreviewSweepReadouts()
{
	bPreviewSweep = !bPreviewSweep;
	PreviewSweepTime = 0.f;
}

TOptional<float> UFlightHUDWidget::GetPreviewSweep() const
{
	if (!bPreviewSweep || !IsPreview())
	{
		return {};
	}
	return 1.f - FMath::Abs(2.f * FMath::Frac(PreviewSweepTime / PreviewSweepPeriod) - 1.f);
}

void UFlightHUDWidget::QueuePreviewEvent(const FHudEventLine& Line)
{
	PendingPreviewEvents.Add(Line);
	PreviewPool += Line.Base;
	PreviewMult = FMath::Min(FHudComboState::MultCap, PreviewMult + PreviewMultStep);
	PreviewComboTimeLeft = PreviewComboTime;
}

void UFlightHUDWidget::QueuePreviewSettle(bool bInterrupt)
{
	const float Settled = PreviewPool * PreviewMult;
	PendingPreviewSettle = FHudSettle{ Settled, bInterrupt };
	PreviewBankedScore += Settled;
	PreviewPool = 0.f;
	PreviewMult = 1.f;
	PreviewComboTimeLeft = 0.f;
}

void UFlightHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickHud(MyGeometry, InDeltaTime);
}

void UFlightHUDWidget::TickInDesigner()
{
	if (!IsDesignTime() || LastDesignerTickFrame == GFrameCounter)
	{
		return;
	}
	LastDesignerTickFrame = GFrameCounter;
	TickHud(GetCachedGeometry(), FApp::GetDeltaTime());
}

void UFlightHUDWidget::TickHud(const FGeometry& MyGeometry, float InDeltaTime)
{
	Metrics.Update(MyGeometry);
	// Tick space starts at the desktop and paint space at the window; the overlays convert in paint space.
	Metrics.ViewportOriginPx = FVector2f(GetPaintSpaceGeometry().GetAbsolutePosition());
	if (Metrics.S <= 0.f)
	{
		return; // not laid out yet
	}

	// UMG ticks widgets while the game is paused; the HUD's clock must not.
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}

	LastDemoTime = DemoTime;
	if (UsesDemoCycle())
	{
		const float AdvancedDemoTime = FMath::Fmod(DemoTime + InDeltaTime, DemoCycle);
		if (AdvancedDemoTime < DemoTime)
		{
			// A new cycle starts from nothing: without this the total drops from its peak and old rows cross the seam.
			ResetHud();
		}
		else
		{
			DemoTime = AdvancedDemoTime;
		}
	}

	Frame = GatherFrameInput(InDeltaTime);
	if (Frame.bReset)
	{
		// ResetHud would wipe the frame just gathered and fill the energy bar from the default.
		HudResetForNewSession(Combo, Aim, Instrument, Frame.Energy01);
		Banner.Reset();
		SpeedRequirement.Reset();
	}
	Combo.Tuning = AnimationConfig ? AnimationConfig->Combo : FHudComboTuning();
	Banner.Tuning = AnimationConfig ? AnimationConfig->Banner : FHudBannerTuning();
	SpeedRequirement.Tuning = AnimationConfig ? AnimationConfig->SpeedRequirement : FHudSpeedRequirementTuning();
	RoundIntro.Tuning = AnimationConfig ? AnimationConfig->RoundIntro : FHudRoundIntroTuning();
	RoundIntro.Slam = Banner.Tuning;
	RoundIntro.bRoundWaiting = Frame.bRoundWaiting;
	RoundIntro.Update(Frame.RoundIntroAgeS, Frame.RoundIntroDurationS);
	RoundEnd.Tuning = AnimationConfig ? AnimationConfig->RoundEnd : FHudRoundEndTuning();
	RoundEnd.Slam = Banner.Tuning;
	RoundEnd.bHoldHudHidden = Frame.bRoundEndHoldsHudHidden;
	RoundEnd.Update(Frame.RoundEndAgeS);

	Instrument.Update(Frame.Energy01, InDeltaTime);
	for (const FHudEventLine& Line : Frame.NewEvents)
	{
		Combo.Push(Line);
	}
	if (Frame.bSettle)
	{
		Combo.Settle(Frame.Settle.Score, Frame.Settle.bInterrupt);
	}
	Combo.Update(InDeltaTime, Frame.Score, float(Frame.Pool), Frame.Mult);
	for (const FHudBannerRequest& Request : Frame.NewBanners)
	{
		Banner.Show(Request);
	}
	Banner.Update(InDeltaTime);
	SpeedRequirement.Update(Frame.SpeedRequirement, InDeltaTime);
	if (IsDesignTime() && PreviewSource == EHudPreviewSource::Fixed)
	{
		ShowStillDesignerEvents();
	}

	const TConstArrayView<FHudAimRing> Feed = Frame.Mode == EHudMode::FreeCam ? TConstArrayView<FHudAimRing>() : TConstArrayView<FHudAimRing>(Frame.Rings);
	Aim.Update(Feed);

	UpdateTextBlocks();
}

void UFlightHUDWidget::ShowStillDesignerEvents()
{
	if (Combo.Events.IsEmpty() && Combo.PendingEvents.IsEmpty())
	{
		Combo.Push(PreviewNearMiss);
		Combo.Push(PreviewDelivery);
		Combo.Push(PreviewSharpTurn);
	}
	Combo.HoldEventsEntered();
}

void UFlightHUDWidget::UpdateTextBlocks()
{
	const auto SetIfChanged = [](UTextBlock* Text, const FString& Value)
	{
		if (Text && !Text->GetText().ToString().Equals(Value))
		{
			Text->SetText(FText::FromString(Value));
		}
	};
	for (UTextBlock* const Text : { ModeText.Get(), StatusText.Get(), ObjectiveTitleText.Get(), ObjectiveDetailText.Get() })
	{
		if (Text)
		{
			Text->SetRenderOpacity(GetHudReveal());
		}
	}
	SetIfChanged(ModeText, Frame.Mode == EHudMode::FreeCam ? TEXT("FREE CAM / SHIP PARKED") : TEXT("NAV / CARGO DELIVERY"));
	// A source with no status line must not wipe the text the designer authored.
	if (!Frame.Status.IsEmpty())
	{
		SetIfChanged(StatusText, Frame.Status);
	}

	// The special objective is hidden, not emptied, so the designer's own text stays in the asset.
	const ESlateVisibility ObjectiveVisibility =
		Frame.Objective.bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	for (UTextBlock* const Text : { ObjectiveTitleText.Get(), ObjectiveDetailText.Get() })
	{
		if (Text)
		{
			Text->SetVisibility(ObjectiveVisibility);
		}
	}
	if (Frame.Objective.bVisible)
	{
		SetIfChanged(ObjectiveTitleText, Frame.Objective.Title.ToString());
		SetIfChanged(ObjectiveDetailText, Frame.Objective.Detail.ToString());
	}
}

void UFlightHUDWidget::ResetHud()
{
	Combo.Reset();
	Aim.Reset();
	Banner.Reset();
	SpeedRequirement.Reset();
	Frame = FHudFrameInput();
	RoundIntro.bRoundWaiting = Frame.bRoundWaiting;
	RoundIntro.Update(Frame.RoundIntroAgeS, Frame.RoundIntroDurationS);
	PreviewRoundIntroAge.Reset();
	RoundEnd.bHoldHudHidden = Frame.bRoundEndHoldsHudHidden;
	RoundEnd.Update(Frame.RoundEndAgeS);
	PreviewRoundEndAge.Reset();
	Instrument.Reset(Frame.Energy01);
	DemoTime = 0.f;
	LastDemoTime = 0.f;

	PendingPreviewEvents.Reset();
	PendingPreviewSettle.Reset();
	PendingPreviewBanners.Reset();
	bPreviewSweep = false;
	PreviewSweepTime = 0.f;
	PreviewPool = 0.f;
	PreviewMult = 1.f;
	PreviewComboTimeLeft = 0.f;
	PreviewBankedScore = 0.f;
}

FHudFrameInput UFlightHUDWidget::GatherFrameInput(float DeltaTime)
{
	FHudFrameInput In;
	if (UsesDemoCycle())
	{
		In = GatherDemoInput();
	}
	else if (IsPreview())
	{
		PreviewComboTimeLeft = FMath::Max(0.f, PreviewComboTimeLeft - DeltaTime);
		In = GatherFixedPreviewInput();
	}
	else if (DataSource)
	{
		DataSource->Gather(In, DeltaTime);
		In.Distance = HeightMode == EHudHeightMode::Offset ? In.ShipWorldZM + HeightOffsetM : In.DistanceToSystemCentreM / FMath::Max(DistanceUnitM, KINDA_SMALL_NUMBER);
	}
	else
	{
		// Distance 18 / energy 1 / cargo 5 of 5 are the frame input's defaults: the static screen before real data.
		In.Status = TEXT("TELEMETRY STUB / 計分・エネルギー・貨物は仮値");
	}

	if (GetPreviewSweep())
	{
		PreviewSweepTime += DeltaTime;
		In.HeadingDeg = 360.f * FMath::Frac(PreviewSweepTime / PreviewSweepPeriod);
	}

	if (PreviewRoundIntroAge && IsPreview())
	{
		*PreviewRoundIntroAge += DeltaTime;
		In.RoundIntroAgeS = PreviewRoundIntroAge;
		In.RoundIntroDurationS = PreviewRoundIntroDuration;
		In.RoundDurationS = GetClass()->GetDefaultObject<UFlightHUDWidget>()->PreviewFrame.RoundTimeLeftS;
		if (*PreviewRoundIntroAge > PreviewRoundIntroDuration + PreviewRoundIntroTail)
		{
			PreviewRoundIntroAge.Reset();
		}
	}

	if (PreviewRoundEndAge && IsPreview())
	{
		*PreviewRoundEndAge += DeltaTime;
		In.RoundEndAgeS = PreviewRoundEndAge;
		In.RoundTimeLeftS = 0.f;
		if (*PreviewRoundEndAge > PreviewRoundEndLength)
		{
			PreviewRoundEndAge.Reset();
		}
	}

	In.NewEvents.Append(MoveTemp(PendingPreviewEvents));
	In.NewBanners.Append(MoveTemp(PendingPreviewBanners));
	if (PendingPreviewSettle)
	{
		In.bSettle = true;
		In.Settle = *PendingPreviewSettle;
		PendingPreviewSettle.Reset();
	}
	return In;
}

FHudFrameInput UFlightHUDWidget::GatherFixedPreviewInput() const
{
	// The designer writes root edits to the class defaults at once (WidgetBlueprintEditor.cpp:1244), the instance only on rebuild.
	const FHudPreviewFrame& P = GetClass()->GetDefaultObject<UFlightHUDWidget>()->PreviewFrame;
	FHudFrameInput In;
	In.Mode = P.Mode;
	In.HeadingDeg = P.HeadingDeg;
	In.Speed = P.Speed;
	In.Distance = P.Distance;
	In.Energy01 = P.Energy01;
	In.CargoCount = P.CargoCount;
	In.CargoMax = P.CargoMax;
	In.bCargoFull = P.bCargoFull;
	In.Score = P.Score + PreviewBankedScore;
	In.Status = P.Status;
	In.RoundTimeLeftS = P.RoundTimeLeftS;
	In.SpeedRequirement.bActive = P.bSpeedRequirement;
	In.SpeedRequirement.ThresholdSpeed = P.RequirementThreshold;
	In.SpeedRequirement.bArming = P.bRequirementArming;
	In.SpeedRequirement.bFailed = P.bRequirementFailed;
	if (P.bRequirementWarning)
	{
		In.SpeedRequirement.GraceLeftS = P.RequirementGraceLeftS;
	}
	if (P.bRequirementTimeLimit)
	{
		In.SpeedRequirement.GraceLeftS.Reset();
		In.SpeedRequirement.TimeLimitS = P.RequirementTimeLimitS;
		In.SpeedRequirement.TimeLeftS = P.RequirementTimeLimitS * P.RequirementTimeLeftFraction;
	}

	// The preview combo lapses with its own window, as the game's does.
	const bool bButtonCombo = PreviewPool > 0.f && PreviewComboTimeLeft > 0.f;
	In.bComboActive = P.bComboActive || bButtonCombo;
	In.Pool = bButtonCombo ? int32(PreviewPool) : P.Pool;
	In.Mult = bButtonCombo ? PreviewMult : P.Mult;
	In.ComboTimeLeft = bButtonCombo ? PreviewComboTimeLeft : P.ComboTimeLeft;

	if (In.Mode == EHudMode::Aiming)
	{
		// A still frame shows the acquiring ring halfway in, not at its invisible first frame.
		AddDemoRings(In, 0.5f);
	}
	return In;
}

void UFlightHUDWidget::AddDemoRings(FHudFrameInput& In, float AcquiringAge) const
{
	// One target that has been held long enough to lock, one that is still being acquired.
	const FVector2f Center = Metrics.ViewportPx * 0.5f;
	In.Rings.Add(FHudAimRing{ Center + FVector2f(-150.f, -40.f) * Metrics.S, 46.f * Metrics.S, 1.2f });
	In.Rings.Add(FHudAimRing{ Center + FVector2f(170.f, 50.f) * Metrics.S, 28.f * Metrics.S, AcquiringAge });
}

FHudFrameInput UFlightHUDWidget::GatherDemoInput() const
{
	FHudFrameInput In;
	const float Time = DemoTime;

	In.HeadingDeg = FMath::Fmod(Time * 37.f, 360.f);
	In.Speed = 62.5f;
	In.Distance = 18.f + 60.f * FMath::Frac(Time / 6.f);
	In.Energy01 = 1.f - 0.55f * FMath::Frac(Time / 9.f);
	In.Score = Time < DemoSettleStart ? 850.f : (Time < DemoInterruptStart ? 1250.f : 1500.f);
	In.Mode = Time >= DemoFreeCamStart ? EHudMode::FreeCam : (Time >= DemoAimStart ? EHudMode::Aiming : EHudMode::Flight);
	In.Status = TEXT("NAV / 航路維持");
	In.RoundTimeLeftS = 60.f - Time;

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
		AddDemoRings(In, Time - DemoAimStart);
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
