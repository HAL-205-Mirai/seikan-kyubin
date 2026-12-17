#include "Flow/SKKBPregameWidget.h"

#include "Components/Button.h"
#include "Engine/LocalPlayer.h"
#include "Flight/Input/FlightInputSettings.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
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
		ShowSavedInversion();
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

void USKKBPregameWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UButton* StartHit = Btn_Start->GetHit();
	UButton* BackHit = Btn_Back->GetHit();
	UButton* RowHit = Row_InvertY->GetHit();
	StartHit->SetNavigationRuleExplicit(EUINavigation::Up, RowHit);
	StartHit->SetNavigationRuleExplicit(EUINavigation::Down, BackHit);
	StartHit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	StartHit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	BackHit->SetNavigationRuleExplicit(EUINavigation::Up, StartHit);
	BackHit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	BackHit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	RowHit->SetNavigationRuleExplicit(EUINavigation::Down, StartHit);
	RowHit->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);

	Btn_Start->OnClicked.AddUniqueDynamic(this, &USKKBPregameWidget::HandleStartClicked);
	Btn_Back->OnClicked.AddUniqueDynamic(this, &USKKBPregameWidget::HandleBackClicked);
	Row_InvertY->OnValueChanged.AddUniqueDynamic(this, &USKKBPregameWidget::HandleInvertChanged);
	ShowSavedInversion();
}

void USKKBPregameWidget::HandleStartClicked()
{
	GoToFlowView(ActionView);
}

void USKKBPregameWidget::HandleBackClicked()
{
	GoToFlowView(BackView);
}

void USKKBPregameWidget::HandleInvertChanged(int32 NewIndex)
{
	if (UFlightInputSettings* Settings = GetInputSettings())
	{
		Settings->SetInvertPitch(NewIndex == InvertedOptionIndex);
	}
}

void USKKBPregameWidget::ShowSavedInversion()
{
	if (const UFlightInputSettings* Settings = GetInputSettings())
	{
		Row_InvertY->SetSelectedIndex(Settings->IsPitchInverted() ? InvertedOptionIndex : NormalOptionIndex);
	}
}
