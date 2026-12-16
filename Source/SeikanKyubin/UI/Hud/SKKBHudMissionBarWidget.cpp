#include "UI/Hud/SKKBHudMissionBarWidget.h"

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Plate/SKKBPlateStyle.h"

namespace
{
	constexpr float CargoMarkerHalfSize = 22.f;
	constexpr float TickHalfWidth = 1.f;
	constexpr float MinVisibleShare = 0.001f;

	UCanvasPanelSlot* CanvasSlotOf(const UWidget& Widget)
	{
		return Cast<UCanvasPanelSlot>(Widget.Slot);
	}

	void SetShown(UWidget& Widget, bool bShown)
	{
		Widget.SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	void SetCanvasX(const UWidget& Widget, float X)
	{
		UCanvasPanelSlot* Slot = CanvasSlotOf(Widget);
		Slot->SetPosition(FVector2D(X, Slot->GetPosition().Y));
	}

	void SetRowIcon(UImage& Image, UTexture2D* Icon, const FSlateBrush& Default)
	{
		UObject* Wanted = Icon ? Icon : Default.GetResourceObject();
		if (Image.GetBrush().GetResourceObject() != Wanted)
		{
			FSlateBrush Brush = Default;
			Brush.SetResourceObject(Wanted);
			Image.SetBrush(Brush);
		}
	}
}

void USKKBHudMissionBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (IsDesignTime())
	{
		return;
	}
	bRuntimeReady = CanvasSlotOf(*Marker_Cargo) && CanvasSlotOf(*Img_RankMarker) && CanvasSlotOf(*Img_Tick1) && CanvasSlotOf(*Img_Tick2)
		&& CanvasSlotOf(*Txt_Rank1) && CanvasSlotOf(*Txt_Rank2) && CanvasSlotOf(*Txt_Rank3);
	DefaultRowIconLeft = Img_RowIconLeft->GetBrush();
	DefaultRowIconRight = Img_RowIconRight->GetBrush();
	DefaultDockColour = Txt_Dock->GetColorAndOpacity();
	DefaultHintColour = Txt_Hint->GetColorAndOpacity();
	SetVisibility(ESlateVisibility::Collapsed);
}

TArray<FName> USKKBHudMissionBarWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBHudMissionBarWidget::ApplyFrame(const FSKKBHudMissionFrame& Frame, float DeltaSeconds)
{
	if (IsDesignTime() || !bRuntimeReady)
	{
		return;
	}
	if (Frame.bVisible)
	{
		Shown = Frame;
		HintShownSeconds += DeltaSeconds;
	}
	else
	{
		HintShownSeconds = 0.f;
	}
	const float Opacity = Fade.Advance(Frame.bVisible, DeltaSeconds);
	if (Opacity <= 0.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		Shown = FSKKBHudMissionFrame();
		HintFlashElapsedS.Reset();
		ApplyHintFlash(0.f);
		return;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetRenderOpacity(Opacity * HudReveal);
	SetRenderTranslation(FVector2D(0., Fade.SlideY()));

	const float Condition01 = Shown.bFailed ? 0.f : Shown.Condition01;
	const SKKBHudMission::FMarkerCentres Markers = SKKBHudMission::MarkerCentres(Condition01, Shown.Rank01, Shown.HasRank());
	ApplyCondition(Shown, Markers);
	ApplyRank(Shown, Markers);
	ApplyHintFlash(DeltaSeconds);
}

void USKKBHudMissionBarWidget::ApplyHintFlash(float DeltaSeconds)
{
	bool bOn = false;
	if (HintFlashElapsedS)
	{
		bOn = SKKBHudMission::IsHintFlashOn(*HintFlashElapsedS, ActiveHintFlashCount, HintFlashPeriodS);
		*HintFlashElapsedS += DeltaSeconds;
		if (*HintFlashElapsedS >= ActiveHintFlashCount * HintFlashPeriodS)
		{
			HintFlashElapsedS.Reset();
		}
	}
	if (bOn != bHintFlashOn)
	{
		bHintFlashOn = bOn;
		const FSlateColor AlertColour = UThemePaletteLibrary::GetThemeSlateColor(this, AlertToken);
		Txt_Dock->SetColorAndOpacity(bOn ? AlertColour : DefaultDockColour);
		Txt_Hint->SetColorAndOpacity(bOn ? AlertColour : DefaultHintColour);
	}
}

void USKKBHudMissionBarWidget::SetCargoIcon(UTexture2D* Icon)
{
	if (ShownIcon.Get() != Icon)
	{
		ShownIcon = Icon;
		Img_CargoIcon->SetBrushFromTexture(Icon);
	}
}

void USKKBHudMissionBarWidget::ApplyCondition(const FSKKBHudMissionFrame& Frame, const SKKBHudMission::FMarkerCentres& Markers)
{
	const bool bWarn = Frame.bWarn && !Frame.bFailed;
	const float Condition01 = Frame.bFailed ? 0.f : Frame.Condition01;
	const bool bFillShown = Frame.bHasRule && Condition01 > MinVisibleShare;
	SetShown(*SizeBox_ConditionFill, bFillShown);
	if (bFillShown)
	{
		SizeBox_ConditionFill->SetWidthOverride(SKKBHudMission::HalfWidth * Condition01);
		Img_ConditionPlate->SetColorAndOpacity(PlateColour);
		FLinearColor FillColour = bWarn ? UThemePaletteLibrary::GetThemeColor(this, AlertToken) : Frame.CargoColour;
		FillColour.A = bWarn ? 1.f : ConditionFillOpacity;
		Img_ConditionFill->SetColorAndOpacity(FillColour);
	}

	CanvasSlotOf(*Marker_Cargo)->SetPosition(FVector2D(Markers.CargoX - CargoMarkerHalfSize, CanvasSlotOf(*Marker_Cargo)->GetPosition().Y));
	SetShown(*Marker_Cargo, Frame.bHasRule);
	SetCargoIcon(Frame.CargoIcon.Get());
	SetShown(*Img_CargoIcon, Frame.CargoIcon.IsValid());
	Img_CargoIcon->SetColorAndOpacity(Frame.bFailed ? DimColour : FLinearColor::White);
	SetShown(*Img_WarnSign, bWarn);
	SetShown(*Img_FailedStrike, Frame.bFailed);

	SetShown(*Img_RowIconLeft, Frame.bHasRule);
	SetRowIcon(*Img_RowIconLeft, Frame.RuleIcon.Get(), DefaultRowIconLeft);
	SetShown(*Txt_Dock, Frame.bHasRule);
	Txt_Dock->SetText(Frame.ConditionText);
}

void USKKBHudMissionBarWidget::ApplyRank(const FSKKBHudMissionFrame& Frame, const SKKBHudMission::FMarkerCentres& Markers)
{
	const bool bRank = Frame.HasRank();
	const int32 ShownRanks = FMath::Clamp(RankCount, 0, FMath::Min(MaxRanks, RankLabels.Num()));
	ensureMsgf(RankLabels.Num() <= MaxRanks, TEXT("The MISSION bar has slots for %d ranks, RankLabels has %d."), MaxRanks, RankLabels.Num());

	const bool bFillShown = bRank && Frame.Rank01 > MinVisibleShare;
	SetShown(*SizeBox_RankFill, bFillShown);
	if (bFillShown)
	{
		SizeBox_RankFill->SetWidthOverride(SKKBHudMission::HalfWidth * Frame.Rank01);
	}
	SetShown(*Img_RankMarker, bRank);
	SetCanvasX(*Img_RankMarker, Markers.RankX - CargoMarkerHalfSize);

	const int32 Reached = SKKBHudMission::ReachedRanks(Frame.Rank01, Frame.RankTarget01, Frame.bRankReached, ShownRanks);
	const TArray<UTextBlock*> Labels = { Txt_Rank1, Txt_Rank2, Txt_Rank3 };
	const TArray<UImage*> Ticks = { Img_Tick1, Img_Tick2 };
	for (int32 Index = 0; Index < MaxRanks; ++Index)
	{
		UTextBlock& Label = *Labels[Index];
		const bool bLabelShown = bRank && Index < ShownRanks;
		SetShown(Label, bLabelShown);
		if (bLabelShown)
		{
			SetCanvasX(Label, SKKBHudMission::RankX(Index, ShownRanks, Frame.RankTarget01) - RankLabelInsetFromTick);
			Label.SetText(RankLabels[SKKBHudMission::RankLabelIndex(Index, ShownRanks, RankLabels.Num())]);
			Label.SetColorAndOpacity(FSlateColor(Index == Reached - 1 ? RankReachedColour : PlateColour));
		}
		if (Ticks.IsValidIndex(Index))
		{
			// A tick on the track's end is not drawn, as in the prototype.
			const float TrackX = SKKBHudMission::RankX(Index, ShownRanks, Frame.RankTarget01) - SKKBHudMission::Middle;
			const bool bTickShown = bRank && Index < ShownRanks && TrackX < SKKBHudMission::HalfWidth;
			SetShown(*Ticks[Index], bTickShown);
			if (bTickShown)
			{
				SetCanvasX(*Ticks[Index], SKKBHudMission::HalfWidth + TrackX - TickHalfWidth);
			}
		}
	}

	const bool bClearedShown = SKKBHudMission::IsClearedShown(Frame.bObjectiveCleared, HintShownSeconds, MinObjectiveHintSeconds);
	const FText Hint = SKKBHudMission::HintText(Frame.Objective, HintFormats, Frame.TargetSpeed, bClearedShown);
	const bool bHintShown = bRank && !Hint.IsEmpty();
	SetShown(*Txt_Hint, bHintShown);
	SetShown(*Img_RowIconRight, bHintShown);
	if (bHintShown)
	{
		SetRowIcon(*Img_RowIconRight, SKKBHudMission::ObjectiveIcon(Frame.Objective, ObjectiveIcons), DefaultRowIconRight);
		Txt_Hint->SetText(Hint);
	}
}
