#include "Flow/SKKBFlowButton.h"

#include "Styling/SlateTypes.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Plate/SKKBPlate.h"
#include "UI/Plate/SKKBPlateStyle.h"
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

void USKKBFlowButton::SetPlate(USKKBPlate* InPlate)
{
	Plate = InPlate;
	ShownState.Reset();
}

const FSKKBFlowButtonLook& USKKBFlowButton::RefreshLook(bool bSelected)
{
	static const FSKKBFlowButtonLook NoLook;
	const ESKKBFlowButtonState State = ResolveFlowButtonState(bLocked, bSelected, IsPressed());
	const FSKKBFlowButtonLook& Look = Style ? Style->GetLook(State) : NoLook;
	const USKKBStyleProfile& Profile = USKKBStyleProfile::Get();

	SetColorAndOpacity(Look.ContentToken.IsNone() ? FLinearColor::White : UThemePaletteLibrary::GetThemeColor(this, Look.ContentToken));

	if (UWidget* Content = GetContent())
	{
		Content->SetRenderShear(FVector2D(bSlantContent ? SKKBPlate::GetContentShearDeg(Look.Plate, Profile) : 0.f, 0.));
	}

	if (USKKBPlate* ShownPlate = Plate.Get())
	{
		SetBackgroundColor(FLinearColor::Transparent);
		if (!ShownState.IsSet())
		{
			ShownPlate->SetStyle(Look.Plate);
		}
		else if (ShownState.GetValue() != State)
		{
			ShownPlate->TransitionTo(Look.Plate, Profile.Motion.TransitionSec, Profile.Motion.SelectionFillSec);
		}
	}
	else
	{
		const FSKKBPlateLayer* Fill = Look.Plate && Look.Plate->Fill.bEnabled && !Look.Plate->Fill.Token.IsNone() ? &Look.Plate->Fill : nullptr;
		FLinearColor Background = Fill ? UThemePaletteLibrary::GetThemeColor(this, Fill->Token) : FLinearColor::Transparent;
		Background.A *= Fill ? Fill->Opacity : 0.f;
		SetBackgroundColor(Background);
	}
	ShownState = State;
	return Look;
}

FReply USKKBFlowButton::HandleSlateClicked()
{
	return bLocked ? FReply::Handled() : SlateHandleClicked();
}
