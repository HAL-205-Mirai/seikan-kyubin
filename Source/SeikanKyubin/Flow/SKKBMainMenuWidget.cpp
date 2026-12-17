#include "Flow/SKKBMainMenuWidget.h"

#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"
#include "Flow/SKKBSettingsPanelWidget.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "ViewFlowTiltBox.h"

namespace
{
	const FName StartFillTarget(TEXT("start"));
	constexpr int32 HomePage = 0;
	constexpr int32 SettingsPage = 1;
}

void USKKBMainMenuWidget::SetFlowFill_Implementation(FName Target, float Progress)
{
	if (Target == StartFillTarget)
	{
		Btn_Start->SetFill(Progress);
	}
}

UWidget* USKKBMainMenuWidget::GetFlowDefaultFocus_Implementation()
{
	return GetShownPage() == SettingsPage ? Panel_Settings->GetInitialFocus() : Btn_Start->GetHit();
}

void USKKBMainMenuWidget::SetFlowReveal_Implementation(float Progress, bool bInteractive)
{
	const bool bStartsToShow = GetFlowReveal() <= 0.f && Progress > 0.f;
	Super::SetFlowReveal_Implementation(Progress, bInteractive);
	if (bStartsToShow)
	{
		ShowPage(HomePage);
	}
}

void USKKBMainMenuWidget::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void USKKBMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UButton* StartHit = Btn_Start->GetHit();
	UButton* SettingHit = Btn_Setting->GetHit();
	UButton* ExitHit = Btn_Exit->GetHit();
	StartHit->SetNavigationRuleExplicit(EUINavigation::Up, ExitHit);
	StartHit->SetNavigationRuleExplicit(EUINavigation::Down, SettingHit);
	SettingHit->SetNavigationRuleExplicit(EUINavigation::Up, StartHit);
	SettingHit->SetNavigationRuleExplicit(EUINavigation::Down, ExitHit);
	ExitHit->SetNavigationRuleExplicit(EUINavigation::Up, SettingHit);
	ExitHit->SetNavigationRuleExplicit(EUINavigation::Down, StartHit);
	for (UButton* Hit : { StartHit, SettingHit, ExitHit })
	{
		Hit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
		Hit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	}

	Btn_Start->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleStartClicked);
	Btn_Setting->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleSettingClicked);
	Btn_Exit->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleExitClicked);
	Panel_Settings->OnBackRequested.AddUObject(this, &USKKBMainMenuWidget::HandleSettingsBack);
}

void USKKBMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TiltBox->ApplyLift(Box_Title, USKKBStyleProfile::GetElevation(TitleElevation));
	AdvancePageFade(InDeltaTime);
}

FReply USKKBMainMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	return IsPageFading() ? FReply::Handled() : Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void USKKBMainMenuWidget::HandleStartClicked()
{
	GoToFlowView(ActionView);
}

void USKKBMainMenuWidget::HandleSettingClicked()
{
	FadeToPage(SettingsPage);
}

void USKKBMainMenuWidget::HandleExitClicked()
{
	QuitGame();
}

void USKKBMainMenuWidget::HandleSettingsBack()
{
	FadeToPage(HomePage);
}

void USKKBMainMenuWidget::FadeToPage(int32 Page)
{
	TargetPage = Page;
	Switcher_Deck->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USKKBMainMenuWidget::AdvancePageFade(float DeltaSeconds)
{
	if (!IsPageFading())
	{
		return;
	}
	const bool bLeaving = TargetPage != GetShownPage();
	const float Seconds = PageFade.GetSeconds(USKKBMotionProfile::Get());
	const float Target = bLeaving ? 0.f : 1.f;
	SetPageShare(Seconds > 0.f ? FMath::FInterpConstantTo(PageShare, Target, DeltaSeconds, 1.f / Seconds) : Target);
	if (!bLeaving)
	{
		if (PageShare >= 1.f)
		{
			Switcher_Deck->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		return;
	}
	if (PageShare > 0.f)
	{
		return;
	}
	Switcher_Title->SetActiveWidgetIndex(TargetPage);
	Switcher_Deck->SetActiveWidgetIndex(TargetPage);
	if (TargetPage == SettingsPage)
	{
		Panel_Settings->OnOpened();
		FocusFlowWidget(Panel_Settings->GetInitialFocus());
	}
	else
	{
		FocusFlowWidget(Btn_Setting->GetHit());
	}
}

void USKKBMainMenuWidget::ShowPage(int32 Page)
{
	TargetPage = Page;
	Switcher_Title->SetActiveWidgetIndex(Page);
	Switcher_Deck->SetActiveWidgetIndex(Page);
	Switcher_Deck->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetPageShare(1.f);
}

void USKKBMainMenuWidget::SetPageShare(float Share)
{
	PageShare = Share;
	const float Opacity = PageFade.GetAlpha(USKKBMotionProfile::Get(), PageShare);
	Switcher_Title->SetRenderOpacity(Opacity);
	Switcher_Deck->SetRenderOpacity(Opacity);
}

int32 USKKBMainMenuWidget::GetShownPage() const
{
	return Switcher_Deck->GetActiveWidgetIndex();
}
