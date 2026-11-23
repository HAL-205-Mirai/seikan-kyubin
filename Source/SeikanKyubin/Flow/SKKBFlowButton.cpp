#include "Flow/SKKBFlowButton.h"

#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"

ESKKBFlowButtonState ResolveFlowButtonState(bool bLocked, bool bSelected, bool bPressed)
{
	if (bLocked)
	{
		return bSelected ? ESKKBFlowButtonState::LockedSelected : ESKKBFlowButtonState::Locked;
	}
	if (bPressed)
	{
		return ESKKBFlowButtonState::Pressed;
	}
	return bSelected ? ESKKBFlowButtonState::Selected : ESKKBFlowButtonState::Normal;
}

USKKBFlowButton::USKKBFlowButton()
{
	FSlateBrush FlatBrush;
	FlatBrush.DrawAs = ESlateBrushDrawType::Image;
	FlatBrush.ImageType = ESlateBrushImageType::NoImage;
	FlatBrush.TintColor = FLinearColor::White;

	WidgetStyle.Normal = FlatBrush;
	WidgetStyle.Hovered = FlatBrush;
	WidgetStyle.Pressed = FlatBrush;
	WidgetStyle.Disabled = FlatBrush;
	WidgetStyle.NormalPadding = FMargin(0.f);
	WidgetStyle.PressedPadding = FMargin(0.f);
}

TSharedRef<SWidget> USKKBFlowButton::RebuildWidget()
{
	const TSharedRef<SWidget> Widget = Super::RebuildWidget();
	MyButton->SetOnClicked(FOnClicked::CreateUObject(this, &USKKBFlowButton::HandleSlateClicked));
	return Widget;
}

const FSKKBFlowButtonLook& USKKBFlowButton::RefreshLook(bool bSelected)
{
	const FSKKBFlowButtonLook& Look = GetLook(ResolveFlowButtonState(bLocked, bSelected, IsPressed()));
	SetBackgroundColor(Look.Background);
	SetColorAndOpacity(Look.Content);
	return Look;
}

FReply USKKBFlowButton::HandleSlateClicked()
{
	return bLocked ? FReply::Handled() : SlateHandleClicked();
}

const FSKKBFlowButtonLook& USKKBFlowButton::GetLook(ESKKBFlowButtonState State) const
{
	switch (State)
	{
	case ESKKBFlowButtonState::Selected: return SelectedLook;
	case ESKKBFlowButtonState::Pressed: return PressedLook;
	case ESKKBFlowButtonState::Locked: return LockedLook;
	case ESKKBFlowButtonState::LockedSelected: return LockedSelectedLook;
	default: return NormalLook;
	}
}
