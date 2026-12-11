#include "UI/Hud/SKKBHudWaypointWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/Hud/SKKBHudWaypointFrame.h"

namespace
{
	void SetText(UTextBlock& Block, const FString& Text)
	{
		Block.SetText(FText::FromString(Text));
		Block.SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	void SetPickupIcon(UImage& Image, UTexture2D* Icon, const FSlateBrush& Default)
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

void USKKBHudWaypointWidget::NativeConstruct()
{
	Super::NativeConstruct();
	DefaultPickupBrush = Img_Pickup->GetBrush();
}

void USKKBHudWaypointWidget::Apply(const FSKKBHudWaypointMarker& Marker, float Opacity)
{
	const bool bDestination = Marker.Kind == ESKKBHudWaypointKind::Destination;
	Img_Destination->SetVisibility(bDestination ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	Img_Pickup->SetVisibility(bDestination ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	SetPickupIcon(*Img_Pickup, Marker.Icon.Get(), DefaultPickupBrush);
	SetText(*Txt_Number, Marker.Number);
	SetText(*Txt_Unit, Marker.Unit);
	if (Img_Arrow)
	{
		Img_Arrow->SetVisibility(Marker.ArrowAngleDeg ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (Marker.ArrowAngleDeg)
		{
			Img_Arrow->SetRenderTransformAngle(*Marker.ArrowAngleDeg);
			Img_Arrow->SetRenderTranslation(SKKBHudWaypoint::ArrowOffset(*Marker.ArrowAngleDeg, ArrowBoxHalfSize, ArrowBoxCentre));
		}
	}
	SetRenderOpacity(Opacity);
}
