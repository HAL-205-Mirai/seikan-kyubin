#include "Flow/SKKBSettingsPanelWidget.h"

#include "Audio/SKKBAudioSettings.h"
#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Graphics/FlightWindowMode.h"
#include "Flight/Input/FlightInputSettings.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/SKKBSettingLevelRowWidget.h"
#include "UI/Components/SKKBSettingRowWidget.h"

namespace
{
	constexpr int32 DefaultFrameLimitIndex = 1;
}

int32 USKKBSettingsPanelWidget::FrameLimitForIndex(int32 Index)
{
	return Index >= 0 && Index < UE_ARRAY_COUNT(FrameLimitOptions) ? FrameLimitOptions[Index] : UFlightGraphicsSettings::DefaultFrameLimit;
}

int32 USKKBSettingsPanelWidget::IndexForFrameLimit(int32 FrameLimit)
{
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(FrameLimitOptions); ++Index)
	{
		if (FrameLimitOptions[Index] == FrameLimit)
		{
			return Index;
		}
	}
	return DefaultFrameLimitIndex;
}

bool USKKBSettingsPanelWidget::IsBackKey(const FKey& Key)
{
	return Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right;
}

int32 USKKBSettingsPanelWidget::NextTab(int32 Tab, int32 Direction)
{
	return (Tab + Direction + TabCount) % TabCount;
}

void USKKBSettingsPanelWidget::OnOpened()
{
	PressedBackKey = FKey();
	ShowTab(0);
	ShowCurrentValues();
}

UWidget* USKKBSettingsPanelWidget::GetInitialFocus() const
{
	return RowHitsOf(ShownTab)[0];
}

UFlightInputSettings* USKKBSettingsPanelWidget::GetInputSettings() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UFlightInputSettings>() : nullptr;
}

UFlightGraphicsSettings* USKKBSettingsPanelWidget::GetGraphicsSettings() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFlightGraphicsSettings>() : nullptr;
}

USKKBAudioSettings* USKKBSettingsPanelWidget::GetAudioSettings() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<USKKBAudioSettings>() : nullptr;
}

USKKBRoundTimeSettings* USKKBSettingsPanelWidget::GetRoundTimeSettings() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<USKKBRoundTimeSettings>() : nullptr;
}

bool USKKBSettingsPanelWidget::ReadFullscreen() const
{
	return FlightWindowMode::IsFullscreen();
}

void USKKBSettingsPanelWidget::WriteFullscreen(bool bFullscreen)
{
	FlightWindowMode::SetFullscreen(bFullscreen);
}

bool USKKBSettingsPanelWidget::IsFocusOnTabs() const
{
	APlayerController* Player = GetOwningPlayer();
	return Player && Row_Tabs->GetHit()->HasUserFocus(Player);
}

void USKKBSettingsPanelWidget::FocusWidget(UWidget* Widget)
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Widget->SetUserFocus(Player);
	}
}

TArray<UButton*> USKKBSettingsPanelWidget::RowHitsOf(int32 Tab) const
{
	switch (Tab)
	{
	case 0: return { Row_Fullscreen->GetHit(), Row_Quality->GetHit(), Row_FrameLimit->GetHit(), Row_VSync->GetHit(), Row_MotionBlur->GetHit() };
	case 1: return { Row_RoundTime->GetHit(), Row_InvertY->GetHit(), Row_Sensitivity->GetHit() };
	default: return { Row_MasterVolume->GetHit(), Row_BgmVolume->GetHit(), Row_SfxVolume->GetHit() };
	}
}

void USKKBSettingsPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ConstructNavigation();

	// A tab change plays TabChange in HandleTabChanged, so the tab row plays no Confirm for it.
	Row_Tabs->bConfirmOnChange = false;
	Row_Tabs->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleTabChanged);
	Btn_Back->OnClicked.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleBackClicked);
	Row_Fullscreen->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleFullscreenChanged);
	Row_Quality->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleQualityChanged);
	Row_FrameLimit->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleFrameLimitChanged);
	Row_VSync->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleVSyncChanged);
	Row_MotionBlur->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleMotionBlurChanged);
	Row_RoundTime->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleRoundTimeChanged);
	Row_InvertY->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleInvertChanged);
	Row_Sensitivity->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleSensitivityChanged);
	Row_MasterVolume->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleMasterVolumeChanged);
	Row_BgmVolume->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleBgmVolumeChanged);
	Row_SfxVolume->OnValueChanged.AddUniqueDynamic(this, &USKKBSettingsPanelWidget::HandleSfxVolumeChanged);
	ShowTab(0);
	ShowCurrentValues();
}

void USKKBSettingsPanelWidget::ConstructNavigation()
{
	UButton* TabsHit = Row_Tabs->GetHit();
	UButton* BackHit = Btn_Back->GetHit();

	TabsHit->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);
	FCustomWidgetNavigationDelegate TabsDown;
	TabsDown.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(USKKBSettingsPanelWidget, HandleTabsDown));
	TabsHit->SetNavigationRuleCustom(EUINavigation::Down, TabsDown);

	for (int32 Tab = 0; Tab < TabCount; ++Tab)
	{
		const TArray<UButton*> Hits = RowHitsOf(Tab);
		for (int32 Index = 0; Index < Hits.Num(); ++Index)
		{
			Hits[Index]->SetNavigationRuleExplicit(EUINavigation::Up, Index == 0 ? TabsHit : Hits[Index - 1]);
			Hits[Index]->SetNavigationRuleExplicit(EUINavigation::Down, Index == Hits.Num() - 1 ? BackHit : Hits[Index + 1]);
		}
	}

	FCustomWidgetNavigationDelegate BackUp;
	BackUp.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(USKKBSettingsPanelWidget, HandleBackUp));
	BackHit->SetNavigationRuleCustom(EUINavigation::Up, BackUp);
	BackHit->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop);
	BackHit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	BackHit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
}

UWidget* USKKBSettingsPanelWidget::HandleTabsDown(EUINavigation Direction)
{
	return RowHitsOf(ShownTab)[0];
}

UWidget* USKKBSettingsPanelWidget::HandleBackUp(EUINavigation Direction)
{
	return RowHitsOf(ShownTab).Last();
}

void USKKBSettingsPanelWidget::ShowTab(int32 Tab)
{
	ShownTab = FMath::Clamp(Tab, 0, TabCount - 1);
	Switcher_Pages->SetActiveWidgetIndex(ShownTab);
	Row_Tabs->SetSelectedIndex(ShownTab);
}

void USKKBSettingsPanelWidget::MoveToTab(int32 Direction)
{
	const bool bKeepOnTabs = IsFocusOnTabs();
	HandleTabChanged(NextTab(ShownTab, Direction));
	if (!bKeepOnTabs)
	{
		FocusWidget(RowHitsOf(ShownTab)[0]);
	}
}

void USKKBSettingsPanelWidget::ShowCurrentValues()
{
	if (const UFlightInputSettings* Input = GetInputSettings())
	{
		Row_InvertY->SetSelectedIndex(Input->IsPitchInverted() ? OnOptionIndex : OffOptionIndex);
		Row_Sensitivity->SetValue(Input->GetStickSensitivity());
	}
	if (const UFlightGraphicsSettings* Graphics = GetGraphicsSettings())
	{
		Row_Quality->SetSelectedIndex(static_cast<int32>(Graphics->GetPreset()));
		Row_FrameLimit->SetSelectedIndex(IndexForFrameLimit(Graphics->GetFrameLimit()));
		Row_VSync->SetSelectedIndex(Graphics->IsVSyncEnabled() ? OnOptionIndex : OffOptionIndex);
		Row_MotionBlur->SetSelectedIndex(Graphics->IsMotionBlurEnabled() ? OnOptionIndex : OffOptionIndex);
	}
	if (const USKKBAudioSettings* Audio = GetAudioSettings())
	{
		Row_MasterVolume->SetValue(Audio->GetMasterVolume());
		Row_BgmVolume->SetValue(Audio->GetBgmVolume());
		Row_SfxVolume->SetValue(Audio->GetSfxVolume());
	}
	if (const USKKBRoundTimeSettings* RoundTime = GetRoundTimeSettings())
	{
		Row_RoundTime->SetSelectedIndex(USKKBRoundTimeSettings::IndexForMinutes(RoundTime->GetMinutes()));
		Row_RoundTime->ShowRankingBadge(RoundTime->GetDurationS());
	}
	Row_Fullscreen->SetSelectedIndex(ReadFullscreen() ? OnOptionIndex : OffOptionIndex);
}

void USKKBSettingsPanelWidget::HandleTabChanged(int32 NewIndex)
{
	const int32 Previous = ShownTab;
	ShowTab(NewIndex);
	if (ShownTab != Previous)
	{
		SKKBUISound::Play(this, ESKKBUISound::TabChange);
	}
}

void USKKBSettingsPanelWidget::HandleBackClicked()
{
	OnBackRequested.Broadcast();
}

void USKKBSettingsPanelWidget::HandleFullscreenChanged(int32 NewIndex)
{
	WriteFullscreen(NewIndex == OnOptionIndex);
}

void USKKBSettingsPanelWidget::HandleQualityChanged(int32 NewIndex)
{
	if (UFlightGraphicsSettings* Graphics = GetGraphicsSettings())
	{
		Graphics->SetPreset(static_cast<EFlightGraphicsPreset>(FMath::Clamp(NewIndex, 0, static_cast<int32>(EFlightGraphicsPreset::High))));
	}
}

void USKKBSettingsPanelWidget::HandleFrameLimitChanged(int32 NewIndex)
{
	if (UFlightGraphicsSettings* Graphics = GetGraphicsSettings())
	{
		Graphics->SetFrameLimit(FrameLimitForIndex(NewIndex));
	}
}

void USKKBSettingsPanelWidget::HandleVSyncChanged(int32 NewIndex)
{
	if (UFlightGraphicsSettings* Graphics = GetGraphicsSettings())
	{
		Graphics->SetVSyncEnabled(NewIndex == OnOptionIndex);
	}
}

void USKKBSettingsPanelWidget::HandleMotionBlurChanged(int32 NewIndex)
{
	if (UFlightGraphicsSettings* Graphics = GetGraphicsSettings())
	{
		Graphics->SetMotionBlurEnabled(NewIndex == OnOptionIndex);
	}
}

void USKKBSettingsPanelWidget::HandleRoundTimeChanged(int32 NewIndex)
{
	if (USKKBRoundTimeSettings* RoundTime = GetRoundTimeSettings())
	{
		RoundTime->SetMinutes(USKKBRoundTimeSettings::MinutesForIndex(NewIndex));
		Row_RoundTime->ShowRankingBadge(RoundTime->GetDurationS());
	}
}

void USKKBSettingsPanelWidget::HandleInvertChanged(int32 NewIndex)
{
	if (UFlightInputSettings* Input = GetInputSettings())
	{
		Input->SetInvertPitch(NewIndex == OnOptionIndex);
	}
}

void USKKBSettingsPanelWidget::HandleSensitivityChanged(int32 NewValue)
{
	if (UFlightInputSettings* Input = GetInputSettings())
	{
		Input->SetStickSensitivity(NewValue);
	}
}

void USKKBSettingsPanelWidget::HandleMasterVolumeChanged(int32 NewValue)
{
	if (USKKBAudioSettings* Audio = GetAudioSettings())
	{
		Audio->SetMasterVolume(NewValue);
	}
}

void USKKBSettingsPanelWidget::HandleBgmVolumeChanged(int32 NewValue)
{
	if (USKKBAudioSettings* Audio = GetAudioSettings())
	{
		Audio->SetBgmVolume(NewValue);
	}
}

void USKKBSettingsPanelWidget::HandleSfxVolumeChanged(int32 NewValue)
{
	if (USKKBAudioSettings* Audio = GetAudioSettings())
	{
		Audio->SetSfxVolume(NewValue);
	}
}

FReply USKKBSettingsPanelWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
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
	if (!InKeyEvent.IsRepeat())
	{
		if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Q)
		{
			MoveToTab(-1);
			return FReply::Handled();
		}
		if (Key == EKeys::Gamepad_RightShoulder || Key == EKeys::E)
		{
			MoveToTab(1);
			return FReply::Handled();
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply USKKBSettingsPanelWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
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
