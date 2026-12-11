#include "Misc/AutomationTest.h"

#include "UI/Style/SKKBText.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBStyleProfileSpec, "SKKB.Style",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBStyleProfileSpec)

void FSKKBStyleProfileSpec::Define()
{
	Describe("profile", [this]()
	{
		It("is the profile of the project settings", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
			TestTrue(TEXT("profile"), &USKKBStyleProfile::Get() == ProfileGuard.Profile);
		});

	});

	Describe("shape", [this]()
	{
		It("has the selection shape and the elevations of the old motion category as defaults", [this]()
		{
			const FSKKBStyleShape& Shape = GetDefault<USKKBStyleProfile>()->Shape;
			TestTrue(TEXT("selection shape"), Shape.Selection.Shape == ESKKBPlateSelectionShape::Wipe);
			TestEqual(TEXT("wipe angle"), Shape.Selection.WipeAngleDeg, 0.f);
			TestEqual(TEXT("lead width"), Shape.Selection.LeadWidth, 34.f);
			TestEqual(TEXT("low"), Shape.Elevation.Low, 11.52f);
			TestEqual(TEXT("mid"), Shape.Elevation.Mid, 15.36f);
			TestEqual(TEXT("high"), Shape.Elevation.High, 19.2f);
			TestEqual(TEXT("top"), Shape.Elevation.Top, 38.4f);
		});

		It("gives each elevation its length", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
			ProfileGuard.Profile->Shape.Elevation.Low = 1.f;
			ProfileGuard.Profile->Shape.Elevation.Mid = 2.f;
			ProfileGuard.Profile->Shape.Elevation.High = 3.f;
			ProfileGuard.Profile->Shape.Elevation.Top = 4.f;
			TestEqual(TEXT("none"), USKKBStyleProfile::GetElevation(ESKKBElevation::None), 0.f);
			TestEqual(TEXT("low"), USKKBStyleProfile::GetElevation(ESKKBElevation::Low), 1.f);
			TestEqual(TEXT("mid"), USKKBStyleProfile::GetElevation(ESKKBElevation::Mid), 2.f);
			TestEqual(TEXT("high"), USKKBStyleProfile::GetElevation(ESKKBElevation::High), 3.f);
			TestEqual(TEXT("top"), USKKBStyleProfile::GetElevation(ESKKBElevation::Top), 4.f);
		});
	});

	Describe("text", [this]()
	{
		It("takes the font of its role from the style profile", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
			ProfileGuard.Profile->Type.Tag.Size = 12.f;
			ProfileGuard.Profile->Type.Tag.LetterSpacing = 100;
			ProfileGuard.Profile->Type.Display.Size = 56.f;

			USKKBText* Text = NewObject<USKKBText>(GetTransientPackage());
			Text->Role = ESKKBTextRole::Tag;
			Text->SynchronizeProperties();
			TestEqual(TEXT("tag size"), Text->GetFont().Size, 12.f);
			TestEqual(TEXT("tag letter spacing"), Text->GetFont().LetterSpacing, 100);

			Text->Role = ESKKBTextRole::Display;
			Text->SynchronizeProperties();
			TestEqual(TEXT("display size"), Text->GetFont().Size, 56.f);
		});

		It("keeps the role size at an override of 0 and uses the override above 0", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
			ProfileGuard.Profile->Type.Display.Size = 56.f;

			USKKBText* Text = NewObject<USKKBText>(GetTransientPackage());
			Text->Role = ESKKBTextRole::Display;
			Text->SynchronizeProperties();
			TestEqual(TEXT("override 0"), Text->GetFont().Size, 56.f);

			Text->FontSizeOverride = 44;
			Text->SynchronizeProperties();
			TestEqual(TEXT("override 44"), Text->GetFont().Size, 44.f);
		});
	});
}

#endif
