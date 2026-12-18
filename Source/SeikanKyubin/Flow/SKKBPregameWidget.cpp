#include "Flow/SKKBPregameWidget.h"

#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Input/FlightInputSettings.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Components/SKKBRankingBadgeWidget.h"
#include "UI/Components/SKKBSettingRowWidget.h"

UWidget* USKKBPregameWidget::GetFlowDefaultFocus_Implementation()
{
	return Btn_Start->GetHit();
}

void USKKBPregameWidget::SetFlowReveal_Implementation(float Progress, bool bInteractive)
{
	const bool bStartsToShow = GetFlowReveal() <= 0.f && Progress > 0.f;
	Super::SetFlowReveal_Implementation(Progress, bInteractive);
	if (bStartsToShow)
	{
		ShowSavedSettings();
	}
}

TArray<UWidget*> USKKBPregameWidget::GetRevealContents() const
{
	return { LeftContent, RightContent, Buttons };
}

UFlightInputSettings* USKKBPregameWidget::GetInputSettings() const
{
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	return Player ? Player->GetSubsystem<UFlightInputSettings>() : nullptr;
}

USKKBRoundTimeSettings* USKKBPregameWidget::GetRoundTimeSettings() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<USKKBRoundTimeSettings>() : nullptr;
}

void USKKBPregameWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UButton* StartHit = Btn_Start->GetHit();
	UButton* BackHit = Btn_Back->GetHit();
	UButton* RoundTimeHit = Row_RoundTime->GetHit();
	UButton* InvertHit = Row_InvertY->GetHit();
	StartHit->SetNavigationRuleExplicit(EUINavigation::Up, InvertHit);
	StartHit->SetNavigationRuleExplicit(EUINavigation::Down, BackHit);
	StartHit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	StartHit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	BackHit->SetNavigationRuleExplicit(EUINavigation::Up, StartHit);
	BackHit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	BackHit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	InvertHit->SetNavigationRuleExplicit(EUINavigation::Down, StartHit);
	InvertHit->SetNavigationRuleExplicit(EUINavigation::Up, RoundTimeHit);
	RoundTimeHit->SetNavigationRuleExplicit(EUINavigation::Down, InvertHit);
	RoundTimeHit->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);

	Btn_Start->OnClicked.AddUniqueDynamic(this, &USKKBPregameWidget::HandleStartClicked);
	Btn_Back->OnClicked.AddUniqueDynamic(this, &USKKBPregameWidget::HandleBackClicked);
	Row_RoundTime->OnValueChanged.AddUniqueDynamic(this, &USKKBPregameWidget::HandleRoundTimeChanged);
	Row_InvertY->OnValueChanged.AddUniqueDynamic(this, &USKKBPregameWidget::HandleInvertChanged);
	ShowSavedSettings();
}

void USKKBPregameWidget::HandleStartClicked()
{
	GoToFlowView(ActionView);
}

void USKKBPregameWidget::HandleBackClicked()
{
	GoToFlowView(BackView);
}

void USKKBPregameWidget::HandleRoundTimeChanged(int32 NewIndex)
{
	if (USKKBRoundTimeSettings* RoundTime = GetRoundTimeSettings())
	{
		RoundTime->SetMinutes(USKKBRoundTimeSettings::MinutesForIndex(NewIndex));
		if (HeaderRankingBadge)
		{
			HeaderRankingBadge->ShowDuration(RoundTime->GetDurationS());
		}
	}
}

void USKKBPregameWidget::HandleInvertChanged(int32 NewIndex)
{
	if (UFlightInputSettings* Settings = GetInputSettings())
	{
		Settings->SetInvertPitch(NewIndex == InvertedOptionIndex);
	}
}

void USKKBPregameWidget::ShowSavedSettings()
{
	if (const USKKBRoundTimeSettings* RoundTime = GetRoundTimeSettings())
	{
		Row_RoundTime->SetSelectedIndex(USKKBRoundTimeSettings::IndexForMinutes(RoundTime->GetMinutes()));
		if (HeaderRankingBadge)
		{
			HeaderRankingBadge->ShowDuration(RoundTime->GetDurationS());
		}
	}
	if (const UFlightInputSettings* Settings = GetInputSettings())
	{
		Row_InvertY->SetSelectedIndex(Settings->IsPitchInverted() ? InvertedOptionIndex : NormalOptionIndex);
	}
}
