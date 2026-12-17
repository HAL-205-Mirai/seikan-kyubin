#include "UI/Components/SKKBSettingLevelRowWidget.h"

#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/SKKBSettingOptionWidget.h"
#include "UI/Sound/SKKBUISoundProfile.h"

bool USKKBSettingLevelRowWidget::IsSegmentFilled(int32 Index, int32 InValue, int32 InStep)
{
	return Index * InStep < InValue;
}

int32 USKKBSettingLevelRowWidget::SegmentIndexAt(float LocalX, float SegmentWidth, float Gap, int32 SegmentCount)
{
	const float Pitch = SegmentWidth + Gap;
	if (LocalX < 0.f || Pitch <= 0.f)
	{
		return -1;
	}
	const int32 Index = FMath::FloorToInt(LocalX / Pitch);
	return Index < SegmentCount ? Index : -1;
}

int32 USKKBSettingLevelRowWidget::ValueForSegmentClick(int32 Index, int32 CurrentValue, int32 InMinValue, int32 InMaxValue, int32 InStep)
{
	const int32 Target = FMath::Clamp((Index + 1) * InStep, InMinValue, InMaxValue);
	return Index == 0 && CurrentValue == Target && InMinValue == 0 ? InMinValue : Target;
}

void USKKBSettingLevelRowWidget::SetValue(int32 NewValue)
{
	Value = FMath::Clamp(NewValue, MinValue, MaxValue);
	ShowValue();
}

void USKKBSettingLevelRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Hit->SetStyle(MakeFlatButtonStyle());
	Hit->OnHovered.AddUniqueDynamic(this, &USKKBSettingLevelRowWidget::HandleHitHovered);
	Hit->OnUnhovered.AddUniqueDynamic(this, &USKKBSettingLevelRowWidget::HandleHitUnhovered);
	// The plate sits over the hit area as a child with a hit button of its own: it must take neither the click nor the focus.
	Plate->SetVisibility(ESlateVisibility::HitTestInvisible);

	FCustomWidgetNavigationDelegate Left;
	Left.BindDynamic(this, &USKKBSettingLevelRowWidget::HandleNavigateLeft);
	Hit->SetNavigationRuleCustom(EUINavigation::Left, Left);

	FCustomWidgetNavigationDelegate Right;
	Right.BindDynamic(this, &USKKBSettingLevelRowWidget::HandleNavigateRight);
	Hit->SetNavigationRuleCustom(EUINavigation::Right, Right);
}

void USKKBSettingLevelRowWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	Txt_Caption->SetText(Caption);
	Plate->SetSelected(true);
	ShowValue();
	ShowOutline();
}

void USKKBSettingLevelRowWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bFocused = true;
	ShowOutline();
	if (InFocusEvent.GetCause() == EFocusCause::Navigation)
	{
		SKKBUISound::Play(this, ESKKBUISound::FocusMove);
	}
}

void USKKBSettingLevelRowWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bFocused = false;
	ShowOutline();
}

FReply USKKBSettingLevelRowWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
	}
	const FGeometry SegmentsGeometry = Box_Segments->GetCachedGeometry();
	const FVector2D Local = SegmentsGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
	const FVector2D Size = SegmentsGeometry.GetLocalSize();
	if (Local.Y < 0.0 || Local.Y > Size.Y)
	{
		return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
	}
	const int32 Index = SegmentIndexAt(static_cast<float>(Local.X), static_cast<float>(SegmentSize.X), SegmentGap, Box_Segments->GetChildrenCount());
	if (Index < 0)
	{
		return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
	}
	ChangeByPlayer(ValueForSegmentClick(Index, Value, MinValue, MaxValue, Step));
	return FReply::Handled().SetUserFocus(Hit->TakeWidget(), EFocusCause::Mouse);
}

UWidget* USKKBSettingLevelRowWidget::HandleNavigateLeft(EUINavigation Direction)
{
	StepByPlayer(-1);
	return Hit;
}

UWidget* USKKBSettingLevelRowWidget::HandleNavigateRight(EUINavigation Direction)
{
	StepByPlayer(1);
	return Hit;
}

void USKKBSettingLevelRowWidget::HandleHitHovered()
{
	bHovered = true;
	ShowOutline();
}

void USKKBSettingLevelRowWidget::HandleHitUnhovered()
{
	bHovered = false;
	ShowOutline();
}

void USKKBSettingLevelRowWidget::StepByPlayer(int32 Direction)
{
	ChangeByPlayer(Value + Direction * Step);
}

void USKKBSettingLevelRowWidget::ChangeByPlayer(int32 NewValue)
{
	const int32 Clamped = FMath::Clamp(NewValue, MinValue, MaxValue);
	if (Clamped == Value)
	{
		return;
	}
	Value = Clamped;
	ShowValue();
	Plate->PlayReleased();
	const USoundBase* StepSound = USKKBUISoundProfile::Get().Sounds.ValueStep;
	SKKBUISound::Play(this, StepSound && !StepSound->IsLooping() ? ESKKBUISound::ValueStep : ESKKBUISound::FocusMove);
	OnValueChanged.Broadcast(Value);
}

void USKKBSettingLevelRowWidget::ShowValue()
{
	Plate->SetLabel(FText::Format(INVTEXT("{0}{1}"), FText::AsNumber(Value), Suffix));
	for (int32 Index = 0; Index < Box_Segments->GetChildrenCount(); ++Index)
	{
		SKKBBoxState::SnapSubtree(*Box_Segments->GetChildAt(Index), IsSegmentFilled(Index, Value, Step) ? ESKKBUIState::Active : ESKKBUIState::Default);
	}
}

void USKKBSettingLevelRowWidget::ShowOutline()
{
	Plate->SetOutlined(bFocused || bHovered);
}
