#include "Flow/SKKBMainMenuWidget.h"
#include "Flow/SKKBCreditPanelWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Flow/SKKBSettingsPanelWidget.h"
#include "GeneralProjectSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Record/SKKBRecordSubsystem.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "ViewFlowTiltBox.h"

namespace
{
	const FName StartFillTarget(TEXT("start"));
	constexpr int32 HomePage = 0;
	constexpr int32 SettingsPage = 1;
	constexpr int32 CreditPage = 2;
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
	switch (GetShownPage())
	{
	case SettingsPage: return Panel_Settings->GetInitialFocus();
	case CreditPage: return Panel_Credit->GetInitialFocus();
	default: return Btn_Start->GetHit();
	}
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
	UButton* CreditHit = Btn_Credit->GetHit();
	UButton* ExitHit = Btn_Exit->GetHit();
	StartHit->SetNavigationRuleExplicit(EUINavigation::Up, ExitHit);
	StartHit->SetNavigationRuleExplicit(EUINavigation::Down, SettingHit);
	SettingHit->SetNavigationRuleExplicit(EUINavigation::Up, StartHit);
	SettingHit->SetNavigationRuleExplicit(EUINavigation::Down, CreditHit);
	CreditHit->SetNavigationRuleExplicit(EUINavigation::Up, SettingHit);
	CreditHit->SetNavigationRuleExplicit(EUINavigation::Down, StartHit);
	CreditHit->SetNavigationRuleExplicit(EUINavigation::Left, ExitHit);
	CreditHit->SetNavigationRuleExplicit(EUINavigation::Right, ExitHit);
	ExitHit->SetNavigationRuleExplicit(EUINavigation::Up, SettingHit);
	ExitHit->SetNavigationRuleExplicit(EUINavigation::Down, StartHit);
	ExitHit->SetNavigationRuleExplicit(EUINavigation::Left, CreditHit);
	ExitHit->SetNavigationRuleExplicit(EUINavigation::Right, CreditHit);
	for (UButton* Hit : { StartHit, SettingHit })
	{
		Hit->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
		Hit->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	}

	Btn_Start->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleStartClicked);
	Btn_Setting->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleSettingClicked);
	Btn_Credit->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleCreditClicked);
	Btn_Exit->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleExitClicked);
	Panel_Settings->OnBackRequested.AddUObject(this, &USKKBMainMenuWidget::HandleSettingsBack);
	Panel_Credit->OnBackRequested.AddUObject(this, &USKKBMainMenuWidget::HandleCreditBack);
	BindRecordSubsystem();
}

void USKKBMainMenuWidget::NativeDestruct()
{
	UnbindRecordSubsystem();
	Super::NativeDestruct();
}

void USKKBMainMenuWidget::UpdateVersionText()
{
	if (!Txt_Version)
	{
		return;
	}
	const FString Version = GetDefault<UGeneralProjectSettings>()->ProjectVersion;
	Txt_Version->SetText(FText::FromString(Version + (IsRecordOnline() ? TEXT("-ON") : TEXT("-OFF"))));
}

USKKBRecordSubsystem* USKKBMainMenuWidget::FindRecordSubsystem() const
{
	const UGameInstance* MenuGameInstance = GetGameInstance();
	return MenuGameInstance ? MenuGameInstance->GetSubsystem<USKKBRecordSubsystem>() : nullptr;
}

bool USKKBMainMenuWidget::IsRecordOnline() const
{
	const USKKBRecordSubsystem* Record = BoundRecord.Get();
	return Record && Record->GetOnlineState() == ESKKBOnlineState::Online;
}

void USKKBMainMenuWidget::BindRecordSubsystem()
{
	UnbindRecordSubsystem();
	if (USKKBRecordSubsystem* Record = FindRecordSubsystem())
	{
		Record->OnOnlineStateChanged.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleOnlineStateChanged);
		BoundRecord = Record;
	}
	UpdateVersionText();
}

void USKKBMainMenuWidget::UnbindRecordSubsystem()
{
	if (USKKBRecordSubsystem* Record = BoundRecord.Get())
	{
		Record->OnOnlineStateChanged.RemoveDynamic(this, &USKKBMainMenuWidget::HandleOnlineStateChanged);
	}
	BoundRecord.Reset();
}

void USKKBMainMenuWidget::HandleOnlineStateChanged(ESKKBOnlineState State)
{
	UpdateVersionText();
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

void USKKBMainMenuWidget::HandleCreditClicked()
{
	FadeToPage(CreditPage);
}

void USKKBMainMenuWidget::HandleExitClicked()
{
	QuitGame();
}

void USKKBMainMenuWidget::HandleSettingsBack()
{
	FadeToPage(HomePage);
}

void USKKBMainMenuWidget::HandleCreditBack()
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
			SKKBUISound::Play(this, ESKKBUISound::PageTransition);
			Switcher_Deck->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		return;
	}
	if (PageShare > 0.f)
	{
		return;
	}
	const int32 PreviousPage = GetShownPage();
	Switcher_Title->SetActiveWidgetIndex(TargetPage);
	Switcher_Deck->SetActiveWidgetIndex(TargetPage);
	if (TargetPage == SettingsPage)
	{
		Panel_Settings->OnOpened();
		FocusFlowWidget(Panel_Settings->GetInitialFocus());
	}
	else if (TargetPage == CreditPage)
	{
		Panel_Credit->OnOpened();
		FocusFlowWidget(Panel_Credit->GetInitialFocus());
	}
	else
	{
		FocusFlowWidget(PreviousPage == CreditPage ? Btn_Credit->GetHit() : Btn_Setting->GetHit());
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
