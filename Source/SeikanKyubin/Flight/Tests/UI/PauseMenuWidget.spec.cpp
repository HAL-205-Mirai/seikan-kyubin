#include "Misc/AutomationTest.h"
#include "Flight/UI/PauseMenuWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPauseMenuWidgetSpec, "FCS.Flight.UI.PauseMenuWidget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FPauseMenuWidgetSpec)

void FPauseMenuWidgetSpec::Define()
{
	It("is safe before it is built and without a ship", [this]()
	{
		UPauseMenuWidget* Menu = NewObject<UPauseMenuWidget>();
		Menu->Refresh();
		TestNull(TEXT("nothing to focus yet"), Menu->GetInitialFocus());
		TestTrue(TEXT("nothing focused"), Menu->GetFocusedLabel().IsEmpty());
		TestTrue(TEXT("navigating without a player is a no-op"), Menu->NavigateFocus(EUINavigation::Down).IsEmpty());
		TestTrue(TEXT("no key table yet"), Menu->GetTableText().IsEmpty());
		TestFalse(TEXT("nothing clipped yet"), Menu->IsKeyTableClipped());
	});
}

#endif
