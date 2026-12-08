#include "UI/Hud/SKKBHudOrderTicketWidget.h"

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

namespace
{
	FVector2D RotateDeg(const FVector2D& Point, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return FVector2D(Point.X * FMath::Cos(Radians) - Point.Y * FMath::Sin(Radians), Point.X * FMath::Sin(Radians) + Point.Y * FMath::Cos(Radians));
	}

	UCanvasPanelSlot* CanvasSlotOf(const UWidget& Widget)
	{
		return Cast<UCanvasPanelSlot>(Widget.Slot);
	}
}

USKKBHudOrderTicketWidget::USKKBHudOrderTicketWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USKKBHudOrderTicketWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!IsDesignTime())
	{
		Lower->SetClipping(EWidgetClipping::ClipToBounds);
		Sticker->SetRenderTransformPivot(FVector2D::ZeroVector);
		bRuntimeReady = CanvasSlotOf(*Img_Frame) && CanvasSlotOf(*Lower) && CanvasSlotOf(*Txt_Sum);
	}
}

FSKKBHudOrderSumPath USKKBHudOrderTicketWidget::MakeSumPath() const
{
	FSKKBHudOrderSumPath Path;
	Path.Start = StickerCentre + RotateDeg(DoneCentreInSticker, StickerRotationDeg);
	Path.Target = SumTarget;
	Path.StartRotationDeg = StickerRotationDeg;
	return Path;
}

void USKKBHudOrderTicketWidget::ApplyFrame(const FSKKBHudOrderFrame& Frame, float DeltaSeconds)
{
	if (IsDesignTime() || !bRuntimeReady)
	{
		return;
	}
	ClockS += DeltaSeconds;
	if (Frame.Content)
	{
		Content = *Frame.Content;
	}
	if (Frame.bHasOrder && !bHadOrder)
	{
		Events = FSKKBHudOrderEvents();
		Events.PickupAt = ClockS;
	}
	else if (Frame.bDelivered && Events.PickupAt.IsSet())
	{
		Events.DeliverAt = ClockS;
		Events.Sum = Frame.SettlementSum.Get(0.f);
	}
	else if (!Frame.bHasOrder && bHadOrder)
	{
		Events = FSKKBHudOrderEvents();
	}
	bHadOrder = Frame.bHasOrder;

	ApplyMotion(SKKBHudOrderMotion::Evaluate(ClockS, Events, Tuning, MakeSumPath()));
}

void USKKBHudOrderTicketWidget::ApplyMotion(const FSKKBHudOrderMotionFrame& Motion)
{
	Root->SetHeightOverride(Motion.Height);
	CanvasSlotOf(*Img_Frame)->SetSize(FVector2D(TicketWidth, Motion.Height));
	CanvasSlotOf(*Lower)->SetSize(FVector2D(TicketWidth, FMath::Max(Motion.Height - ShadowHeight, 0.f)));
	ApplyContent(Motion);
	ApplySticker(Motion);
	ApplySum(Motion);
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
	Txt_Destination->SetText(bCargo ? Content.Destination : Dash);
	Txt_Condition->SetText(bCargo ? Content.Condition : FText::GetEmpty());
	const FSlateColor TextColour(bCargo ? CargoTextColour : EmptyTextColour);
	Txt_CargoName->SetColorAndOpacity(TextColour);
	Txt_Destination->SetColorAndOpacity(TextColour);
	for (UTextBlock* Text : { Txt_CargoName.Get(), Txt_Destination.Get(), Txt_Condition.Get(), Txt_Status.Get() })
	{
		Text->SetRenderOpacity(Opacity);
	}

	FLinearColor SegmentColour = TransportColour;
	FText Status = TransportStatusText;
	if (Motion.Plate == ESKKBHudOrderPlate::Delivered)
	{
		SegmentColour = DeliveredColour;
		Status = DeliveredStatusText;
	}
	else if (Motion.Plate == ESKKBHudOrderPlate::Empty)
	{
		SegmentColour = EmptyColour;
		Status = EmptyStatusText;
	}
	SegmentColour.A = StatusSegmentOpacity;
	Img_HeaderStatus->SetColorAndOpacity(SegmentColour);
	Txt_Status->SetText(Status);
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
	const FString Sum = TEXT("+") + FText::AsNumber(FMath::RoundToInt(Events.Sum)).ToString();
	Txt_Sum->SetText(FText::FromString(Sum));
	// The path is from the full ticket's top-left corner; the canvas top follows the shrinking ticket.
	const FVector2D InCanvas = Motion.SumPosition + FVector2D(0.0, Motion.Height - Tuning.FullHeight);
	CanvasSlotOf(*Txt_Sum)->SetPosition(InCanvas);
	Txt_Sum->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(Motion.SumScale), FVector2D::ZeroVector, Motion.SumRotationDeg));
	Txt_Sum->SetRenderOpacity(Motion.SumOpacity);
}
