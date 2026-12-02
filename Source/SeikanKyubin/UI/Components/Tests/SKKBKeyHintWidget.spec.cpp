#include "Misc/AutomationTest.h"

#include "Components/TextBlock.h"
#include "UI/Components/Tests/SKKBKeyHintWidgetTestDouble.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBKeyHintWidgetSpec, "SKKB.KeyHint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBKeyHintWidgetTestDouble* MakeHint()
	{
		USKKBKeyHintWidgetTestDouble* Hint = NewObject<USKKBKeyHintWidgetTestDouble>(GetTransientPackage());
		Hint->Assemble();
		return Hint;
	}
END_DEFINE_SPEC(FSKKBKeyHintWidgetSpec)

void FSKKBKeyHintWidgetSpec::Define()
{
	It("pushes the key text and the hint text into its texts at pre construct", [this]()
	{
		USKKBKeyHintWidgetTestDouble* Hint = MakeHint();
		Hint->KeyText = FText::FromString(TEXT("ENTER"));
		Hint->HintText = FText::FromString(TEXT("CONFIRM"));
		Hint->RunPreConstruct();
		TestEqual(TEXT("key"), Hint->Txt_Key->GetText().ToString(), TEXT("ENTER"));
		TestEqual(TEXT("hint"), Hint->Txt_Hint->GetText().ToString(), TEXT("CONFIRM"));
	});

	It("pushes a text set later at once", [this]()
	{
		USKKBKeyHintWidgetTestDouble* Hint = MakeHint();
		Hint->RunPreConstruct();
		Hint->SetKeyText(FText::FromString(TEXT("ESC")));
		Hint->SetHintText(FText::FromString(TEXT("BACK")));
		TestEqual(TEXT("key"), Hint->Txt_Key->GetText().ToString(), TEXT("ESC"));
		TestEqual(TEXT("hint"), Hint->Txt_Hint->GetText().ToString(), TEXT("BACK"));
		TestEqual(TEXT("key prop"), Hint->KeyText.ToString(), TEXT("ESC"));
	});
}

#endif
