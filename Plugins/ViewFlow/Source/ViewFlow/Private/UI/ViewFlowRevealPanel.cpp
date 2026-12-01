#include "UI/ViewFlowRevealPanel.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ViewFlowLibrary.h"
#include "ViewFlowTiltBox.h"
#include "Widgets/SViewport.h"

void UViewFlowRevealPanel::SetFlowReveal_Implementation(const float Progress, const bool bInteractive)
{
	const bool bWasInteractive = bFlowInteractive;
	const bool bNowInteractive = bInteractive && Progress >= InteractiveThreshold;
	FlowReveal = Progress;
	bFlowInteractive = bNowInteractive;

	ScrubRevealAnimation(Progress);
	if (Progress <= 0.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		SetVisibility(bNowInteractive ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
	}

	if (bNowInteractive && !bWasInteractive)
	{
		FocusFlowWidget(IViewFlowRevealable::Execute_GetFlowDefaultFocus(this));
	}
	else if (!bNowInteractive && bWasInteractive && HasFlowFocus())
	{
		UWidgetBlueprintLibrary::SetFocusToGameViewport();
	}
}

UWidget* UViewFlowRevealPanel::GetFlowDefaultFocus_Implementation()
{
	return DefaultFocus;
}

void UViewFlowRevealPanel::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (IsFocusOnGameViewport())
	{
		RestoreFocus();
	}

	RefreshTiltBoxes();
}

int32 UViewFlowRevealPanel::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, const int32 LayerId, const FWidgetStyle& InWidgetStyle, const bool bParentEnabled) const
{
	// The designer does not tick a user widget; without this the tilt preview shows the material's default parameters.
	if (IsDesignTime())
	{
		RefreshTiltBoxes();
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

void UViewFlowRevealPanel::RefreshTiltBoxes() const
{
	if (!WidgetTree)
	{
		return;
	}
	const FVector2D Parallax = UViewFlowLibrary::GetParallax(this);
	WidgetTree->ForEachWidgetAndDescendants([&Parallax](UWidget* Widget)
	{
		if (UViewFlowTiltBox* TiltBox = Cast<UViewFlowTiltBox>(Widget))
		{
			TiltBox->SetParallax(Parallax);
			TiltBox->RefreshTilt();
		}
	});
}

bool UViewFlowRevealPanel::RestoreFocus()
{
	if (!bFlowInteractive || UGameplayStatics::IsGamePaused(this) || HasFlowFocus())
	{
		return false;
	}
	UWidget* Target = LastFocusedWidget.Get();
	if (!Target)
	{
		Target = IViewFlowRevealable::Execute_GetFlowDefaultFocus(this);
	}
	return FocusFlowWidget(Target);
}

/** Searches the tree and the trees of the user widgets in it: a focused button usually belongs to a nested user widget. */
static UWidget* FindWidgetOfSlateWidget(const UWidgetTree& Tree, const TSharedRef<SWidget>& SlateWidget)
{
	UWidget* Found = nullptr;
	Tree.ForEachWidget([&Found, &SlateWidget](UWidget* Widget)
	{
		if (Found)
		{
			return;
		}
		if (Widget->GetCachedWidget() == SlateWidget)
		{
			Found = Widget;
		}
		else if (const UUserWidget* Nested = Cast<UUserWidget>(Widget); Nested && Nested->WidgetTree)
		{
			Found = FindWidgetOfSlateWidget(*Nested->WidgetTree, SlateWidget);
		}
	});
	return Found;
}

void UViewFlowRevealPanel::NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent)
{
	Super::NativeOnFocusChanging(PreviousFocusPath, NewWidgetPath, InFocusEvent);

	const TSharedPtr<SWidget> PanelSlateWidget = GetCachedWidget();
	if (!WidgetTree || !PanelSlateWidget.IsValid() || !NewWidgetPath.ContainsWidget(PanelSlateWidget.Get()))
	{
		return;
	}
	// The path runs from the window down to the focused widget: walk it up until a widget of this panel's tree matches.
	for (int32 Index = NewWidgetPath.Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget> SlateWidget = NewWidgetPath.Widgets[Index].Widget;
		if (SlateWidget == PanelSlateWidget.ToSharedRef())
		{
			return;
		}
		if (UWidget* Found = FindWidgetOfSlateWidget(*WidgetTree, SlateWidget))
		{
			LastFocusedWidget = Found;
			return;
		}
	}
}

bool UViewFlowRevealPanel::HasFlowFocus() const
{
	APlayerController* Player = GetOwningPlayer();
	return Player && FSlateApplication::IsInitialized() && (HasUserFocus(Player) || HasUserFocusedDescendants(Player));
}

bool UViewFlowRevealPanel::IsFocusOnGameViewport() const
{
	const UWorld* World = GetWorld();
	const UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Viewport || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	const TSharedPtr<SWidget> ViewportWidget = Viewport->GetGameViewportWidget();
	return ViewportWidget.IsValid() && FSlateApplication::Get().GetKeyboardFocusedWidget() == ViewportWidget;
}

bool UViewFlowRevealPanel::FocusFlowWidget(UWidget* Widget)
{
	APlayerController* Player = GetOwningPlayer();
	if (!Player || !Widget || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	Widget->SetUserFocus(Player);
	return Widget->HasUserFocus(Player);
}

void UViewFlowRevealPanel::ScrubRevealAnimation(const float Progress)
{
	if (!Reveal)
	{
		return;
	}
	if (!bRevealAnimationStarted)
	{
		PlayAnimation(Reveal);
		PauseAnimation(Reveal);
		bRevealAnimationStarted = true;
	}
	SetAnimationCurrentTime(Reveal, FMath::Clamp(Progress, 0.f, 1.f) * Reveal->GetEndTime());
}
