#include "UI/Hud/SKKBHudComboWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Hud/SKKBHudFormat.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Plate/SKKBPlateStyle.h"

namespace
{
	/** FHudComboState works in the 960 x 540 design canvas; the widget's canvas is stage units (1920 x 1080). */
	constexpr float DesignToStage = 2.f;
	constexpr int32 MaxEventRows = 3;
}

USKKBHudComboWidget::USKKBHudComboWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// The prototype's 8 stage units, in design units.
	Tuning.InterruptShakeAmplitude = 4.f;
}

FVector2D USKKBHudComboWidget::MeasureText(const UTextBlock& Text, const FString& String) const
{
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		return FVector2D::ZeroVector;
	}
	return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(String, Text.GetFont()));
}

void USKKBHudComboWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!IsDesignTime())
	{
		PrepareRuntimeLayout();
	}
}

void USKKBHudComboWidget::PrepareRuntimeLayout()
{
	EventRows = { Txt_Event0, Txt_Event1, Txt_Event2 };
	RowColor = Txt_Pool->GetColorAndOpacity().GetSpecifiedColor();

	// The designer rows are 12 / 10.2 / 8.4 pt at their own opacity; at run time every row is 12 pt and the ladder scales and fades it.
	const FSlateFontInfo EventFont = Txt_Event0->GetFont();
	for (UTextBlock* EventRow : EventRows)
	{
		EventRow->SetFont(EventFont);
		EventRow->SetShadowOffset(Txt_Event0->GetShadowOffset());
	}
	Txt_Mult->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	Txt_Ghost->SetColorAndOpacity(FSlateColor(RowColor));
	bRuntimeLayoutReady = true;
}

TArray<FName> USKKBHudComboWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBHudComboWidget::ApplyFrame(const FSKKBHudComboFrame& Frame, float DeltaSeconds)
{
	if (IsDesignTime() || !bRuntimeLayoutReady)
	{
		return;
	}
	Combo.Tuning = Tuning;
	if (Frame.bReset)
	{
		Combo.Reset();
		TimerBar.Reset();
	}
	for (const FHudEventLine& Line : Frame.NewEvents)
	{
		Combo.Push(Line);
	}
	if (Frame.Settle)
	{
		Combo.Settle(Frame.Settle->Score, Frame.Settle->bInterrupt);
	}
	Combo.Update(DeltaSeconds, 0.f, static_cast<float>(Frame.Pool), Frame.Mult);

	ApplyRow(Frame, Frame.bComboActive && !Combo.bGhost, DeltaSeconds);
	ApplyEvents();
	ApplyGhost();
}

void USKKBHudComboWidget::ApplyRow(const FSKKBHudComboFrame& Frame, bool bShown, float DeltaSeconds)
{
	// Hidden keeps the layout space, so the event rows below do not move up.
	const ESlateVisibility PieceVisibility = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
	Row->SetVisibility(PieceVisibility);
	TimerFrame->SetVisibility(PieceVisibility);
	if (!bShown)
	{
		HideTimer();
		return;
	}

	const FString PoolText = FHudFormat::Score(Combo.DisplayPool()) + TEXT(" \u00D7 ");
	Txt_Pool->SetText(FText::FromString(PoolText));
	Txt_Mult->SetText(FText::FromString(FHudFormat::Mult(Frame.Mult)));

	const bool bAtCap = Frame.Mult >= Frame.MultMax - KINDA_SMALL_NUMBER;
	Txt_Mult->SetColorAndOpacity(FSlateColor(bAtCap ? MultAtCapColor : RowColor));
	Txt_Mult->SetRenderScale(FVector2D(Combo.PunchScale()));
	ApplyTimer(Frame, DeltaSeconds);
}

void USKKBHudComboWidget::HideTimer()
{
	TimerBar.Reset();
	Clip_True->SetVisibility(ESlateVisibility::Collapsed);
	Clip_Fill->SetVisibility(ESlateVisibility::Collapsed);
}

void USKKBHudComboWidget::ApplyTimer(const FSKKBHudComboFrame& Frame, float DeltaSeconds)
{
	TimerBar.Advance(SKKBHudCombo::TimerRatio(Frame.ComboTimeLeft, Frame.ComboWindowSeconds), DeltaSeconds, TrueRiseSeconds, DelayedRiseSeconds);
	const float Alpha = Combo.TimerAlpha(Frame.ComboTimeLeft);
	const auto ShowFill = [this, Alpha](USizeBox& Clip, float Ratio)
	{
		Clip.SetVisibility(Ratio > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Clip.SetWidthOverride(TimerFillWidthAtFull * Ratio);
		Clip.SetRenderOpacity(Alpha);
	};
	// Pink under an equal yellow would show as a fringe on the yellow's antialiased edge.
	const bool bTrueAhead = TimerBar.GetTrue() > TimerBar.GetDelayed();
	ShowFill(*Clip_True, bTrueAhead ? TimerBar.GetTrue() : 0.f);
	ShowFill(*Clip_Fill, TimerBar.GetDelayed());
}

void USKKBHudComboWidget::ApplyEvents()
{
	constexpr float RowStep = FHudComboState::EventStep * DesignToStage;
	for (int32 Index = 0; Index < MaxEventRows; ++Index)
	{
		UTextBlock* EventRow = EventRows[Index];
		if (!Combo.Events.IsValidIndex(Index))
		{
			EventRow->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const FHudComboEvent& Event = Combo.Events[Index];
		EventRow->SetVisibility(ESlateVisibility::HitTestInvisible);
		EventRow->SetText(FText::FromString(Event.Text));
		const float OffsetY = (Event.Y + Combo.EventOffset(Event) - FHudComboState::EventTop) * DesignToStage - Index * RowStep;
		EventRow->SetRenderTranslation(FVector2D(0.0, OffsetY));
		EventRow->SetRenderScale(FVector2D(Combo.EventScale(Event)));
		EventRow->SetRenderOpacity(Combo.EventOpacity(Event));
	}
}

void USKKBHudComboWidget::ApplyGhost()
{
	if (!Combo.IsGhostShown())
	{
		Txt_Ghost->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FString GhostText = FHudFormat::Ghost(Combo.GhostValue());
	Txt_Ghost->SetVisibility(ESlateVisibility::HitTestInvisible);
	Txt_Ghost->SetText(FText::FromString(GhostText));
	Txt_Ghost->SetColorAndOpacity(FSlateColor(Combo.bGhostInterrupt ? UThemePaletteLibrary::GetThemeColor(this, AlertToken) : RowColor));
	Txt_Ghost->SetRenderOpacity(Combo.GhostOpacity());

	FVector2D Translation(Combo.GhostShake() * DesignToStage, 0.0);
	if (GhostTargetAbsolute)
	{
		const FVector2D InkSize = MeasureText(*Txt_Ghost, GhostText);
		const FGeometry& GhostGeometry = Txt_Ghost->GetCachedGeometry();
		const FSlateLayoutTransform LayoutTransform = GhostGeometry.GetAccumulatedLayoutTransform();
		const FVector2D InkCentreAbsolute = LayoutTransform.TransformPoint(FVector2D(GhostGeometry.GetLocalSize().X * 0.5, InkSize.Y * 0.5));
		const FVector2D Landing = SKKBHudCombo::GhostLandingOffset(InkCentreAbsolute, *GhostTargetAbsolute, LayoutTransform.GetScale(), InkSize.X);
		Translation += FMath::Lerp(FVector2D::ZeroVector, Landing, static_cast<double>(Combo.GhostFly()));
	}
	Txt_Ghost->SetRenderTranslation(Translation);
}

void USKKBHudComboWidget::SetGhostTarget(const FVector2D& TargetAbsolute)
{
	GhostTargetAbsolute = TargetAbsolute;
}
