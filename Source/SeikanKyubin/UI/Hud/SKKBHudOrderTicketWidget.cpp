#include "UI/Hud/SKKBHudOrderTicketWidget.h"

#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Hud/SKKBSpeedMeterMotion.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Plate/SKKBPlateStyle.h"

namespace
{
	FVector2D RotateDeg(const FVector2D& Point, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return FVector2D(Point.X * FMath::Cos(Radians) - Point.Y * FMath::Sin(Radians), Point.X * FMath::Sin(Radians) + Point.Y * FMath::Cos(Radians));
	}
}

USKKBHudOrderTicketWidget::USKKBHudOrderTicketWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USKKBHudOrderTicketWidget::NativeConstruct()
{
	Super::NativeConstruct();
	StatusNormalColour = Txt_Status->GetColorAndOpacity();
	CalcScaleNormalColour = Txt_CalcScale->GetColorAndOpacity();
	CalcScaleNormalFont = Txt_CalcScale->GetFont();
	if (!IsDesignTime())
	{
		LowerClip->SetClipping(EWidgetClipping::ClipToBounds);
	}
}

TArray<FName> USKKBHudOrderTicketWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBHudOrderTicketWidget::LatchStickerCentreWhileShown()
{
	const FGeometry& StickerGeometry = Sticker->GetCachedGeometry();
	if (!Sticker->IsVisible() || StickerGeometry.GetLocalSize().IsNearlyZero())
	{
		return;
	}
	const FGeometry& RootGeometry = Root->GetCachedGeometry();
	const FVector2D CentreInRoot(RootGeometry.AbsoluteToLocal(StickerGeometry.GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f))));
	StickerCentre = CentreInRoot - FVector2D(0.0, RootGeometry.GetLocalSize().Y);
}

FSKKBHudOrderSumPath USKKBHudOrderTicketWidget::MakeSumPath() const
{
	FSKKBHudOrderSumPath Path;
	Path.Start = StickerCentre + RotateDeg(DoneCentreInSticker, StickerRotationDeg);
	Path.Target = SumTarget;
	Path.StartRotationDeg = StickerRotationDeg;
	return Path;
}

void USKKBHudOrderTicketWidget::SetRainbowFrom(const FSKKBSpeedMeterMotionParams& SpeedMeterMotion)
{
	for (UImage* Image : { Img_StickerBand.Get(), Img_StatusRainbow.Get() })
	{
		if (UMaterialInstanceDynamic* Rainbow = Image->GetDynamicMaterial())
		{
			Rainbow->SetScalarParameterValue(TEXT("RainbowScrollSpeed"), SpeedMeterMotion.RainbowScrollSpeed);
			Rainbow->SetScalarParameterValue(TEXT("RainbowRepeat"), SpeedMeterMotion.RainbowRepeat);
			Rainbow->SetScalarParameterValue(TEXT("RainbowSaturation"), SpeedMeterMotion.RainbowSaturation);
		}
	}
}

FLinearColor USKKBHudOrderTicketWidget::OutcomeColour() const
{
	return Settlement.Outcome == EDeliveryOutcome::Failed ? UThemePaletteLibrary::GetThemeColor(this, AlertToken) : DeliveredColour;
}

void USKKBHudOrderTicketWidget::ApplyOutcome()
{
	const bool bPerfect = Settlement.Outcome == EDeliveryOutcome::Perfect;
	const bool bFailed = Settlement.Outcome == EDeliveryOutcome::Failed;
	Txt_Done->SetText(bFailed ? FailedStickerText : bPerfect ? PerfectStickerText : DeliveredStatusText);
	if (UMaterialInstanceDynamic* Band = Img_StickerBand->GetDynamicMaterial())
	{
		Band->SetScalarParameterValue(TEXT("Rainbow"), bPerfect ? 1.f : 0.f);
		Band->SetVectorParameterValue(TEXT("FillColor"), OutcomeColour());
	}
}

void USKKBHudOrderTicketWidget::ApplyFrame(const FSKKBHudOrderFrame& Frame, float DeltaSeconds)
{
	if (IsDesignTime())
	{
		return;
	}
	ClockS += DeltaSeconds;
	const bool bDeliveryPlaying = SKKBHudOrderMotion::IsDeliveryPlaying(ClockS, Events, Tuning);
	if (Frame.Content)
	{
		(bDeliveryPlaying ? WaitingContent : Content) = *Frame.Content;
	}
	if (Frame.bHasOrder && !bHadOrder)
	{
		bPickupWaiting = bDeliveryPlaying;
		WaitingSettlement.Reset();
		if (!bPickupWaiting)
		{
			StartPickup();
		}
	}
	else if (Frame.bDelivered && bPickupWaiting)
	{
		WaitingSettlement = Frame.Settlement.Get(FSKKBHudOrderSettlement());
	}
	else if (Frame.bDelivered && Events.PickupAt.IsSet())
	{
		StartDelivery(Frame.Settlement.Get(FSKKBHudOrderSettlement()));
	}
	else if (!Frame.bHasOrder && bHadOrder)
	{
		bPickupWaiting = false;
		if (!bDeliveryPlaying)
		{
			Events = FSKKBHudOrderEvents();
		}
	}
	if (bPickupWaiting && !bDeliveryPlaying)
	{
		bPickupWaiting = false;
		Content = WaitingContent;
		StartPickup();
		if (WaitingSettlement)
		{
			StartDelivery(*WaitingSettlement);
			WaitingSettlement.Reset();
		}
	}
	bHadOrder = Frame.bHasOrder;

	LatchStickerCentreWhileShown();
	ApplyMotion(SKKBHudOrderMotion::Evaluate(ClockS, Events, Tuning, MakeSumPath()));
}

void USKKBHudOrderTicketWidget::StartPickup()
{
	Events = FSKKBHudOrderEvents();
	Events.PickupAt = ClockS;
}

void USKKBHudOrderTicketWidget::StartDelivery(const FSKKBHudOrderSettlement& DeliveredSettlement)
{
	Settlement = DeliveredSettlement;
	Events.DeliverAt = ClockS;
	Events.Sum = Settlement.Sum;
	ApplyOutcome();
}

void USKKBHudOrderTicketWidget::ApplyMotion(const FSKKBHudOrderMotionFrame& Motion)
{
	LowerClip->SetHeightOverride(Motion.Openness * Lower->GetDesiredSize().Y);
	ApplyContent(Motion);
	ApplySticker(Motion);
	ApplyCalc(Motion);
	ApplySum(Motion);
}

void USKKBHudOrderTicketWidget::PlaceAtCorner(UWidget& Widget, const FVector2D& Centre, float Scale, float RotationDeg)
{
	// The widget sits at the card's bottom-left corner; its translation puts its centre on the path point.
	const FVector2D Size(Widget.GetDesiredSize());
	const FVector2D CentreAtCorner(Size.X * 0.5, -Size.Y * 0.5);
	Widget.SetRenderTransform(FWidgetTransform(Centre - CentreAtCorner, FVector2D(Scale), FVector2D::ZeroVector, RotationDeg));
}

void USKKBHudOrderTicketWidget::ApplyCalc(const FSKKBHudOrderMotionFrame& Motion)
{
	const bool bVisible = Motion.CalcOpacity > 0.f;
	Calc->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bVisible)
	{
		return;
	}
	Txt_CalcBase->SetText(FText::AsNumber(FMath::RoundToInt(Settlement.BasePoints)));
	FNumberFormattingOptions ScaleFormat;
	ScaleFormat.SetMaximumFractionalDigits(2);
	Txt_CalcScale->SetText(FText::AsNumber(Settlement.Scale, &ScaleFormat));
	const bool bFailed = Settlement.Outcome == EDeliveryOutcome::Failed;
	FSlateFontInfo ScaleFont = CalcScaleNormalFont;
	if (bFailed)
	{
		ScaleFont.OutlineSettings = FFontOutlineSettings(AlertTextOutline, CargoTextColour);
	}
	const FSlateColor ScaleColour = bFailed ? UThemePaletteLibrary::GetThemeSlateColor(this, AlertToken) : CalcScaleNormalColour;
	for (UTextBlock* Text : { Txt_CalcTimes.Get(), Txt_CalcScale.Get() })
	{
		Text->SetFont(ScaleFont);
		Text->SetColorAndOpacity(ScaleColour);
	}
	// Slate widens each text by its outline; without this the outlined "×" stands apart from its number.
	const float OutlineGap = 2.f * ScaleFont.OutlineSettings.OutlineSize;
	CastChecked<UHorizontalBoxSlot>(Txt_CalcScale->Slot)->SetPadding(FMargin(-OutlineGap, 0.f, 0.f, 0.f));
	const FSKKBHudOrderSumPath Path = MakeSumPath();
	PlaceAtCorner(*Calc, Path.Start, 1.f, Path.StartRotationDeg);
	Calc->SetRenderOpacity(Motion.CalcOpacity);
}

void USKKBHudOrderTicketWidget::SetCargoIcon(UTexture2D* Icon)
{
	if (ShownIcon.Get() != Icon)
	{
		ShownIcon = Icon;
		Img_CargoIcon->SetBrushFromTexture(Icon);
	}
}

void USKKBHudOrderTicketWidget::ApplyContent(const FSKKBHudOrderMotionFrame& Motion)
{
	const bool bCargo = Motion.Content == ESKKBHudOrderContent::Cargo;
	const float Opacity = Motion.ContentOpacity;
	SetCargoIcon(Content.Icon.Get());
	Img_CargoIcon->SetRenderOpacity(bCargo && Content.Icon.IsValid() ? Opacity : 0.f);
	Img_CargoEmpty->SetRenderOpacity(bCargo ? 0.f : Opacity);
	Img_Chevrons->SetRenderOpacity(bCargo ? Opacity : 0.f);

	const FText Dash = FText::FromString(TEXT("—"));
	Txt_CargoName->SetText(bCargo ? Content.CargoName : Dash);
	Txt_Destination->SetText(!bCargo ? Dash : Content.bDestinationSealed ? SealedDestinationText : Content.Destination);
	Txt_Condition->SetText(bCargo ? Content.Condition : FText::GetEmpty());
	const FSlateColor TextColour(bCargo ? CargoTextColour : EmptyTextColour);
	Txt_CargoName->SetColorAndOpacity(TextColour);
	Txt_Destination->SetColorAndOpacity(TextColour);
	for (UTextBlock* Text : { Txt_CargoName.Get(), Txt_Destination.Get(), Txt_Condition.Get(), Txt_Status.Get() })
	{
		Text->SetRenderOpacity(Opacity);
	}

	const bool bRainbow = Motion.Plate == ESKKBHudOrderPlate::Delivered && Settlement.Outcome == EDeliveryOutcome::Perfect;
	FLinearColor SegmentColour = TransportColour;
	FText Status = TransportStatusText;
	if (Motion.Plate == ESKKBHudOrderPlate::Delivered)
	{
		SegmentColour = bRainbow ? FLinearColor::Transparent : OutcomeColour();
		Status = DeliveredStatusText;
	}
	else if (Motion.Plate == ESKKBHudOrderPlate::Empty)
	{
		SegmentColour = EmptyColour;
		Status = EmptyStatusText;
	}
	Img_HeaderSlant->SetColorAndOpacity(SegmentColour);
	Border_Status->SetBrushColor(SegmentColour);
	Img_StatusRainbow->SetVisibility(bRainbow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Txt_Status->SetText(Status);
	Txt_Status->SetColorAndOpacity(bRainbow ? FSlateColor(CargoTextColour) : StatusNormalColour);
}

void USKKBHudOrderTicketWidget::ApplySticker(const FSKKBHudOrderMotionFrame& Motion)
{
	Sticker->SetVisibility(Motion.StickerOpacity > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Sticker->SetRenderOpacity(Motion.StickerOpacity);
	Sticker->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(Motion.StickerScale), FVector2D::ZeroVector, StickerRotationDeg));
	Txt_Done->SetRenderOpacity(Motion.StickerDoneOpacity);
}

void USKKBHudOrderTicketWidget::ApplySum(const FSKKBHudOrderMotionFrame& Motion)
{
	Txt_Sum->SetVisibility(Motion.bSumVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Motion.bSumVisible)
	{
		return;
	}
	const int32 ShownPoints = FMath::FloorToInt(FMath::RoundToInt(Events.Sum) * Motion.SumShare01);
	Txt_Sum->SetText(FText::FromString(TEXT("+") + FText::AsNumber(ShownPoints).ToString()));
	// PlaceAtCorner reads the desired size, which follows the text only after a prepass.
	Txt_Sum->ForceLayoutPrepass();
	PlaceAtCorner(*Txt_Sum, Motion.SumPosition, Motion.SumScale, Motion.SumRotationDeg);
}
