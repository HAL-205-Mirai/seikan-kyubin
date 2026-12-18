#include "UI/Components/SKKBSettingOptionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBButtonWidget.h"

void USKKBSettingOptionWidget::SetLabel(FText InLabel)
{
	Txt_Label->SetText(InLabel);
}

void USKKBSettingOptionWidget::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
	ApplyPlateState();
}

void USKKBSettingOptionWidget::ApplyPlateState()
{
	const ESKKBUIState State = bSelected || Motion.IsPressed() ? ESKKBUIState::Active : ESKKBUIState::Default;
	SKKBBoxState::SnapTree(*WidgetTree, State);
}

void USKKBSettingOptionWidget::SetOutlined(bool bOutlined)
{
	Outline->SetVisibility(bOutlined ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

void USKKBSettingOptionWidget::PlayPressed()
{
	Motion.Press();
	ApplyMotion();
	ApplyPlateState();
}

void USKKBSettingOptionWidget::PlayReleased()
{
	Motion.Release();
	ApplyMotion();
	ApplyPlateState();
}

void USKKBSettingOptionWidget::CancelPress()
{
	Motion.Cancel();
	ApplyMotion();
	ApplyPlateState();
}

void USKKBSettingOptionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Btn_Hit->SetStyle(MakeFlatButtonStyle());
	Btn_Hit->OnPressed.AddUniqueDynamic(this, &USKKBSettingOptionWidget::HandleHitPressed);
	Btn_Hit->OnReleased.AddUniqueDynamic(this, &USKKBSettingOptionWidget::HandleHitReleased);
	Btn_Hit->OnClicked.AddUniqueDynamic(this, &USKKBSettingOptionWidget::HandleHitClicked);
	Btn_Hit->OnHovered.AddUniqueDynamic(this, &USKKBSettingOptionWidget::HandleHitHovered);
	Btn_Hit->OnUnhovered.AddUniqueDynamic(this, &USKKBSettingOptionWidget::HandleHitUnhovered);

	SetOutlined(false);
	ApplyMotion();
}

void USKKBSettingOptionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Motion.Advance(InDeltaTime))
	{
		ApplyMotion();
	}
}

void USKKBSettingOptionWidget::HandleHitPressed()
{
	bPressed = true;
	bPressCancelled = false;
	PlayPressed();
}

void USKKBSettingOptionWidget::HandleHitReleased()
{
	if (bPressed)
	{
		bPressed = false;
		CancelPress();
	}
}

void USKKBSettingOptionWidget::HandleHitClicked()
{
	if (bPressCancelled)
	{
		bPressCancelled = false;
		return;
	}
	OnClicked.ExecuteIfBound();
}

void USKKBSettingOptionWidget::HandleHitHovered()
{
	OnHoverChanged.ExecuteIfBound(true);
}

void USKKBSettingOptionWidget::HandleHitUnhovered()
{
	if (bPressed)
	{
		bPressed = false;
		bPressCancelled = true;
		CancelPress();
	}
	OnHoverChanged.ExecuteIfBound(false);
}

void USKKBSettingOptionWidget::ApplyMotion()
{
	Body->SetRenderScale(FVector2D(Motion.GetScale(), Motion.GetScale()));
	Flash->SetRenderOpacity(Motion.IsPressed() ? 1.f : 0.f);
}
