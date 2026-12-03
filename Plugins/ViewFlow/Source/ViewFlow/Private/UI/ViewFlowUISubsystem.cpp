#include "UI/ViewFlowUISubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "UI/ViewFlowRevealPanel.h"
#include "UI/ViewFlowStageWidget.h"
#include "ViewFlowDirector.h"
#include "ViewFlowInterfaces.h"
#include "ViewFlowLog.h"
#include "ViewFlowMath.h"
#include "ViewFlowSettings.h"

/** Passes each key press to the subsystem and consumes the gamepad key that restored a panel's focus. */
class FViewFlowGamepadFocusProcessor : public IInputProcessor
{
public:
	explicit FViewFlowGamepadFocusProcessor(UViewFlowUISubsystem& InOwner) : Owner(&InOwner) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		// Slate reads the focus path after the pre-processors: a key that restored the focus must not also press the new focus.
		UViewFlowUISubsystem* Subsystem = Owner.Get();
		return Subsystem && Subsystem->HandleKeyDown(InKeyEvent.GetKey());
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("ViewFlowGamepadFocus"); }

private:
	TWeakObjectPtr<UViewFlowUISubsystem> Owner;
};

void UViewFlowUISubsystem::AttachDirector(AViewFlowDirector& InDirector)
{
	Director = &InDirector;
	InDirector.OnFrameApplied.AddUObject(this, &UViewFlowUISubsystem::UpdatePanels);
	InDirector.OnEndPlay.AddDynamic(this, &UViewFlowUISubsystem::HandleDirectorEndPlay);
}

UViewFlowStageWidget* UViewFlowUISubsystem::GetOrCreateStage()
{
	if (!Stage && !bStageClassMissing)
	{
		Stage = CreateStage();
		if (Stage && FSlateApplication::IsInitialized())
		{
			GamepadFocusProcessor = MakeShared<FViewFlowGamepadFocusProcessor>(*this);
			FSlateApplication::Get().RegisterInputPreProcessor(GamepadFocusProcessor);
		}
	}
	return Stage;
}

bool UViewFlowUISubsystem::HandleKeyDown(const FKey& Key)
{
	if (!Key.IsGamepadKey())
	{
		return false;
	}
	bool bRestoredFocus = false;
	for (const TPair<TSubclassOf<UUserWidget>, TObjectPtr<UUserWidget>>& Entry : Panels)
	{
		if (UViewFlowRevealPanel* Panel = Cast<UViewFlowRevealPanel>(Entry.Value))
		{
			bRestoredFocus |= Panel->RestoreFocus();
		}
	}
	return bRestoredFocus;
}

UUserWidget* UViewFlowUISubsystem::ShowPanel(const TSubclassOf<UUserWidget> PanelClass, const EViewFlowStageLayer Layer)
{
	if (const TObjectPtr<UUserWidget>* Existing = Panels.Find(PanelClass))
	{
		return *Existing;
	}
	UViewFlowStageWidget* StageWidget = GetOrCreateStage();
	if (!StageWidget)
	{
		return nullptr;
	}
	UUserWidget* Panel = StageWidget->AddPanel(PanelClass, Layer);
	if (Panel)
	{
		Panels.Add(PanelClass, Panel);
	}
	return Panel;
}

UUserWidget* UViewFlowUISubsystem::FindPanel(const TSubclassOf<UUserWidget> PanelClass) const
{
	const TObjectPtr<UUserWidget>* Found = Panels.Find(PanelClass);
	return Found ? Found->Get() : nullptr;
}

void UViewFlowUISubsystem::Deinitialize()
{
	RemoveStageAndPanels();
	Super::Deinitialize();
}

UViewFlowStageWidget* UViewFlowUISubsystem::CreateStage()
{
	const UViewFlowSettings* Settings = GetDefault<UViewFlowSettings>();
	const TSubclassOf<UViewFlowStageWidget> StageClass = Settings->StageClass.LoadSynchronous();
	if (!StageClass)
	{
		UE_LOG(LogViewFlow, Error, TEXT("The stage class '%s' in Project Settings > View Flow does not load."), *Settings->StageClass.ToString());
		bStageClassMissing = true;
		return nullptr;
	}
	APlayerController* Controller = GetLocalPlayer()->GetPlayerController(GetWorld());
	if (!Controller)
	{
		return nullptr;
	}
	UViewFlowStageWidget* NewStage = CreateWidget<UViewFlowStageWidget>(Controller, StageClass);
	NewStage->AddToPlayerScreen(Settings->ViewportZOrder);
	return NewStage;
}

void UViewFlowUISubsystem::HandleDirectorEndPlay(AActor* DirectorActor, const EEndPlayReason::Type EndPlayReason)
{
	if (AViewFlowDirector* Ended = Director.Get())
	{
		Ended->OnFrameApplied.RemoveAll(this);
	}
	Director.Reset();
	RemoveStageAndPanels();
}

struct UViewFlowUISubsystem::FPanelFrame
{
	const FViewFlowView* Current = nullptr;
	const FViewFlowView* From = nullptr;
	const FViewFlowView* To = nullptr;
	const FViewFlowResolvedTransition* Transition = nullptr;
	float ElapsedSec = 0.f;
	/** The ends of the transition have different covers: the iris reveals and hides the panels. */
	bool bCoverChanges = false;
	/** How far the panel of the start view shows, and the panel of the end view. */
	float FromReveal = 1.f;
	float ToReveal = 0.f;

	FPanelFrame(const AViewFlowDirector& Flowing)
	{
		const UViewFlowAsset& Flow = *Flowing.Flow;
		Current = Flow.FindView(Flowing.GetCurrentView());
		Transition = Flowing.GetActiveTransition();
		if (!Transition)
		{
			return;
		}
		From = Flow.FindView(Transition->From);
		To = Flow.FindView(Transition->To);
		ElapsedSec = Flowing.GetTransitionElapsedSec();

		bCoverChanges = From && To && !FMath::IsNearlyEqual(From->Cover, To->Cover);
		if (bCoverChanges)
		{
			FromReveal = 1.f;
			ToReveal = 1.f;
			return;
		}

		const FViewFlowPanelCue* ToCue = Transition->FindRevealCue(EViewFlowCueSide::ToPanel);
		ToReveal = ToCue
			? CueReveal(*ToCue)
			: ViewFlowMath::FractionWindowProgress(ElapsedSec, Transition->DurationSec, Flow.Defaults.PanelInWindow);
		const FViewFlowPanelCue* FromCue = Transition->FindRevealCue(EViewFlowCueSide::FromPanel);
		FromReveal = FromCue
			? CueReveal(*FromCue)
			: 1.f - ViewFlowMath::FractionWindowProgress(ElapsedSec, Transition->DurationSec, Flow.Defaults.PanelOutWindow);
	}

	static TSubclassOf<UUserWidget> ClassOf(const FViewFlowView* View, const bool bExisting)
	{
		return View ? (bExisting ? View->ExistingWidget : View->Panel).LoadSynchronous() : nullptr;
	}

	float CueReveal(const FViewFlowPanelCue& Cue) const
	{
		const float Progress = ViewFlowMath::WindowProgress(ElapsedSec, Cue.StartSec, Cue.DurationSec);
		return Cue.Type == EViewFlowCueType::RevealIn ? Progress : 1.f - Progress;
	}

	float RevealOf(const TSubclassOf<UUserWidget> WidgetClass, const bool bExisting) const
	{
		if (!Transition)
		{
			return IsCurrent(WidgetClass, bExisting) ? 1.f : 0.f;
		}
		const bool bOnFrom = WidgetClass == ClassOf(From, bExisting);
		const bool bOnTo = WidgetClass == ClassOf(To, bExisting);
		const EViewFlowPanelRole Role = bOnFrom && bOnTo ? EViewFlowPanelRole::Both
			: bOnFrom ? EViewFlowPanelRole::From
			: bOnTo ? EViewFlowPanelRole::To
			: EViewFlowPanelRole::Neither;
		return ViewFlowMath::PanelTransitionReveal(Role, FromReveal, ToReveal);
	}

	bool IsCurrent(const TSubclassOf<UUserWidget> WidgetClass, const bool bExisting) const
	{
		return WidgetClass == ClassOf(Current, bExisting);
	}

	bool IsInteractive(const TSubclassOf<UUserWidget> WidgetClass, const bool bExisting) const
	{
		if (!Transition)
		{
			return IsCurrent(WidgetClass, bExisting);
		}
		return !bCoverChanges && WidgetClass == ClassOf(To, bExisting);
	}
};

namespace
{
	/** An existing widget is in no stage layer, so it takes the layer of each view that names it and shows while one of them shows. */
	bool IsInShownLayer(const UViewFlowAsset& Flow, const TSubclassOf<UUserWidget> WidgetClass, const float Cover)
	{
		return Flow.Views.ContainsByPredicate([&](const FViewFlowView& View)
		{
			return TSubclassOf<UUserWidget>(View.ExistingWidget.LoadSynchronous()) == WidgetClass
				&& ViewFlowMath::IsLayerShownAtCover(ViewFlowMath::PanelLayerForCover(View.Cover), Cover);
		});
	}
}

void UViewFlowUISubsystem::UpdatePanels()
{
	const AViewFlowDirector* Flowing = Director.Get();
	if (!Flowing || !Flowing->Flow)
	{
		return;
	}
	bIrisActive = ViewFlowMath::LayerStateForCover(Flowing->GetFrameState().Cover).bRetainRendering;
	const FPanelFrame Frame(*Flowing);
	DriveWidgets(Frame, *Flowing, false);
	DriveWidgets(Frame, *Flowing, true);
	DriveFill(Frame, *Flowing);

	UpdateLayers(*Flowing);
}

void UViewFlowUISubsystem::UpdateLayers(const AViewFlowDirector& Flowing)
{
	if (!Stage)
	{
		return;
	}
	const FViewFlowFrameState& State = Flowing.GetFrameState();
	const FViewFlowLayerState Layers = ViewFlowMath::LayerStateForCover(State.Cover);
	Stage->SetIrisActive(Layers.bRetainRendering);
	Stage->SetLayersShown(Layers.bMenuShown, Layers.bWorldShown);
}

void UViewFlowUISubsystem::NotifyIrisActive(UUserWidget& Widget)
{
	if (IrisNotifiedWidgets.Contains(&Widget) == bIrisActive)
	{
		return;
	}
	IViewFlowRevealable::Execute_SetFlowIrisActive(&Widget, bIrisActive);
	if (bIrisActive)
	{
		IrisNotifiedWidgets.Add(&Widget);
	}
	else
	{
		IrisNotifiedWidgets.Remove(&Widget);
	}
}

void UViewFlowUISubsystem::DriveWidgets(const FPanelFrame& Frame, const AViewFlowDirector& Flowing, const bool bExisting)
{
	TSet<const UClass*> Driven;
	for (const FViewFlowView& View : Flowing.Flow->Views)
	{
		const TSubclassOf<UUserWidget> WidgetClass = FPanelFrame::ClassOf(&View, bExisting);
		if (!WidgetClass || Driven.Contains(WidgetClass))
		{
			continue;
		}
		Driven.Add(WidgetClass);

		const bool bInHiddenLayer = bExisting && !IsInShownLayer(*Flowing.Flow, WidgetClass, Flowing.GetFrameState().Cover);
		const float Reveal = bInHiddenLayer ? 0.f : Frame.RevealOf(WidgetClass, bExisting);
		UUserWidget* Widget = FindDrivenWidget(WidgetClass, bExisting, Flowing);
		if (!Widget && !bExisting && Reveal > 0.f)
		{
			Widget = ShowPanel(WidgetClass, ViewFlowMath::PanelLayerForCover(View.Cover));
		}
		if (Widget && Widget->Implements<UViewFlowRevealable>())
		{
			IViewFlowRevealable::Execute_SetFlowReveal(Widget, Reveal, !bInHiddenLayer && Frame.IsInteractive(WidgetClass, bExisting));
			NotifyIrisActive(*Widget);
		}
	}
}

void UViewFlowUISubsystem::DriveFill(const FPanelFrame& Frame, const AViewFlowDirector& Flowing)
{
	if (!Frame.Transition)
	{
		for (const TTuple<TWeakObjectPtr<UObject>, FName>& Filled : FilledTargets)
		{
			if (UObject* Widget = Filled.Key.Get())
			{
				IViewFlowRevealable::Execute_SetFlowFill(Widget, Filled.Value, 0.f);
			}
		}
		FilledTargets.Reset();
		return;
	}
	if (Frame.bCoverChanges)
	{
		return;
	}

	for (const FViewFlowPanelCue& Cue : Frame.Transition->PanelCues)
	{
		if (Cue.Type != EViewFlowCueType::Fill)
		{
			continue;
		}
		const FViewFlowView* Side = Cue.Side == EViewFlowCueSide::FromPanel ? Frame.From : Frame.To;
		const float Progress = ViewFlowMath::WindowProgress(Frame.ElapsedSec, Cue.StartSec, Cue.DurationSec);
		for (const bool bExisting : {false, true})
		{
			const TSubclassOf<UUserWidget> WidgetClass = FPanelFrame::ClassOf(Side, bExisting);
			UUserWidget* Widget = WidgetClass ? FindDrivenWidget(WidgetClass, bExisting, Flowing) : nullptr;
			if (Widget && Widget->Implements<UViewFlowRevealable>())
			{
				IViewFlowRevealable::Execute_SetFlowFill(Widget, Cue.Target, Progress);
				FilledTargets.AddUnique(MakeTuple(TWeakObjectPtr<UObject>(Widget), Cue.Target));
			}
		}
	}
}

UUserWidget* UViewFlowUISubsystem::FindDrivenWidget(const TSubclassOf<UUserWidget> WidgetClass, const bool bExisting, const AViewFlowDirector& Flowing)
{
	if (!bExisting)
	{
		return FindPanel(WidgetClass);
	}
	TWeakObjectPtr<UUserWidget>& Cached = ExistingWidgets.FindOrAdd(WidgetClass);
	if (!Cached.IsValid())
	{
		TArray<UUserWidget*> Candidates;
		UWidgetBlueprintLibrary::GetAllWidgetsWithInterface(&Flowing, Candidates, UViewFlowRevealable::StaticClass(), false);
		UUserWidget* const* Match = Candidates.FindByPredicate([WidgetClass](const UUserWidget* Candidate) { return Candidate->IsA(WidgetClass); });
		Cached = Match ? *Match : nullptr;
	}
	return Cached.Get();
}

void UViewFlowUISubsystem::RemoveStageAndPanels()
{
	if (GamepadFocusProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(GamepadFocusProcessor);
	}
	GamepadFocusProcessor.Reset();
	if (Stage)
	{
		for (const TPair<TSubclassOf<UUserWidget>, TObjectPtr<UUserWidget>>& Entry : Panels)
		{
			Stage->RemovePanel(Entry.Value);
		}
		Stage->RemoveFromParent();
	}
	Panels.Empty();
	ExistingWidgets.Empty();
	IrisNotifiedWidgets.Empty();
	FilledTargets.Empty();
	Stage = nullptr;
}
