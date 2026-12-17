#include "Misc/AutomationTest.h"

#include "UI/Box/SKKBBoxLook.h"
#include "UI/Plate/SKKBPlateStyle.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBPlateTest
{
	const FLinearColor Orange(1.f, 0.2f, 0.f, 0.8f);
	const FLinearColor Azure(0.f, 0.2f, 1.f, 0.5f);
	const FVector2D PlateSize(100., 40.);

	FLinearColor GetTestColor(FName Token)
	{
		return Token == TEXT("accent") ? Orange : Token == TEXT("sub") ? Azure : FLinearColor(1.f, 0.f, 1.f, 1.f);
	}

	FSKKBBoxLook MakeLook(FName FillToken, float SelectionRadius)
	{
		FSKKBBoxLook Look;
		Look.Fill.bEnabled = true;
		Look.Fill.Token = FillToken;
		Look.SelectionFill.bEnabled = true;
		Look.SelectionFill.Token = TEXT("sub");
		Look.SelectionFill.Radius = SelectionRadius;
		Look.Border.Weight = SelectionRadius > 0.f ? ESKKBLineWeight::Strong : ESKKBLineWeight::Regular;
		return Look;
	}

	USKKBStyleProfile* MakeProfile()
	{
		USKKBStyleProfile* Profile = NewObject<USKKBStyleProfile>(GetTransientPackage());
		Profile->Shape.SlantDeg = 12.f;
		Profile->Shape.Offset = FVector2f(14.f, 15.f);
		Profile->Shape.Corner.Small = 1.5f;
		Profile->Shape.Corner.Medium = 2.5f;
		Profile->Shape.Corner.Large = 3.5f;
		Profile->Shape.Line.Regular = 1.f;
		Profile->Shape.Line.Strong = 3.f;
		Profile->Shape.Stripes.Spacing = 9.f;
		Profile->Shape.Stripes.Thickness = 2.f;
		Profile->Shape.Stripes.AngleDeg = 30.f;
		Profile->Shape.Underline.Height = 4.f;
		Profile->Shape.Underline.Inset = 0.2f;
		Profile->Shape.Selection.Shape = ESKKBPlateSelectionShape::Wipe;
		Profile->Shape.Selection.WipeAngleDeg = 35.f;
		Profile->Shape.Selection.LeadWidth = 21.f;
		return Profile;
	}

	FSKKBPlateParams Resolve(const FSKKBBoxLook& Look, const USKKBStyleProfile& Profile)
	{
		return SKKBPlate::Resolve(Look, Profile, PlateSize, &GetTestColor);
	}
}

BEGIN_DEFINE_SPEC(FSKKBPlateSpec, "SKKB.Plate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void TestColor(const TCHAR* What, const FLinearColor& Actual, const FLinearColor& Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s is %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 1e-4f));
	}

END_DEFINE_SPEC(FSKKBPlateSpec)

void FSKKBPlateSpec::Define()
{
	using namespace SKKBPlateTest;

	Describe("Resolve", [this]()
	{
		It("gives an enabled layer its token's colour with the alpha times Opacity", [this]()
		{
			FSKKBBoxLook Look;
			Look.Border.bEnabled = true;
			Look.Border.Token = TEXT("accent");
			Look.Border.Opacity = 0.5f;
			TestColor(TEXT("border"), Resolve(Look, *MakeProfile()).Color(ESKKBPlateColor::Border), FLinearColor(1.f, 0.2f, 0.f, 0.4f));
		});

		It("gives a disabled layer its token's colour with alpha 0, so a blend keeps the hue", [this]()
		{
			FSKKBBoxLook Look;
			Look.Stripes.Token = TEXT("sub");
			TestColor(TEXT("stripes"), Resolve(Look, *MakeProfile()).Color(ESKKBPlateColor::Stripes), FLinearColor(0.f, 0.2f, 1.f, 0.f));
		});

		It("takes the lengths, the angles and the selection motion from the style profile, and the rest from the look", [this]()
		{
			FSKKBBoxLook Look;
			Look.CornerShape = ESKKBPlateCornerShape::Round;
			Look.CornerSize = ESKKBCornerSize::Medium;
			Look.Corners.bTopLeft = false;
			Look.Corners.bBottomRight = false;
			Look.bSlanted = true;
			Look.SelectionFill.bEnabled = true;
			Look.SelectionFill.Radius = 0.25f;
			Look.Border.Weight = ESKKBLineWeight::Strong;
			Look.Border.DashLength = 6.f;
			Look.Border.DashGap = 5.f;
			Look.OuterGlow.Radius = 11.f;
			Look.InnerGlow.Radius = 12.f;
			Look.Brackets.ArmLength = 13.f;
			Look.Brackets.Thickness = 1.f;
			Look.Brackets.Offset = 8.f;
			Look.Brackets.Scale = 1.06f;
			const FSKKBPlateParams Params = Resolve(Look, *MakeProfile());
			TestEqual(TEXT("corner cut"), Params.CornerCut, FVector4f(0.f, 2.5f, 0.f, 2.5f));
			const float SlantOverhang = FMath::Tan(FMath::DegreesToRadians(12.f)) * static_cast<float>(PlateSize.Y) * 0.5f;
			const float Expected[] = {1.f, SlantOverhang, 0.25f, 9.f, 2.f, 30.f, 3.f, 6.f, 5.f, 11.f, 12.f, 4.f, 0.2f, 13.f, 1.f, 8.f, 1.06f, 1.f, 35.f,
				12.f, 14.f, 15.f, 21.f};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Expected); ++Index)
			{
				TestEqual(*SKKBPlate::GetParameterName(static_cast<ESKKBPlateScalar>(Index)).ToString(), Params.Scalars[Index], Expected[Index]);
			}
		});

		It("has square corners, no slant and a regular line unless the look asks for them", [this]()
		{
			const FSKKBPlateParams Params = Resolve(FSKKBBoxLook(), *MakeProfile());
			TestEqual(TEXT("corner cut"), Params.CornerCut, FVector4f(0.f, 0.f, 0.f, 0.f));
			TestEqual(TEXT("slant"), Params.Scalar(ESKKBPlateScalar::SlantDeg), 0.f);
			TestEqual(TEXT("border thickness"), Params.Scalar(ESKKBPlateScalar::BorderThickness), 1.f);
		});

		It("gives each corner size its length of the style profile, and a pill the largest corner", [this]()
		{
			FSKKBBoxLook Look;
			const USKKBStyleProfile* Profile = MakeProfile();
			Look.CornerSize = ESKKBCornerSize::Small;
			TestEqual(TEXT("small"), Resolve(Look, *Profile).CornerCut.X, 1.5f);
			Look.CornerSize = ESKKBCornerSize::Large;
			TestEqual(TEXT("large"), Resolve(Look, *Profile).CornerCut.X, 3.5f);
			Look.CornerSize = ESKKBCornerSize::Pill;
			TestEqual(TEXT("pill"), Resolve(Look, *Profile).CornerCut.X, 999.f);
		});

		It("takes the corner radius of the look when it overrides the corner size", [this]()
		{
			FSKKBBoxLook Look;
			const USKKBStyleProfile* Profile = MakeProfile();
			Look.bOverrideCornerRadius = true;
			Look.CornerRadius = 4.f;
			TestEqual(TEXT("override on, size None"), Resolve(Look, *Profile).CornerCut, FVector4f(4.f, 4.f, 4.f, 4.f));
			Look.CornerSize = ESKKBCornerSize::Large;
			TestEqual(TEXT("override on beats the size"), Resolve(Look, *Profile).CornerCut, FVector4f(4.f, 4.f, 4.f, 4.f));
			Look.bOverrideCornerRadius = false;
			TestEqual(TEXT("override off keeps the size"), Resolve(Look, *Profile).CornerCut.X, 3.5f);
		});

		It("takes the border thickness of the box over the line weight only while the override is on", [this]()
		{
			FSKKBBoxLook Look;
			const USKKBStyleProfile* Profile = MakeProfile();
			Look.Border.bEnabled = true;
			Look.Border.Thickness = 2.5f;
			const float WeightThickness = Profile->Shape.Line.Get(Look.Border.Weight);
			TestEqual(TEXT("override off"), Resolve(Look, *Profile).Scalar(ESKKBPlateScalar::BorderThickness), WeightThickness);
			Look.Border.bOverrideThickness = true;
			TestEqual(TEXT("override on"), Resolve(Look, *Profile).Scalar(ESKKBPlateScalar::BorderThickness), 2.5f);
		});

		It("takes the slant of the look when it overrides the style profile, and none when not slanted", [this]()
		{
			FSKKBBoxLook Look;
			const USKKBStyleProfile* Profile = MakeProfile();
			Look.bSlanted = true;
			Look.bOverrideSlantDeg = true;
			Look.SlantDeg = 14.f;
			const FSKKBPlateParams Overridden = Resolve(Look, *Profile);
			TestEqual(TEXT("override on"), Overridden.Scalar(ESKKBPlateScalar::SlantDeg), 14.f);
			const float OverhangOf14 = FMath::Tan(FMath::DegreesToRadians(14.f)) * static_cast<float>(PlateSize.Y) * 0.5f;
			TestEqual(TEXT("overhang follows the override"), Overridden.Scalar(ESKKBPlateScalar::Bleed), OverhangOf14);
			Look.bOverrideSlantDeg = false;
			TestEqual(TEXT("override off keeps the profile"), Resolve(Look, *Profile).Scalar(ESKKBPlateScalar::SlantDeg), 12.f);
			Look.bOverrideSlantDeg = true;
			Look.bSlanted = false;
			const FSKKBPlateParams Flat = Resolve(Look, *Profile);
			TestEqual(TEXT("not slanted"), Flat.Scalar(ESKKBPlateScalar::SlantDeg), 0.f);
			TestEqual(TEXT("no overhang when not slanted"), Flat.Scalar(ESKKBPlateScalar::Bleed), 0.f);
		});

		It("draws a circle for the selection fill when the style profile says so", [this]()
		{
			USKKBStyleProfile* Profile = MakeProfile();
			Profile->Shape.Selection.Shape = ESKKBPlateSelectionShape::Circle;
			TestEqual(TEXT("wipe"), Resolve(FSKKBBoxLook(), *Profile).Scalar(ESKKBPlateScalar::SelectionWipe), 0.f);
		});
	});

	Describe("Lerp", [this]()
	{
		It("moves every value by Alpha and the selection radius by SelectionAlpha", [this]()
		{
			const FSKKBPlateParams From = Resolve(MakeLook(TEXT("accent"), 0.f), *MakeProfile());
			const FSKKBPlateParams To = Resolve(MakeLook(TEXT("sub"), 1.f), *MakeProfile());

			const FSKKBPlateParams Start = SKKBPlate::Lerp(From, To, 0.f, 0.f);
			TestColor(TEXT("fill at 0"), Start.Color(ESKKBPlateColor::Fill), Orange);

			const FSKKBPlateParams Middle = SKKBPlate::Lerp(From, To, 0.5f, 0.25f);
			TestColor(TEXT("fill at 0.5"), Middle.Color(ESKKBPlateColor::Fill), FLinearColor(0.5f, 0.2f, 0.5f, 0.65f));
			TestEqual(TEXT("border thickness at 0.5"), Middle.Scalar(ESKKBPlateScalar::BorderThickness), 2.f);
			TestEqual(TEXT("selection radius at 0.25"), Middle.Scalar(ESKKBPlateScalar::SelectionRadius), 0.25f);

			const FSKKBPlateParams End = SKKBPlate::Lerp(From, To, 1.f, 1.f);
			TestColor(TEXT("fill at 1"), End.Color(ESKKBPlateColor::Fill), Azure);
			TestEqual(TEXT("selection radius at 1"), End.Scalar(ESKKBPlateScalar::SelectionRadius), 1.f);
		});
	});

	Describe("selection fill colour", [this]()
	{
		It("keeps the lead of the fill at its full colour when only one look shows it", [this]()
		{
			FSKKBBoxLook Off = MakeLook(TEXT("accent"), 0.f);
			FSKKBBoxLook On = MakeLook(TEXT("accent"), 1.f);
			On.SelectionLead.bEnabled = true;
			On.SelectionLead.Token = TEXT("accent");
			const FSKKBPlateParams From = Resolve(Off, *MakeProfile());
			const FSKKBPlateParams To = Resolve(On, *MakeProfile());
			TestColor(TEXT("lead on its way in"), SKKBPlate::Lerp(From, To, 0.25f, 0.25f).Color(ESKKBPlateColor::SelectionLead), Orange);
			TestColor(TEXT("lead on its way out"), SKKBPlate::Lerp(To, From, 0.75f, 0.75f).Color(ESKKBPlateColor::SelectionLead), Orange);
		});

		It("gives the offset layer its colour", [this]()
		{
			FSKKBBoxLook Look;
			Look.Offset.bEnabled = true;
			Look.Offset.Token = TEXT("sub");
			TestColor(TEXT("offset"), Resolve(Look, *MakeProfile()).Color(ESKKBPlateColor::Offset), Azure);
		});

		It("still blends between two looks that both show the fill", [this]()
		{
			FSKKBBoxLook OrangeFill = MakeLook(TEXT("accent"), 1.f);
			OrangeFill.SelectionFill.Token = TEXT("accent");
			const FSKKBPlateParams From = Resolve(OrangeFill, *MakeProfile());
			const FSKKBPlateParams To = Resolve(MakeLook(TEXT("accent"), 1.f), *MakeProfile());
			TestColor(TEXT("halfway"), SKKBPlate::Lerp(From, To, 0.5f, 0.5f).Color(ESKKBPlateColor::SelectionFill), FLinearColor(0.5f, 0.2f, 0.5f, 0.65f));
		});
	});
}

#endif
