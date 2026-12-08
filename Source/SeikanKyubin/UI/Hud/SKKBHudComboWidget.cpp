#include "UI/Hud/SKKBHudComboWidget.h"

#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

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

UCanvasPanelSlot* USKKBHudComboWidget::CanvasSlotOf(const UWidget& Widget)
{
	return Cast<UCanvasPanelSlot>(Widget.Slot);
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
	const UCanvasPanelSlot* FrameSlot = CanvasSlotOf(*Img_Frame);
	const UCanvasPanelSlot* PoolSlot = CanvasSlotOf(*Txt_Pool);
	const UCanvasPanelSlot* FillSlot = CanvasSlotOf(*Clip_Fill);
	const UCanvasPanelSlot* HeadSlot = CanvasSlotOf(*Img_Head);
	if (!FrameSlot || !PoolSlot || !FillSlot || !HeadSlot || !CanvasSlotOf(*Txt_Event0) || !CanvasSlotOf(*Txt_Mult) || !CanvasSlotOf(*Txt_Ghost))
	{
		return;
	}
	RowCenterX = FrameSlot->GetPosition().X + FrameSlot->GetSize().X * 0.5f;
	PoolTop = PoolSlot->GetPosition().Y;
	EventTop0 = CanvasSlotOf(*Txt_Event0)->GetPosition().Y;
	TimerFillLeft = FillSlot->GetPosition().X;
	HeadWidth = HeadSlot->GetSize().X;
	RowColor = Txt_Pool->GetColorAndOpacity().GetSpecifiedColor();

	// The designer rows are 12 / 10.2 / 8.4 pt at their own opacity; at run time every row is 12 pt and the ladder scales and fades it.
	const FSlateFontInfo EventFont = Txt_Event0->GetFont();
	for (UTextBlock* Row : EventRows)
	{
		Row->SetFont(EventFont);
		Row->SetShadowOffset(Txt_Event0->GetShadowOffset());
		CanvasSlotOf(*Row)->SetAlignment(FVector2D(0.5, 0.0));
	}
	Txt_Mult->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	Txt_Ghost->SetColorAndOpacity(FSlateColor(RowColor));
	CanvasSlotOf(*Txt_Ghost)->SetAlignment(FVector2D(0.5, 0.5));
	bRuntimeLayoutReady = true;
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

	ApplyRow(Frame, Frame.bComboActive && !Combo.bGhost);
	ApplyEvents();
	ApplyGhost();
}

void USKKBHudComboWidget::ApplyRow(const FSKKBHudComboFrame& Frame, bool bShown)
{
	const ESlateVisibility PieceVisibility = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	for (UWidget* Piece : TArray<UWidget*>{ Txt_Pool, Txt_Mult, Img_Frame, Img_Track })
	{
		Piece->SetVisibility(PieceVisibility);
	}
	if (!bShown)
	{
		Clip_Fill->SetVisibility(ESlateVisibility::Collapsed);
		Img_Head->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const FString PoolText = FHudFormat::Score(Combo.DisplayPool()) + TEXT(" \u00D7 ");
	const FString MultText = FHudFormat::Mult(Frame.Mult);
	Txt_Pool->SetText(FText::FromString(PoolText));
	Txt_Mult->SetText(FText::FromString(MultText));
	const float PoolWidth = MeasureText(*Txt_Pool, PoolText).X;
	const float MultWidth = MeasureText(*Txt_Mult, MultText).X;
	const float Left = RowCenterX - (PoolWidth + MultWidth) * 0.5f;
	CanvasSlotOf(*Txt_Pool)->SetPosition(FVector2D(Left, PoolTop));
	CanvasSlotOf(*Txt_Mult)->SetPosition(FVector2D(Left + PoolWidth, PoolTop));

	const bool bAtCap = Frame.Mult >= Frame.MultMax - KINDA_SMALL_NUMBER;
	Txt_Mult->SetColorAndOpacity(FSlateColor(bAtCap ? MultAtCapColor : RowColor));
	Txt_Mult->SetRenderScale(FVector2D(Combo.PunchScale()));
	ApplyTimer(Frame);
}

void USKKBHudComboWidget::ApplyTimer(const FSKKBHudComboFrame& Frame)
{
	const float Ratio = SKKBHudCombo::TimerRatio(Frame.ComboTimeLeft, Frame.ComboWindowSeconds);
	const ESlateVisibility PieceVisibility = Ratio > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	Clip_Fill->SetVisibility(PieceVisibility);
	Img_Head->SetVisibility(PieceVisibility);
	if (Ratio <= 0.f)
	{
		return;
	}
	const float FillWidth = TimerFillWidthAtFull * Ratio;
	Clip_Fill->SetWidthOverride(FillWidth);
	CanvasSlotOf(*Img_Head)->SetPosition(FVector2D(TimerFillLeft + FillWidth - HeadWidth, CanvasSlotOf(*Img_Head)->GetPosition().Y));
	const float Alpha = Combo.TimerAlpha(Frame.ComboTimeLeft);
	Clip_Fill->SetRenderOpacity(Alpha);
	Img_Head->SetRenderOpacity(Alpha);
}

void USKKBHudComboWidget::ApplyEvents()
{
	for (int32 Index = 0; Index < MaxEventRows; ++Index)
	{
		UTextBlock* Row = EventRows[Index];
		if (!Combo.Events.IsValidIndex(Index))
		{
			Row->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const FHudComboEvent& Event = Combo.Events[Index];
		Row->SetVisibility(ESlateVisibility::HitTestInvisible);
		Row->SetText(FText::FromString(Event.Text));
		const float OffsetY = (Event.Y + Combo.EventOffset(Event) - FHudComboState::EventTop) * DesignToStage;
		CanvasSlotOf(*Row)->SetPosition(FVector2D(RowCenterX, EventTop0 + OffsetY));
		Row->SetRenderScale(FVector2D(Combo.EventScale(Event)));
		Row->SetRenderOpacity(Combo.EventOpacity(Event));
	}
}

void USKKBHudComboWidget::ApplyGhost()
{
	if (!Combo.bGhost)
	{
		Txt_Ghost->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FString GhostText = FHudFormat::Ghost(Combo.GhostValue());
	Txt_Ghost->SetVisibility(ESlateVisibility::HitTestInvisible);
	Txt_Ghost->SetText(FText::FromString(GhostText));
	Txt_Ghost->SetColorAndOpacity(FSlateColor(Combo.bGhostInterrupt ? GhostInterruptColor : RowColor));
	Txt_Ghost->SetRenderOpacity(Combo.GhostOpacity());

	const FVector2D Size = MeasureText(*Txt_Ghost, GhostText);
	const FVector2D Start(RowCenterX, PoolTop + Size.Y * 0.5);
	const FVector2D Landing(GhostLanding.X + Size.X * 0.5, GhostLanding.Y);
	const FVector2D Center = FMath::Lerp(Start, Landing, static_cast<double>(Combo.GhostFly())) + FVector2D(Combo.GhostShake() * DesignToStage, 0.0);
	CanvasSlotOf(*Txt_Ghost)->SetPosition(Center);
}
