#include "Misc/AutomationTest.h"

#include "UI/Style/SKKBRichText.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBRichTextSpec, "SKKB.Style.RichText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static FLinearColor IceBlue() { return FLinearColor::FromSRGBColor(FColor(0x35, 0xC3, 0xEA)); }

	void TestParsesToIceBlue(const TCHAR* Hex)
	{
		const TOptional<FLinearColor> Colour = SKKBRichText::ParseHex(Hex);
		if (TestTrue(Hex, Colour.IsSet()))
		{
			TestEqual(Hex, Colour->ToFColorSRGB(), IceBlue().ToFColorSRGB());
		}
	}

END_DEFINE_SPEC(FSKKBRichTextSpec)

void FSKKBRichTextSpec::Define()
{
	Describe("Coloured", [this]()
	{
		It("writes the colour tag with the sRGB hex around the text", [this]()
		{
			TestEqual(TEXT("tag"), SKKBRichText::Coloured(FText::FromString(TEXT("冷凍便")), IceBlue()).ToString(),
				FString(TEXT("<c hex=\"35C3EAFF\">冷凍便</>")));
		});

		It("writes a hex that ParseHex reads back", [this]()
		{
			const FString Tagged = SKKBRichText::Coloured(FText::FromString(TEXT("x")), IceBlue()).ToString();
			const FString Hex = Tagged.Mid(Tagged.Find(TEXT("\"")) + 1, 8);
			const TOptional<FLinearColor> Colour = SKKBRichText::ParseHex(Hex);
			if (TestTrue(TEXT("readable"), Colour.IsSet()))
			{
				TestEqual(TEXT("round trip"), Colour->ToFColorSRGB(), IceBlue().ToFColorSRGB());
			}
		});
	});

	Describe("ParseHex", [this]()
	{
		It("reads RRGGBB, #RRGGBB and RRGGBBAA", [this]()
		{
			TestParsesToIceBlue(TEXT("35C3EA"));
			TestParsesToIceBlue(TEXT("#35C3EA"));
			TestParsesToIceBlue(TEXT("35C3EAFF"));
		});

		It("gives unset for an empty, a short or a non-hex string", [this]()
		{
			TestFalse(TEXT("empty"), SKKBRichText::ParseHex(TEXT("")).IsSet());
			TestFalse(TEXT("short"), SKKBRichText::ParseHex(TEXT("35C3E")).IsSet());
			TestFalse(TEXT("not hex"), SKKBRichText::ParseHex(TEXT("ZZZZZZ")).IsSet());
		});
	});

	It("takes the font of its role from the style profile, with the size override", [this]()
	{
		FSKKBStyleProfileTestGuard ProfileGuard(nullptr);

		USKKBRichText* Text = NewObject<USKKBRichText>(GetTransientPackage());
		Text->Role = ESKKBTextRole::ActionLarge;
		Text->FontSizeOverride = 18;
		Text->SynchronizeProperties();

		const FSlateFontInfo& Font = Text->GetCurrentDefaultTextStyle().Font;
		TestEqual(TEXT("font object"), Font.FontObject.Get(), ProfileGuard.Profile->Type.Get(ESKKBTextRole::ActionLarge).FontObject.Get());
		TestEqual(TEXT("size"), Font.Size, 18.f);
	});
}

#endif
