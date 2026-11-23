#include "Flow/SKKBFlowMockPanel.h"

#include "Components/Button.h"
#include "Blueprint/WidgetTree.h"
#include "ViewFlowLibrary.h"

namespace
{
	const FLinearColor FocusedButtonColor(1.f, 0.6f, 0.1f);
}

void USKKBFlowMockPanel::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (ActionButton)
	{
		ActionButton->OnClicked.AddDynamic(this, &USKKBFlowMockPanel::HandleActionClicked);
	}
}

void USKKBFlowMockPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// ponytail: UMG buttons have no focused style; the real panels style focus themselves.
	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (UButton* Button = Cast<UButton>(Widget))
		{
			Button->SetBackgroundColor(Button->HasUserFocus(GetOwningPlayer()) ? FocusedButtonColor : FLinearColor::White);
		}
	});
}

UWidget* USKKBFlowMockPanel::GetFlowDefaultFocus() const
{
	return ActionButton;
}

void USKKBFlowMockPanel::HandleActionClicked()
{
	UViewFlowLibrary::GoToView(this, ActionView);
}
