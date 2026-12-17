#include "Misc/AutomationTest.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/Input/Tests/SKKBPadKeyWidgetTestDouble.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBPadKeyWidgetSpec, "SKKB.PadKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBPadKeyWidgetTestDouble* MakeKey(ESKKBPadKey Key, float TravelPx)
	{
		USKKBPadKeyWidgetTestDouble* Widget = NewObject<USKKBPadKeyWidgetTestDouble>(GetTransientPackage());
		Widget->Assemble();
		Widget->Key = Key;
		Widget->TravelPx = TravelPx;
		Widget->RunPreConstruct();
		return Widget;
	}
END_DEFINE_SPEC(FSKKBPadKeyWidgetSpec)

void FSKKBPadKeyWidgetSpec::Define()
{
	It("shows the key's name at pre construct", [this]()
	{
		const TPair<ESKKBPadKey, const TCHAR*> Names[] = {
			{ ESKKBPadKey::LS, TEXT("LS") }, { ESKKBPadKey::RS, TEXT("RS") }, { ESKKBPadKey::RT, TEXT("RT") },
			{ ESKKBPadKey::B, TEXT("B") }, { ESKKBPadKey::A, TEXT("A") },
			{ ESKKBPadKey::LB, TEXT("LB") }, { ESKKBPadKey::RB, TEXT("RB") } };
		for (const TPair<ESKKBPadKey, const TCHAR*>& Entry : Names)
		{
			TestEqual(Entry.Value, MakeKey(Entry.Key, 0.f)->Txt_Key->GetText().ToString(), FString(Entry.Value));
		}
	});

	It("starts with the normal tint and switches to the active tint and back", [this]()
	{
		USKKBPadKeyWidgetTestDouble* Widget = MakeKey(ESKKBPadKey::A, 0.f);
		TestTrue(TEXT("normal fill"), Widget->Img_Frame->GetColorAndOpacity().Equals(Widget->Normal.Fill));
		TestTrue(TEXT("normal text"), Widget->Txt_Key->GetColorAndOpacity().GetSpecifiedColor().Equals(Widget->Normal.Text));

		Widget->ApplyInput(true, FVector2D::ZeroVector);
		TestTrue(TEXT("active fill"), Widget->Img_Frame->GetColorAndOpacity().Equals(Widget->Active.Fill));
		TestTrue(TEXT("active text"), Widget->Txt_Key->GetColorAndOpacity().GetSpecifiedColor().Equals(Widget->Active.Text));

		Widget->ApplyInput(false, FVector2D::ZeroVector);
		TestTrue(TEXT("back to normal"), Widget->Img_Frame->GetColorAndOpacity().Equals(Widget->Normal.Fill));
	});

	It("defaults to the gameplay badge colours in linear space", [this]()
	{
		USKKBPadKeyWidgetTestDouble* Widget = MakeKey(ESKKBPadKey::A, 0.f);
		TestTrue(TEXT("normal"), Widget->Normal.Fill.Equals(FLinearColor::FromSRGBColor(FColor(0x86, 0xa4, 0xcb))));
		TestTrue(TEXT("active"), Widget->Active.Fill.Equals(FLinearColor::FromSRGBColor(FColor(0xe3, 0xea, 0xf3))));
		TestTrue(TEXT("text"), Widget->Normal.Text.Equals(FLinearColor::FromSRGBColor(FColor(0x16, 0x30, 0x6b))));
	});

	It("limits the travel to TravelPx on a full diagonal", [this]()
	{
		USKKBPadKeyWidgetTestDouble* Widget = MakeKey(ESKKBPadKey::LS, 8.f);
		Widget->ApplyInput(true, FVector2D(1.0, 1.0).GetSafeNormal());
		const FVector2D Travel = Widget->GetRenderTransform().Translation;
		TestTrue(TEXT("length"), FMath::IsNearlyEqual(Travel.Size(), 8.0, 0.01));
		TestTrue(TEXT("right and down"), Travel.X > 0.0 && Travel.Y > 0.0);

		Widget->ApplyInput(false, FVector2D::ZeroVector);
		TestTrue(TEXT("back in place"), Widget->GetRenderTransform().Translation.IsZero());
	});

	It("does not travel with TravelPx 0", [this]()
	{
		USKKBPadKeyWidgetTestDouble* Widget = MakeKey(ESKKBPadKey::LS, 0.f);
		Widget->ApplyInput(true, FVector2D(1.0, 0.0));
		TestTrue(TEXT("in place"), Widget->GetRenderTransform().Translation.IsZero());
	});
}

#endif
