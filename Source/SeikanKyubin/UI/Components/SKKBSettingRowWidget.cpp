#include "UI/Components/SKKBSettingRowWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/SKKBRankingBadgeWidget.h"
#include "UI/Components/SKKBSettingOptionWidget.h"
#include "UI/Sound/SKKBUISoundProfile.h"

void USKKBSettingRowWidget::ShowRankingBadge(float DurationSeconds)
{
	if (RankingBadge)
	{
		RankingBadge->ShowDuration(DurationSeconds);
	}
}

void USKKBSettingRowWidget::SetSelectedIndex(int32 NewIndex)
{
	SelectedIndex = FMath::Clamp(NewIndex, 0, FMath::Max(Options.Num() - 1, 0));
	HighlightedIndex = SelectedIndex;
	ShowOptionStates();
}

UWidget* USKKBSettingRowWidget::EnterAt(int32 Index)
{
	EntryIndex = FMath::Clamp(Index, 0, FMath::Max(Options.Num() - 1, 0));
	return Hit;
}

void USKKBSettingRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Hit->SetStyle(MakeFlatButtonStyle());
	Hit->OnPressed.AddUniqueDynamic(this, &USKKBSettingRowWidget::HandleHitPressed);
	Hit->OnReleased.AddUniqueDynamic(this, &USKKBSettingRowWidget::HandleHitReleased);
	Hit->OnClicked.AddUniqueDynamic(this, &USKKBSettingRowWidget::HandleHitClicked);

	FCustomWidgetNavigationDelegate Left;
	Left.BindDynamic(this, &USKKBSettingRowWidget::HandleNavigateLeft);
	Hit->SetNavigationRuleCustom(EUINavigation::Left, Left);

	FCustomWidgetNavigationDelegate Right;
	Right.BindDynamic(this, &USKKBSettingRowWidget::HandleNavigateRight);
	Hit->SetNavigationRuleCustom(EUINavigation::Right, Right);
}

void USKKBSettingRowWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	Txt_Caption->SetText(Caption);
	RebuildOptions();
}

void USKKBSettingRowWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ShowOptionStates();
}

void USKKBSettingRowWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bFocused = true;
	if (EntryIndex || !bHovered)
	{
		HighlightedIndex = EntryIndex.Get(SelectedIndex);
	}
	EntryIndex.Reset();
	ShowOptionStates();
	if (InFocusEvent.GetCause() == EFocusCause::Navigation)
	{
		SKKBUISound::Play(this, ESKKBUISound::FocusMove);
	}
}

void USKKBSettingRowWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bFocused = false;
	ShowOptionStates();
}

UWidget* USKKBSettingRowWidget::HandleNavigateLeft(EUINavigation Direction)
{
	MoveHighlight(-1);
	return Hit;
}

UWidget* USKKBSettingRowWidget::HandleNavigateRight(EUINavigation Direction)
{
	MoveHighlight(1);
	return Hit;
}

void USKKBSettingRowWidget::MoveHighlight(int32 Step)
{
	if (Hit->IsPressed() || !OptionWidgets.IsValidIndex(HighlightedIndex + Step))
	{
		return;
	}
	HighlightedIndex += Step;
	ShowOptionStates();
	SKKBUISound::Play(this, ESKKBUISound::FocusMove);
}

void USKKBSettingRowWidget::HandleHitPressed()
{
	if (OptionWidgets.IsValidIndex(HighlightedIndex))
	{
		OptionWidgets[HighlightedIndex]->PlayPressed();
	}
}

void USKKBSettingRowWidget::HandleHitReleased()
{
	for (USKKBSettingOptionWidget* Option : OptionWidgets)
	{
		Option->CancelPress();
	}
}

void USKKBSettingRowWidget::HandleHitClicked()
{
	SelectByPlayer(HighlightedIndex);
}

void USKKBSettingRowWidget::HandleOptionClicked(int32 Index)
{
	SelectByPlayer(Index);
}

void USKKBSettingRowWidget::HandleOptionHoverChanged(bool bInHovered, int32 Index)
{
	if (bInHovered)
	{
		bHovered = true;
		HighlightedIndex = Index;
	}
	else if (HighlightedIndex == Index)
	{
		bHovered = false;
	}
	ShowOptionStates();
}

void USKKBSettingRowWidget::SelectByPlayer(int32 Index)
{
	if (!OptionWidgets.IsValidIndex(Index))
	{
		return;
	}
	const bool bChanged = Index != SelectedIndex;
	SelectedIndex = Index;
	HighlightedIndex = Index;
	ShowOptionStates();
	OptionWidgets[Index]->PlayReleased();
	if (!bChanged || bConfirmOnChange)
	{
		SKKBUISound::Play(this, ESKKBUISound::Confirm);
	}
	if (bChanged)
	{
		OnValueChanged.Broadcast(Index);
	}
}

void USKKBSettingRowWidget::RebuildOptions()
{
	Box_Options->ClearChildren();
	OptionWidgets.Reset();
	bHovered = false;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		USKKBSettingOptionWidget* Option = WidgetTree->ConstructWidget<USKKBSettingOptionWidget>(OptionClass);
		if (!Option)
		{
			break;
		}
		Option->SetLabel(Options[Index]);
		Option->OnClicked.BindUObject(this, &USKKBSettingRowWidget::HandleOptionClicked, Index);
		Option->OnHoverChanged.BindUObject(this, &USKKBSettingRowWidget::HandleOptionHoverChanged, Index);
		UHorizontalBoxSlot* OptionSlot = Box_Options->AddChildToHorizontalBox(Option);
		OptionSlot->SetPadding(FMargin(Index > 0 ? OptionGap : 0.f, 0.f, 0.f, 0.f));
		OptionWidgets.Add(Option);
	}
	SelectedIndex = FMath::Clamp(SelectedIndex, 0, FMath::Max(Options.Num() - 1, 0));
	HighlightedIndex = SelectedIndex;
	ShowOptionStates();
}

void USKKBSettingRowWidget::ShowOptionStates()
{
	for (int32 Index = 0; Index < OptionWidgets.Num(); ++Index)
	{
		OptionWidgets[Index]->SetSelected(Index == SelectedIndex);
		OptionWidgets[Index]->SetOutlined(Index == HighlightedIndex && (bFocused || bHovered));
	}
}
