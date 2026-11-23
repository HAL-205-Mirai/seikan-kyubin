#include "ViewFlowRevealPanel.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

void UViewFlowRevealPanel::SetFlowReveal(const float Progress, const bool bInteractive)
{
	const bool bWasInteractive = bFlowInteractive;
	FlowReveal = Progress;
	bFlowInteractive = bInteractive;

	SetRenderOpacity(Progress);
	if (Progress <= 0.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		SetVisibility(bInteractive ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
	}

	if (bInteractive && !bWasInteractive)
	{
		FocusDefaultWidget();
	}
	else if (!bInteractive && bWasInteractive && HasFlowFocus())
	{
		UWidgetBlueprintLibrary::SetFocusToGameViewport();
	}
}

void UViewFlowRevealPanel::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// The pause menu's close sets input mode GameOnly, which moves focus to the viewport; without a mouse the panel could not be used again. Paused: leave focus to the pause menu.
	if (bFlowInteractive && !UGameplayStatics::IsGamePaused(this) && !HasFlowFocus())
	{
		FocusDefaultWidget();
	}
}

bool UViewFlowRevealPanel::HasFlowFocus() const
{
	APlayerController* Player = GetOwningPlayer();
	return Player && FSlateApplication::IsInitialized() && (HasUserFocus(Player) || HasUserFocusedDescendants(Player));
}

void UViewFlowRevealPanel::FocusDefaultWidget() const
{
	APlayerController* Player = GetOwningPlayer();
	UWidget* DefaultFocus = GetFlowDefaultFocus();
	if (Player && DefaultFocus && FSlateApplication::IsInitialized())
	{
		DefaultFocus->SetUserFocus(Player);
	}
}
