#include "Flow/SKKBMainMenuWidget.h"

#include "Components/Button.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "ViewFlowLibrary.h"
#include "ViewFlowTiltBox.h"

namespace
{
	const FName StartFillTarget(TEXT("start"));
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
	return Btn_Start->GetHit();
}

void USKKBMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Btn_Start->GetHit()->SetNavigationRuleExplicit(EUINavigation::Down, Btn_Tutorial->GetHit());
	Btn_Start->OnClicked.AddUniqueDynamic(this, &USKKBMainMenuWidget::HandleStartClicked);
}

void USKKBMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TiltBox->ApplyLift(Box_Title, USKKBStyleProfile::GetElevation(TitleElevation));
}

void USKKBMainMenuWidget::HandleStartClicked()
{
	UViewFlowLibrary::GoToView(this, ActionView);
}
