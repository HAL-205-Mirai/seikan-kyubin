#include "Flight/UI/PauseMenuWidget.h"

#include "Components/Button.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Flight/Graphics/FlightWindowMode.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/SKKBSettingRowWidget.h"

UWidget* UPauseMenuWidget::GetInitialFocus() const
{
	return Btn_Resume->GetHit();
}

void UPauseMenuWidget::OnOpened()
{
	CloseKeys.Reset();
	OpenGuard.Start(FPlatformTime::Seconds());
	ShowCurrentValues();
	bClosing = false;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ShowFade();
}

void UPauseMenuWidget::OnClosed()
{
	bClosing = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPauseMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AdvanceFade(InDeltaTime);
}

void UPauseMenuWidget::AdvanceFade(float DeltaSeconds)
{
	const float Target = bClosing ? 0.f : 1.f;
	if (FadeShare != Target)
	{
		const float Seconds = Fade.GetSeconds(USKKBMotionProfile::Get());
		FadeShare = Seconds > 0.f ? FMath::FInterpConstantTo(FadeShare, Target, DeltaSeconds, 1.f / Seconds) : Target;
		ShowFade();
	}
	if (bClosing && FadeShare == 0.f)
	{
		RemoveFromParent();
	}
}

void UPauseMenuWidget::ShowFade()
{
	SetRenderOpacity(Fade.GetAlpha(USKKBMotionProfile::Get(), FadeShare));
}

UFlightInputSettings* UPauseMenuWidget::GetInputSettings() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UFlightInputSettings>() : nullptr;
}

bool UPauseMenuWidget::ReadFullscreen() const
{
	return FlightWindowMode::IsFullscreen();
}

void UPauseMenuWidget::WriteFullscreen(bool bFullscreen)
{
	FlightWindowMode::SetFullscreen(bFullscreen);
}

void UPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UButton* InvertHit = Row_InvertY->GetHit();
	UButton* FullscreenHit = Row_Fullscreen->GetHit();
	UButton* ResumeHit = Btn_Resume->GetHit();
	UButton* QuitHit = Btn_Quit->GetHit();
	const auto SetCustomRule = [this](UButton* Hit, EUINavigation Direction, FName Handler)
	{
		FCustomWidgetNavigationDelegate Delegate;
		Delegate.BindUFunction(this, Handler);
		Hit->SetNavigationRuleCustom(Direction, Delegate);
	};
	InvertHit->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);
	SetCustomRule(InvertHit, EUINavigation::Down, GET_FUNCTION_NAME_CHECKED(UPauseMenuWidget, HandleInvertDown));
	SetCustomRule(FullscreenHit, EUINavigation::Up, GET_FUNCTION_NAME_CHECKED(UPauseMenuWidget, HandleFullscreenUp));
	SetCustomRule(FullscreenHit, EUINavigation::Down, GET_FUNCTION_NAME_CHECKED(UPauseMenuWidget, HandleFullscreenDown));
	SetCustomRule(ResumeHit, EUINavigation::Up, GET_FUNCTION_NAME_CHECKED(UPauseMenuWidget, HandleResumeUp));
	ResumeHit->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop);
	ResumeHit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	ResumeHit->SetNavigationRuleExplicit(EUINavigation::Right, QuitHit);
	SetCustomRule(QuitHit, EUINavigation::Up, GET_FUNCTION_NAME_CHECKED(UPauseMenuWidget, HandleQuitUp));
	QuitHit->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop);
	QuitHit->SetNavigationRuleExplicit(EUINavigation::Left, ResumeHit);
	QuitHit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);

	Btn_Resume->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
	Btn_Quit->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleQuitClicked);
	Row_InvertY->OnValueChanged.AddUniqueDynamic(this, &UPauseMenuWidget::HandleInvertChanged);
	Row_Fullscreen->OnValueChanged.AddUniqueDynamic(this, &UPauseMenuWidget::HandleFullscreenChanged);
	ShowCurrentValues();
}

UWidget* UPauseMenuWidget::HandleInvertDown(EUINavigation Direction)
{
	return Row_Fullscreen->EnterAt(Row_InvertY->GetHighlightedIndex());
}

UWidget* UPauseMenuWidget::HandleFullscreenUp(EUINavigation Direction)
{
	return Row_InvertY->EnterAt(Row_Fullscreen->GetHighlightedIndex());
}

UWidget* UPauseMenuWidget::HandleFullscreenDown(EUINavigation Direction)
{
	const USKKBButtonWidget* Below = Row_Fullscreen->GetHighlightedIndex() == OnOptionIndex ? Btn_Resume : Btn_Quit;
	return Below->GetHit();
}

UWidget* UPauseMenuWidget::HandleResumeUp(EUINavigation Direction)
{
	return Row_Fullscreen->EnterAt(OnOptionIndex);
}

UWidget* UPauseMenuWidget::HandleQuitUp(EUINavigation Direction)
{
	return Row_Fullscreen->EnterAt(OffOptionIndex);
}

void UPauseMenuWidget::ShowCurrentValues()
{
	if (const UFlightInputSettings* Settings = GetInputSettings())
	{
		Row_InvertY->SetSelectedIndex(Settings->IsPitchInverted() ? OnOptionIndex : OffOptionIndex);
	}
	Row_Fullscreen->SetSelectedIndex(ReadFullscreen() ? OnOptionIndex : OffOptionIndex);
}

void UPauseMenuWidget::HandleResumeClicked()
{
	if (ASKKBPlayerController* PC = Cast<ASKKBPlayerController>(GetOwningPlayer()))
	{
		PC->ClosePauseMenu();
	}
}

void UPauseMenuWidget::HandleQuitClicked()
{
	if (ASKKBPlayerController* PC = Cast<ASKKBPlayerController>(GetOwningPlayer()))
	{
		PC->QuitRound();
	}
}

void UPauseMenuWidget::HandleInvertChanged(int32 NewIndex)
{
	if (UFlightInputSettings* Settings = GetInputSettings())
	{
		Settings->SetInvertPitch(NewIndex == OnOptionIndex);
	}
}

void UPauseMenuWidget::HandleFullscreenChanged(int32 NewIndex)
{
	WriteFullscreen(NewIndex == OnOptionIndex);
}

FReply UPauseMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const bool bAccept = FSlateApplication::Get().GetNavigationActionFromKey(InKeyEvent) == EUINavigationAction::Accept;
	if (bAccept && OpenGuard.SwallowsAccept(FPlatformTime::Seconds(), InKeyEvent.IsRepeat()))
	{
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Close keys act on release (see FCloseKeyLatch), so the key is up again when the game gets focus back.
	if (CloseKeys.OnKeyDown(InKeyEvent.GetKey(), InKeyEvent.IsRepeat()))
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UPauseMenuWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (CloseKeys.OnKeyUp(InKeyEvent.GetKey()))
	{
		HandleResumeClicked();
		return FReply::Handled();
	}
	if (PauseMenuInput::IsCloseKey(InKeyEvent.GetKey()))
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

FReply UPauseMenuWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (OpenGuard.IsActive(FPlatformTime::Seconds()))
	{
		return HandledOnResume();
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UPauseMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return HandledOnResume();
}

FReply UPauseMenuWidget::HandledOnResume() const
{
	// Without a focus target in the reply, Slate gives the focus to the focusable widget under the pointer: the viewport.
	return FReply::Handled().SetUserFocus(Btn_Resume->GetHit()->TakeWidget(), EFocusCause::Mouse);
}
