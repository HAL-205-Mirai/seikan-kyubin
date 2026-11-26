#include "Misc/AutomationTest.h"

#include "Components/Image.h"
#include "UI/Plate/SKKBPlate.h"
#include "UI/Plate/SKKBPlateStyle.h"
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

		It("gives each lift its length", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
			ProfileGuard.Profile->Motion.Lift.Pressed = 1.f;
			ProfileGuard.Profile->Motion.Lift.LockedSelected = 2.f;
			ProfileGuard.Profile->Motion.Lift.Panel = 3.f;
			ProfileGuard.Profile->Motion.Lift.Selected = 4.f;
			TestEqual(TEXT("none"), USKKBStyleProfile::GetLift(ESKKBLift::None), 0.f);
			TestEqual(TEXT("pressed"), USKKBStyleProfile::GetLift(ESKKBLift::Pressed), 1.f);
			TestEqual(TEXT("locked selected"), USKKBStyleProfile::GetLift(ESKKBLift::LockedSelected), 2.f);
			TestEqual(TEXT("panel"), USKKBStyleProfile::GetLift(ESKKBLift::Panel), 3.f);
			TestEqual(TEXT("selected"), USKKBStyleProfile::GetLift(ESKKBLift::Selected), 4.f);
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
	});

	Describe("plate", [this]()
	{
		It("shears a widget against the slant of the style profile when its style is slanted, and clears the shear when it is not", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
			ProfileGuard.Profile->Shape.SlantDeg = 10.f;

			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			Plate->Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Plate->Style->bSlanted = true;
			UImage* Content = NewObject<UImage>(GetTransientPackage());

			Plate->ShearToSlant(Content);
			TestEqual(TEXT("shear with a slanted style"), Content->GetRenderTransform().Shear, FVector2D(-10., 0.));

			Plate->Style->bSlanted = false;
			Plate->ShearToSlant(Content);
			TestEqual(TEXT("shear with a style that is not slanted"), Content->GetRenderTransform().Shear, FVector2D::ZeroVector);
		});
	});
}

#endif
