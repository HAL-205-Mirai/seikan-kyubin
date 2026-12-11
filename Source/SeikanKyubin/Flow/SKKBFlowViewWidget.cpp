#include "Flow/SKKBFlowViewWidget.h"

#include "UI/Sound/SKKBUISoundProfile.h"
#include "ViewFlowLibrary.h"

namespace
{
	constexpr float RevealEaseExponent = 3.f;
}

void USKKBFlowViewWidget::SetFlowReveal_Implementation(float Progress, bool bInteractive)
{
	const float PreviousProgress = GetFlowReveal();
	Super::SetFlowReveal_Implementation(Progress, bInteractive);
	SetRenderOpacity(1.f);
	const float Eased = EaseRevealOpacity(Progress, PreviousProgress);
	for (UWidget* Content : GetRevealContents())
	{
		if (Content)
		{
			Content->SetRenderOpacity(Eased);
		}
	}
}

bool USKKBFlowViewWidget::GoToFlowView(FName View)
{
	const bool bStarted = UViewFlowLibrary::GoToView(this, View);
	if (bStarted)
	{
		SKKBUISound::Play(this, ESKKBUISound::ViewTransition);
	}
	return bStarted;
}

// A turn mid-transition rescales the new curve to start at the opacity shown now, so the fade never jumps.
float USKKBFlowViewWidget::EaseRevealOpacity(float Progress, float PreviousProgress)
{
	const bool bFalling = Progress < PreviousProgress || (Progress == PreviousProgress && bRevealFalling);
	if (bFalling != bRevealFalling)
	{
		bRevealFalling = bFalling;
		RevealTurnProgress = PreviousProgress;
		RevealTurnOpacity = RevealOpacity;
	}

	if (bRevealFalling)
	{
		RevealOpacity = RevealTurnProgress > 0.f
			? RevealTurnOpacity * FMath::InterpEaseIn(0.f, 1.f, Progress / RevealTurnProgress, RevealEaseExponent)
			: 0.f;
	}
	else
	{
		RevealOpacity = RevealTurnProgress < 1.f
			? FMath::Lerp(RevealTurnOpacity, 1.f, FMath::InterpEaseOut(0.f, 1.f, (Progress - RevealTurnProgress) / (1.f - RevealTurnProgress), RevealEaseExponent))
			: 1.f;
	}
	return RevealOpacity;
}
