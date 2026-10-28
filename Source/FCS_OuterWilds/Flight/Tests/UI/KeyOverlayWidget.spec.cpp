#include "Misc/AutomationTest.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Flight/UI/KeyOverlayWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FKeyOverlayWidgetSpec, "FCS.Flight.UI.KeyOverlayWidget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FKeyOverlayWidgetSpec)

void FKeyOverlayWidgetSpec::Define()
{
	It("is safe before it is built and without a player", [this]()
	{
		UKeyOverlayWidget* Overlay = NewObject<UKeyOverlayWidget>();
		Overlay->Refresh();
		TestTrue(TEXT("no text"), Overlay->GetOverlayText().IsEmpty());
		TestFalse(TEXT("not showing"), Overlay->IsShowing());
	});

	It("is created by the player controller", [this]()
	{
		TestTrue(TEXT("overlay class"), GetDefault<AFCSPlayerController>()->GetKeyOverlayClass() == UKeyOverlayWidget::StaticClass());
	});
}

#endif
