#include "Misc/AutomationTest.h"

#include "Engine/Font.h"
#include "UI/Style/SKKBFlightHUDWidget.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBFlightHUDWidgetSpec, "SKKB.Style.HudFont",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FSlateFontInfo MakeHudLayout() const
	{
		FSlateFontInfo Font;
		Font.Size = 30.f;
		Font.LetterSpacing = 20;
		Font.OutlineSettings.OutlineSize = 1;
		return Font;
	}

	void TestSameFace(const TCHAR* What, const FSlateFontInfo& Actual, const FSlateFontInfo& Expected)
	{
		TestTrue(FString::Printf(TEXT("%s family"), What), Actual.FontObject == Expected.FontObject);
		TestEqual(FString::Printf(TEXT("%s typeface"), What), Actual.TypefaceFontName, Expected.TypefaceFontName);
	}

END_DEFINE_SPEC(FSKKBFlightHUDWidgetSpec)

void FSKKBFlightHUDWidgetSpec::Define()
{
	It("gives a role's text the family and typeface of that role in the style profile, and keeps the HUD's size, spacing and outline", [this]()
	{
		FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
		UFont* const DisplayFont = NewObject<UFont>(GetTransientPackage());
		ProfileGuard.Profile->Type.Display.FontObject = DisplayFont;
		ProfileGuard.Profile->Type.Display.TypefaceFontName = TEXT("Heavy");
		ProfileGuard.Profile->Type.Display.Size = 56.f;
		ProfileGuard.Profile->Type.Display.LetterSpacing = 300;

		const USKKBFlightHUDWidget* const Hud = NewObject<USKKBFlightHUDWidget>(GetTransientPackage());
		const FSlateFontInfo Font = Hud->WithRoleFace(MakeHudLayout(), TEXT("Display"));
		TestTrue(TEXT("family of the role"), Font.FontObject == DisplayFont);
		TestEqual(TEXT("typeface of the role"), Font.TypefaceFontName, FName(TEXT("Heavy")));
		TestEqual(TEXT("HUD size"), Font.Size, 30.f);
		TestEqual(TEXT("HUD letter spacing"), Font.LetterSpacing, 20);
		TestEqual(TEXT("HUD outline"), Font.OutlineSettings.OutlineSize, 1);
	});

	It("gives the HUD font to a text with no role and to a role the style profile does not have", [this]()
	{
		FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
		ProfileGuard.Profile->Type.Display.FontObject = NewObject<UFont>(GetTransientPackage());

		const USKKBFlightHUDWidget* const Hud = NewObject<USKKBFlightHUDWidget>(GetTransientPackage());
		const FSlateFontInfo HudFont = Hud->WithHudFace(MakeHudLayout());
		TestSameFace(TEXT("no role"), Hud->WithRoleFace(MakeHudLayout(), NAME_None), HudFont);

		// A new name each run, so the one warning per unknown role is logged in every run.
		const FName UnknownRole(*FString::Printf(TEXT("NoSuchRole_%s"), *FGuid::NewGuid().ToString()));
		AddExpectedMessage(TEXT("is not a text role"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1, false);
		TestSameFace(TEXT("unknown role"), Hud->WithRoleFace(MakeHudLayout(), UnknownRole), HudFont);
	});

	It("offers no role and every text role as a font role", [this]()
	{
		const TArray<FName> Names = USKKBFlightHUDWidget::GetFontRoleNames();
		TestTrue(TEXT("no role first"), !Names.IsEmpty() && Names[0].IsNone());
		const UEnum* const Roles = StaticEnum<ESKKBTextRole>();
		TestEqual(TEXT("count"), Names.Num(), int32(Roles->NumEnums() - 1) + 1);
		TestTrue(TEXT("display"), Names.Contains(FName(TEXT("Display"))));
		TestTrue(TEXT("hint"), Names.Contains(FName(TEXT("Hint"))));
	});
}

#endif
