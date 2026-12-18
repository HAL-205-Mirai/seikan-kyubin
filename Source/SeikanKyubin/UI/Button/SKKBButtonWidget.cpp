#include "UI/Button/SKKBButtonWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Styling/SlateTypes.h"
#include "UI/Box/SKKBBox.h"
#include "ViewFlowTiltBox.h"

ESKKBUIState ResolveUIState(bool bDisabled, bool bFocused, bool bPressed)
{
	if (bDisabled)
	{
		return bFocused ? ESKKBUIState::DisabledFocus : ESKKBUIState::Disabled;
	}
	if (bPressed)
	{
		return ESKKBUIState::Active;
	}
	return bFocused ? ESKKBUIState::Focus : ESKKBUIState::Default;
}

FButtonStyle MakeFlatButtonStyle()
{
	FSlateBrush FlatBrush;
	FlatBrush.DrawAs = ESlateBrushDrawType::NoDrawType;

	FButtonStyle FlatStyle;
	FlatStyle.Normal = FlatBrush;
	FlatStyle.Hovered = FlatBrush;
	FlatStyle.Pressed = FlatBrush;
	FlatStyle.Disabled = FlatBrush;
	FlatStyle.NormalPadding = FMargin(0.f);
	FlatStyle.PressedPadding = FMargin(0.f);
	return FlatStyle;
}

ESKKBElevation FSKKBButtonElevations::Get(ESKKBUIState State) const
{
	switch (State)
	{
	case ESKKBUIState::Focus: return Focus;
	case ESKKBUIState::Active: return Active;
	case ESKKBUIState::Disabled: return Disabled;
	case ESKKBUIState::DisabledFocus: return DisabledFocus;
	default: return Default;
	}
}

void USKKBButtonWidget::SetLabel(FText InLabel)
{
	Label = InLabel;
	PushProps();
}

void USKKBButtonWidget::SetIndexText(FText InIndexText)
{
	IndexText = InIndexText;
	PushProps();
}

void USKKBButtonWidget::SetIcon(UTexture2D* InIcon)
{
	Icon = InIcon;
	PushProps();
}

void USKKBButtonWidget::SetDisabled(bool bInDisabled)
{
	bDisabled = bInDisabled;
	ShowState(false);
}

ESKKBUIState USKKBButtonWidget::GetUIState() const
{
	return ResolveUIState(bDisabled, bFocused, bPressed);
}

void USKKBButtonWidget::AdvanceElevation(float DeltaSeconds)
{
	if (bElevationDone)
	{
		return;
	}
	ElevationElapsedSeconds += DeltaSeconds;
	const float Share = ElevationSeconds > 0.f ? FMath::Clamp(ElevationElapsedSeconds / ElevationSeconds, 0.f, 1.f) : 1.f;
	ShownElevation = FMath::Lerp(ElevationFrom, ElevationTo, ElevationTransition.GetAlpha(USKKBMotionProfile::Get(), Share));
	bElevationDone = Share >= 1.f;
}

UViewFlowTiltBox* USKKBButtonWidget::FindTiltBox() const
{
	const UWidget* Widget = this;
	while (Widget)
	{
		if (const UPanelWidget* Parent = Widget->GetParent())
		{
			if (UViewFlowTiltBox* TiltBox = Cast<UViewFlowTiltBox>(const_cast<UPanelWidget*>(Parent)))
			{
				return TiltBox;
			}
			Widget = Parent;
			continue;
		}
		const UWidgetTree* Tree = Cast<UWidgetTree>(Widget->GetOuter());
		Widget = Tree ? Cast<UUserWidget>(Tree->GetOuter()) : nullptr;
	}
	return nullptr;
}

void USKKBButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Hit->SetStyle(MakeFlatButtonStyle());

	Hit->OnClicked.AddUniqueDynamic(this, &USKKBButtonWidget::HandleHitClicked);
	Hit->OnPressed.AddUniqueDynamic(this, &USKKBButtonWidget::HandleHitPressed);
	Hit->OnReleased.AddUniqueDynamic(this, &USKKBButtonWidget::HandleHitReleased);
}

void USKKBButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	PushProps();
	if (IsDesignTime())
	{
		ShowState(true);
	}
}

void USKKBButtonWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ShowState(true);
}

void USKKBButtonWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AdvanceElevation(InDeltaTime);
	ApplyElevation();
}

void USKKBButtonWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bFocused = true;
	ShowState(false);
	if (InFocusEvent.GetCause() == EFocusCause::Navigation)
	{
		SKKBUISound::Play(this, ESKKBUISound::FocusMove);
	}
}

void USKKBButtonWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bFocused = false;
	ShowState(false);
}

void USKKBButtonWidget::HandleHitClicked()
{
	SKKBUISound::Play(this, ResolveClickSound());
	OnClicked.Broadcast();
}

ESKKBUISound USKKBButtonWidget::ResolveClickSound() const
{
	if (bDisabled)
	{
		return ESKKBUISound::ClickDisabled;
	}
	return OnClicked.IsBound() ? ClickSound : ESKKBUISound::ClickInvalid;
}

void USKKBButtonWidget::HandleHitPressed()
{
	bPressed = true;
	ShowState(false);
}

void USKKBButtonWidget::HandleHitReleased()
{
	bPressed = false;
	ShowState(false);
}

void USKKBButtonWidget::PushProps()
{
	if (Txt_Label)
	{
		Txt_Label->SetText(Label);
	}
	if (Txt_Index)
	{
		Txt_Index->SetText(IndexText);
	}
	if (Img_Icon && Icon)
	{
		Img_Icon->SetBrushFromTexture(Icon);
	}
}

void USKKBButtonWidget::ShowState(bool bSnap)
{
	const ESKKBUIState Target = IsDesignTime() ? PreviewState : GetUIState();
	if (WidgetTree)
	{
		WidgetTree->ForEachWidget([Target, bSnap](UWidget* Widget)
		{
			if (USKKBBox* Box = Cast<USKKBBox>(Widget))
			{
				bSnap ? Box->SnapToState(Target) : Box->SetState(Target);
			}
		});
	}
	StartElevationTowards(Target, bSnap);
}

void USKKBButtonWidget::StartElevationTowards(ESKKBUIState State, bool bSnap)
{
	const float Target = USKKBStyleProfile::GetElevation(Elevation.Get(State));
	if (bSnap)
	{
		ElevationFrom = Target;
		ElevationTo = Target;
		ShownElevation = Target;
		bElevationDone = true;
		return;
	}
	if (Target == ElevationTo)
	{
		return;
	}
	ElevationFrom = ShownElevation;
	ElevationTo = Target;
	ElevationElapsedSeconds = 0.f;
	ElevationSeconds = ElevationTransition.GetSeconds(USKKBMotionProfile::Get());
	bElevationDone = false;
}

void USKKBButtonWidget::ApplyElevation()
{
	if (!bLiftApplied && ShownElevation == 0.f)
	{
		return;
	}
	if (UViewFlowTiltBox* TiltBox = FindTiltBox())
	{
		TiltBox->ApplyLift(this, ShownElevation);
		bLiftApplied = ShownElevation != 0.f;
	}
}
