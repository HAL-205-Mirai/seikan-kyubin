#include "Flow/SKKBResultWidget.h"

#include "Components/Button.h"
#include "Flow/SKKBResultCardWidget.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "ViewFlowLibrary.h"

void USKKBResultWidget::SetFlowReveal_Implementation(float Progress, bool bInteractive)
{
	const bool bRevealStarts = GetFlowReveal() <= 0.f && Progress > 0.f;
	Super::SetFlowReveal_Implementation(Progress, bInteractive);
	if (bRevealStarts && Card)
	{
		Card->StampTime();
		if (const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
		{
			Card->StampScore(Ship->GetScoreComponent()->GetSnapshot().TotalScore);
		}
	}
}

UWidget* USKKBResultWidget::GetFlowDefaultFocus_Implementation()
{
	return Btn_Action->GetHit();
}

TArray<UWidget*> USKKBResultWidget::GetRevealContents() const
{
	return { HeaderContent, StickerContent, ActionContent, CardContent };
}

void USKKBResultWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Btn_Action->OnClicked.AddUniqueDynamic(this, &USKKBResultWidget::HandleActionClicked);
}

void USKKBResultWidget::HandleActionClicked()
{
	UViewFlowLibrary::GoToView(this, ActionView);
}
