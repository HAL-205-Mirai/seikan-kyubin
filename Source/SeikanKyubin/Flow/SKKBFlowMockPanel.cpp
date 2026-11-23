#include "Flow/SKKBFlowMockPanel.h"

#include "Components/Button.h"
#include "Blueprint/WidgetTree.h"
#include "Flow/SKKBFlowButton.h"
#include "ViewFlowLibrary.h"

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

	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (USKKBFlowButton* Button = Cast<USKKBFlowButton>(Widget))
		{
			Button->RefreshLook(Button->HasUserFocus(GetOwningPlayer()));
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
