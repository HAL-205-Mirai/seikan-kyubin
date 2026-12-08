#include "UI/Hud/SKKBHudMissionBarWidget.h"

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

namespace
{
	/** The fills' textures reach 4 units past the middle (the slant and the antialiasing); a clip adds them to its share. */
	constexpr float FillOverhang = 4.f;
	constexpr float CargoMarkerHalfSize = 22.f;
	constexpr float TickHalfWidth = 4.f;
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
	SetVisibility(ESlateVisibility::Collapsed);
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
	}
	const float Opacity = Fade.Advance(Frame.bVisible, DeltaSeconds);
	if (Opacity <= 0.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		Shown = FSKKBHudMissionFrame();
		return;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetRenderOpacity(Opacity);

	const float Condition01 = Shown.bFailed ? 0.f : Shown.Condition01;
	const SKKBHudMission::FMarkerCentres Markers = SKKBHudMission::MarkerCentres(Condition01, Shown.Rank01, Shown.HasRank());
	ApplyCondition(Shown, Markers);
	ApplyRank(Shown, Markers);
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
	SetShown(*Clip_ConditionFill, bFillShown);
	if (bFillShown)
	{
		Clip_ConditionFill->SetWidthOverride(FillOverhang + SKKBHudMission::HalfWidth * Condition01);
		Img_ConditionPlate->SetColorAndOpacity(PlateColour);
		FLinearColor FillColour = bWarn ? WarnColour : Frame.CargoColour;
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
	SetShown(*Txt_Dock, Frame.bHasRule);
	Txt_Dock->SetText(Frame.ConditionText);
}

void USKKBHudMissionBarWidget::ApplyRank(const FSKKBHudMissionFrame& Frame, const SKKBHudMission::FMarkerCentres& Markers)
{
	const bool bRank = Frame.HasRank();
	const int32 RankCount = FMath::Clamp(RankLabels.Num(), 0, MaxRanks);
	ensureMsgf(RankLabels.Num() <= MaxRanks, TEXT("The MISSION bar has slots for %d ranks, RankLabels has %d."), MaxRanks, RankLabels.Num());

	const bool bFillShown = bRank && Frame.Rank01 > MinVisibleShare;
	SetShown(*Clip_RankFill, bFillShown);
	if (bFillShown)
	{
		Clip_RankFill->SetWidthOverride(FillOverhang + SKKBHudMission::HalfWidth * Frame.Rank01);
	}
	SetShown(*Img_RankMarker, bRank);
	SetCanvasX(*Img_RankMarker, Markers.RankX - CargoMarkerHalfSize);

	const int32 Reached = SKKBHudMission::ReachedRanks(Frame.Rank01, Frame.bRankReached, RankCount);
	const TArray<UTextBlock*> Labels = { Txt_Rank1, Txt_Rank2, Txt_Rank3 };
	const TArray<UImage*> Ticks = { Img_Tick1, Img_Tick2 };
	for (int32 Index = 0; Index < MaxRanks; ++Index)
	{
		UTextBlock& Label = *Labels[Index];
		const bool bLabelShown = bRank && Index < RankCount;
		SetShown(Label, bLabelShown);
		if (bLabelShown)
		{
			const float TickX = SKKBHudMission::Middle + SKKBHudMission::HalfWidth * SKKBHudMission::RankPosition01(Index, RankCount);
			SetCanvasX(Label, TickX - RankLabelInsetFromTick);
			Label.SetText(RankLabels[Index]);
			Label.SetColorAndOpacity(FSlateColor(Index == Reached - 1 ? RankReachedColour : PlateColour));
		}
		if (Ticks.IsValidIndex(Index))
		{
			// The last rank's tick would sit on the track's end, where the prototype draws none.
			const bool bTickShown = bRank && Index + 1 < RankCount;
			SetShown(*Ticks[Index], bTickShown);
			if (bTickShown)
			{
				SetCanvasX(*Ticks[Index], SKKBHudMission::Middle + SKKBHudMission::HalfWidth * SKKBHudMission::RankPosition01(Index, RankCount) - TickHalfWidth);
			}
		}
	}

	const FText Hint = SKKBHudMission::HintText(Frame.Objective, HintFormats, Frame.TargetSpeed);
	const bool bHintShown = bRank && !Frame.bRankReached && !Hint.IsEmpty();
	SetShown(*Txt_Hint, bHintShown);
	SetShown(*Img_RowIconRight, bHintShown);
	if (bHintShown)
	{
		Txt_Hint->SetText(Hint);
	}
}
