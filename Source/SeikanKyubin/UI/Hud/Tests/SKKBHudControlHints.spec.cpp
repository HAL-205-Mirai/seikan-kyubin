#include "Misc/AutomationTest.h"

#include "Components/PanelWidget.h"
#include "UI/Hud/Tests/SKKBHudControlHintsWidgetTestDouble.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudControlHintsSpec, "SKKB.Hud.ControlHints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBHudControlHintsSpec)

void FSKKBHudControlHintsSpec::Define()
{
	It("sets the opacity of the rows and leaves the widget itself at full opacity", [this]()
	{
		USKKBHudControlHintsWidgetTestDouble* Hints = NewObject<USKKBHudControlHintsWidgetTestDouble>(GetTransientPackage());
		Hints->Assemble();

		Hints->SetReveal(0.25f);
		TestEqual(TEXT("rows"), Hints->GetRows()->GetRenderOpacity(), 0.25f);
		TestEqual(TEXT("widget"), Hints->GetRenderOpacity(), 1.f);

		Hints->SetReveal(1.f);
		TestEqual(TEXT("rows back"), Hints->GetRows()->GetRenderOpacity(), 1.f);
	});

	It("ignores a reveal when the rows are not bound", [this]()
	{
		USKKBHudControlHintsWidgetTestDouble* Hints = NewObject<USKKBHudControlHintsWidgetTestDouble>(GetTransientPackage());
		Hints->SetReveal(0.5f);
		TestEqual(TEXT("widget"), Hints->GetRenderOpacity(), 1.f);
	});
}

#endif
