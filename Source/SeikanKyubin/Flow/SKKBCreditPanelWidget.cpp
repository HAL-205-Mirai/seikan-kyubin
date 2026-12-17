#include "Flow/SKKBCreditPanelWidget.h"

#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Engine/LocalPlayer.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Input/SKKBPadInputSubsystem.h"
#include "UI/Sound/SKKBUISoundProfile.h"

namespace
{
	constexpr float ScrollLineStep = 48.f;
	constexpr float ScrollPageStep = 280.f;
	constexpr float StickScrollSpeed = 720.f;
}

bool USKKBCreditPanelWidget::IsBackKey(const FKey& Key)
{
	return Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right;
}

void USKKBCreditPanelWidget::OnOpened()
{
	ScrollCooldownS = 0.f;
	PressedBackKey = FKey();
	if (Scroll_Body)
	{
		Scroll_Body->ScrollToStart();
	}
}

UWidget* USKKBCreditPanelWidget::GetInitialFocus() const
{
	return Btn_Back->GetHit();
}

void USKKBCreditPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UButton* BackHit = Btn_Back->GetHit();
	for (EUINavigation Direction : { EUINavigation::Up, EUINavigation::Down, EUINavigation::Left, EUINavigation::Right })
	{
		BackHit->SetNavigationRuleBase(Direction, EUINavigationRule::Stop);
	}
	Btn_Back->OnClicked.AddUniqueDynamic(this, &USKKBCreditPanelWidget::HandleBackClicked);
}

void USKKBCreditPanelWidget::HandleBackClicked()
{
	OnBackRequested.Broadcast();
}

void USKKBCreditPanelWidget::ScrollBy(float Delta)
{
	if (Scroll_Body)
	{
		const float Before = Scroll_Body->GetScrollOffset();
		const float End = Scroll_Body->GetScrollOffsetOfEnd();
		const float Offset = FMath::Clamp(Before + Delta, 0.f, End);
		Scroll_Body->SetScrollOffset(Offset);
		if (Offset != Before)
		{
			const bool bBoundary = Offset == 0.f || Offset == End;
			if (bBoundary || ScrollCooldownS <= 0.f)
			{
				SKKBUISound::Play(this, bBoundary ? ESKKBUISound::ScrollBoundary : ESKKBUISound::ScrollStep);
				ScrollCooldownS = 0.1f;
			}
		}
	}
}

FReply USKKBCreditPanelWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (IsBackKey(Key))
	{
		if (!InKeyEvent.IsRepeat())
		{
			PressedBackKey = Key;
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Up)
	{
		ScrollBy(-ScrollLineStep);
		return FReply::Handled();
	}
	if (Key == EKeys::Down)
	{
		ScrollBy(ScrollLineStep);
		return FReply::Handled();
	}
	if (Key == EKeys::PageUp)
	{
		ScrollBy(-ScrollPageStep);
		return FReply::Handled();
	}
	if (Key == EKeys::PageDown)
	{
		ScrollBy(ScrollPageStep);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply USKKBCreditPanelWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (IsBackKey(Key))
	{
		const bool bActs = PressedBackKey.IsValid() && PressedBackKey == Key;
		PressedBackKey = FKey();
		if (bActs)
		{
			OnBackRequested.Broadcast();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

void USKKBCreditPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const USKKBPadInputSubsystem* Input = Player ? Player->GetSubsystem<USKKBPadInputSubsystem>() : nullptr;
	if (Input)
	{
		ScrollFromPad(Input->GetState(), InDeltaTime);
	}
	else
	{
		ScrollCooldownS = FMath::Max(0.f, ScrollCooldownS - InDeltaTime);
	}
}

void USKKBCreditPanelWidget::ScrollFromPad(const FSKKBPadState& Pad, float DeltaSeconds)
{
	ScrollCooldownS = FMath::Max(0.f, ScrollCooldownS - DeltaSeconds);
	const float RightY = Pad.GetStick(ESKKBPadKey::RS).Y;
	const float Axis = RightY != 0.f ? RightY : Pad.GetStick(ESKKBPadKey::LS).Y;
	if (Axis != 0.f)
	{
		ScrollBy(Axis * StickScrollSpeed * FMath::Min(DeltaSeconds, 0.1f));
	}
}

FReply USKKBCreditPanelWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	const FKey Key = InAnalogEvent.GetKey();
	if (Key == EKeys::Gamepad_LeftY || Key == EKeys::Gamepad_RightY)
	{
		// NativeTick reads the held stick. Keep Slate navigation on Back.
		return FReply::Handled();
	}
	return Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}
