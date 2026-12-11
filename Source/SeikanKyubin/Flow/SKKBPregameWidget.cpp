#include "Flow/SKKBPregameWidget.h"

#include "Components/Button.h"
#include "UI/Button/SKKBHeroButtonWidget.h"

UWidget* USKKBPregameWidget::GetFlowDefaultFocus_Implementation()
{
	return Btn_Start->GetHit();
}

TArray<UWidget*> USKKBPregameWidget::GetRevealContents() const
{
	return { Content };
}

void USKKBPregameWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Btn_Start->GetHit()->SetNavigationRuleExplicit(EUINavigation::Down, Btn_Back->GetHit());
	Btn_Back->GetHit()->SetNavigationRuleExplicit(EUINavigation::Up, Btn_Start->GetHit());
	Btn_Start->OnClicked.AddUniqueDynamic(this, &USKKBPregameWidget::HandleStartClicked);
	Btn_Back->OnClicked.AddUniqueDynamic(this, &USKKBPregameWidget::HandleBackClicked);
}

void USKKBPregameWidget::HandleStartClicked()
{
	GoToFlowView(ActionView);
}

void USKKBPregameWidget::HandleBackClicked()
{
	GoToFlowView(BackView);
}
