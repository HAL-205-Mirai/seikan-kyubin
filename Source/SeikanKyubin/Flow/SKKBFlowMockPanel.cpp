#include "Flow/SKKBFlowMockPanel.h"

#include "Components/Button.h"
#include "Blueprint/WidgetTree.h"
#include "Flow/SKKBFlowButton.h"
#include "ViewFlowLibrary.h"
#include "ViewFlowTiltBox.h"

namespace
{
	// The prototype's `.tilt > header { translateZ(1cqw) }` on the 1920x1080 stage.
	constexpr float HeaderPlateLift = 19.2f;
}

void USKKBFlowMockPanel::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (ActionButton)
	{
		ActionButton->OnClicked.AddDynamic(this, &USKKBFlowMockPanel::HandleActionClicked);
	}
}

void USKKBFlowMockPanel::SetFlowReveal(const float Progress, const bool bInteractive)
{
	Super::SetFlowReveal(Progress, bInteractive);

	UWidget* TiltContent = TiltBox ? TiltBox->GetContent() : nullptr;
	if (TiltContent)
	{
		// A retainer applies the inherited opacity twice (render target and quad tint), so the fade goes inside it.
		SetRenderOpacity(1.f);
		TiltContent->SetRenderOpacity(GetFlowReveal());
	}
}

void USKKBFlowMockPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (TiltBox)
	{
		TiltBox->SetParallax(UViewFlowLibrary::GetParallax(this));
		TiltBox->RefreshTilt();
		TiltBox->ApplyLift(HeaderPlate, HeaderPlateLift);
	}

	WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (USKKBFlowButton* Button = Cast<USKKBFlowButton>(Widget))
		{
			const FSKKBFlowButtonLook& Look = Button->RefreshLook(Button->HasUserFocus(GetOwningPlayer()));
			if (TiltBox)
			{
				TiltBox->ApplyLift(Button, Look.Lift);
			}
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
