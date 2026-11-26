#include "Misc/AutomationTest.h"

#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Plate/SKKBPlate.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBPlateTest
{
	const FLinearColor Orange(1.f, 0.2f, 0.f, 0.8f);
	const FLinearColor Azure(0.f, 0.2f, 1.f, 0.5f);

	FLinearColor GetTestColor(FName Token)
	{
		return Token == TEXT("accent") ? Orange : Token == TEXT("sub") ? Azure : FLinearColor(1.f, 0.f, 1.f, 1.f);
	}

	UThemePaletteAsset* MakePalette()
	{
		UThemePaletteAsset* Palette = NewObject<UThemePaletteAsset>(GetTransientPackage());
		Palette->Swatches.Accent = Orange;
		Palette->Swatches.Sub = Azure;
		return Palette;
	}

	USKKBPlateStyle* MakeStyle(FName FillToken, float SelectionRadius)
	{
		USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
		Style->Fill.bEnabled = true;
		Style->Fill.Token = FillToken;
		Style->SelectionFill.bEnabled = true;
		Style->SelectionFill.Token = TEXT("sub");
		Style->SelectionFill.Radius = SelectionRadius;
		Style->Border.Weight = SelectionRadius > 0.f ? ESKKBLineWeight::Strong : ESKKBLineWeight::Regular;
		return Style;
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
		Profile->Motion.SelectionShape = ESKKBPlateSelectionShape::Wipe;
		Profile->Motion.WipeAngleDeg = 35.f;
		Profile->Motion.SelectionLeadWidth = 21.f;
		return Profile;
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
		It("draws nothing for a null style", [this]()
		{
			const FSKKBPlateParams Params = SKKBPlate::Resolve(nullptr, *MakeProfile(), &GetTestColor);
			for (const FLinearColor& Color : Params.Colors)
			{
				TestEqual(TEXT("alpha"), Color.A, 0.f);
			}
		});

		It("gives an enabled layer its token's colour with the alpha times Opacity", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->Border.bEnabled = true;
			Style->Border.Token = TEXT("accent");
			Style->Border.Opacity = 0.5f;
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Style, *MakeProfile(), &GetTestColor);
			TestColor(TEXT("border"), Params.Color(ESKKBPlateColor::Border), FLinearColor(1.f, 0.2f, 0.f, 0.4f));
		});

		It("gives a disabled layer its token's colour with alpha 0, so a blend keeps the hue", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->Stripes.Token = TEXT("sub");
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Style, *MakeProfile(), &GetTestColor);
			TestColor(TEXT("stripes"), Params.Color(ESKKBPlateColor::Stripes), FLinearColor(0.f, 0.2f, 1.f, 0.f));
		});

		It("takes the lengths, the angles and the selection motion from the style profile, and the rest from the style", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->CornerShape = ESKKBPlateCornerShape::Round;
			Style->CornerSize = ESKKBCornerSize::Medium;
			Style->Corners.bTopLeft = false;
			Style->Corners.bBottomRight = false;
			Style->bSlanted = true;
			Style->Bleed = 7.f;
			Style->SelectionFill.Radius = 0.25f;
			Style->Border.Weight = ESKKBLineWeight::Strong;
			Style->Border.DashLength = 6.f;
			Style->Border.DashGap = 5.f;
			Style->OuterGlow.Radius = 11.f;
			Style->InnerGlow.Radius = 12.f;
			Style->Brackets.ArmLength = 13.f;
			Style->Brackets.Thickness = 1.f;
			Style->Brackets.Offset = 8.f;
			Style->Brackets.Scale = 1.06f;
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Style, *MakeProfile(), &GetTestColor);
			TestEqual(TEXT("corner cut"), Params.CornerCut, FVector4f(0.f, 2.5f, 0.f, 2.5f));
			const float Expected[] = {1.f, 7.f, 0.25f, 9.f, 2.f, 30.f, 3.f, 6.f, 5.f, 11.f, 12.f, 4.f, 0.2f, 13.f, 1.f, 8.f, 1.06f, 1.f, 35.f,
				12.f, 14.f, 15.f, 21.f};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Expected); ++Index)
			{
				TestEqual(*SKKBPlate::GetParameterName(static_cast<ESKKBPlateScalar>(Index)).ToString(), Params.Scalars[Index], Expected[Index]);
			}
		});

		It("has square corners, no slant and a regular line unless the style asks for them", [this]()
		{
			const FSKKBPlateParams Params = SKKBPlate::Resolve(NewObject<USKKBPlateStyle>(GetTransientPackage()), *MakeProfile(), &GetTestColor);
			TestEqual(TEXT("corner cut"), Params.CornerCut, FVector4f(0.f, 0.f, 0.f, 0.f));
			TestEqual(TEXT("slant"), Params.Scalar(ESKKBPlateScalar::SlantDeg), 0.f);
			TestEqual(TEXT("border thickness"), Params.Scalar(ESKKBPlateScalar::BorderThickness), 1.f);
		});

		It("gives each corner size its length of the style profile, and a pill the largest corner", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			const USKKBStyleProfile* Profile = MakeProfile();
			Style->CornerSize = ESKKBCornerSize::Small;
			TestEqual(TEXT("small"), SKKBPlate::Resolve(Style, *Profile, &GetTestColor).CornerCut.X, 1.5f);
			Style->CornerSize = ESKKBCornerSize::Large;
			TestEqual(TEXT("large"), SKKBPlate::Resolve(Style, *Profile, &GetTestColor).CornerCut.X, 3.5f);
			Style->CornerSize = ESKKBCornerSize::Pill;
			TestEqual(TEXT("pill"), SKKBPlate::Resolve(Style, *Profile, &GetTestColor).CornerCut.X, 999.f);
		});

		It("draws a circle for the selection fill when the style profile says so", [this]()
		{
			USKKBStyleProfile* Profile = MakeProfile();
			Profile->Motion.SelectionShape = ESKKBPlateSelectionShape::Circle;
			const FSKKBPlateParams Params = SKKBPlate::Resolve(NewObject<USKKBPlateStyle>(GetTransientPackage()), *Profile, &GetTestColor);
			TestEqual(TEXT("wipe"), Params.Scalar(ESKKBPlateScalar::SelectionWipe), 0.f);
		});
	});

	Describe("Lerp", [this]()
	{
		It("moves every value by Alpha and the selection radius by SelectionAlpha", [this]()
		{
			const FSKKBPlateParams From = SKKBPlate::Resolve(MakeStyle(TEXT("accent"), 0.f), *MakeProfile(), &GetTestColor);
			const FSKKBPlateParams To = SKKBPlate::Resolve(MakeStyle(TEXT("sub"), 1.f), *MakeProfile(), &GetTestColor);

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
		It("does not fade while the fill appears or goes: each frame has the full colour and only the radius moves", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());

			USKKBPlateStyle* Off = MakeStyle(TEXT("accent"), 0.f);
			Off->SelectionFill.bEnabled = false;
			USKKBPlateStyle* On = MakeStyle(TEXT("accent"), 1.f);
			const float FrameSeconds = 1.f / 60.f;

			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			Plate->SetStyle(Off);
			Plate->TransitionTo(On, 0.12f, 0.22f);
			float LastRadius = 0.f;
			for (int32 Frame = 1; Frame <= 14; ++Frame)
			{
				Plate->Advance(FrameSeconds);
				TestColor(*FString::Printf(TEXT("fill in, frame %d"), Frame), Plate->GetParams().Color(ESKKBPlateColor::SelectionFill), Azure);
				const float Radius = Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius);
				TestTrue(*FString::Printf(TEXT("fill in, frame %d: the radius grows"), Frame), Radius >= LastRadius);
				LastRadius = Radius;
			}
			TestEqual(TEXT("radius after the fill in"), LastRadius, 1.f);

			Plate->TransitionTo(Off, 0.12f, 0.22f);
			for (int32 Frame = 1; Frame <= 14; ++Frame)
			{
				Plate->Advance(FrameSeconds);
				TestColor(*FString::Printf(TEXT("fill out, frame %d"), Frame), Plate->GetParams().Color(ESKKBPlateColor::SelectionFill), Azure);
				const float Radius = Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius);
				TestTrue(*FString::Printf(TEXT("fill out, frame %d: the radius shrinks"), Frame), Radius <= LastRadius);
				LastRadius = Radius;
			}
			TestEqual(TEXT("radius after the fill out"), LastRadius, 0.f);
		});

		It("keeps the lead of the fill at its full colour when only one style shows it", [this]()
		{
			USKKBPlateStyle* Off = MakeStyle(TEXT("accent"), 0.f);
			USKKBPlateStyle* On = MakeStyle(TEXT("accent"), 1.f);
			On->SelectionLead.bEnabled = true;
			On->SelectionLead.Token = TEXT("accent");
			const FSKKBPlateParams From = SKKBPlate::Resolve(Off, *MakeProfile(), &GetTestColor);
			const FSKKBPlateParams To = SKKBPlate::Resolve(On, *MakeProfile(), &GetTestColor);
			TestColor(TEXT("lead on its way in"), SKKBPlate::Lerp(From, To, 0.25f, 0.25f).Color(ESKKBPlateColor::SelectionLead), Orange);
			TestColor(TEXT("lead on its way out"), SKKBPlate::Lerp(To, From, 0.75f, 0.75f).Color(ESKKBPlateColor::SelectionLead), Orange);
		});

		It("gives the offset layer its colour", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->Offset.bEnabled = true;
			Style->Offset.Token = TEXT("sub");
			TestColor(TEXT("offset"), SKKBPlate::Resolve(Style, *MakeProfile(), &GetTestColor).Color(ESKKBPlateColor::Offset), Azure);
		});

		It("still blends between two styles that both show the fill", [this]()
		{
			USKKBPlateStyle* OrangeFill = MakeStyle(TEXT("accent"), 1.f);
			OrangeFill->SelectionFill.Token = TEXT("accent");
			const FSKKBPlateParams From = SKKBPlate::Resolve(OrangeFill, *MakeProfile(), &GetTestColor);
			const FSKKBPlateParams To = SKKBPlate::Resolve(MakeStyle(TEXT("accent"), 1.f), *MakeProfile(), &GetTestColor);
			TestColor(TEXT("halfway"), SKKBPlate::Lerp(From, To, 0.5f, 0.5f).Color(ESKKBPlateColor::SelectionFill), FLinearColor(0.5f, 0.2f, 0.5f, 0.65f));
		});
	});

	Describe("plate", [this]()
	{
		It("shows a style at once with SetStyle", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());

			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			Plate->SetStyle(MakeStyle(TEXT("accent"), 1.f));
			TestColor(TEXT("fill"), Plate->GetParams().Color(ESKKBPlateColor::Fill), Orange);
			TestEqual(TEXT("selection radius"), Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f);
		});

		It("blends to the next style over the transition, and eases the selection radius out over its own time", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());

			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			Plate->SetStyle(MakeStyle(TEXT("accent"), 0.f));
			Plate->TransitionTo(MakeStyle(TEXT("sub"), 1.f), 0.2f, 0.4f);

			Plate->Advance(0.1f);
			TestColor(TEXT("fill halfway"), Plate->GetParams().Color(ESKKBPlateColor::Fill), FLinearColor(0.5f, 0.2f, 0.5f, 0.65f));
			TestEqual(TEXT("selection radius at a quarter"), Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f - FMath::Cube(0.75f), 1e-4f);

			Plate->Advance(0.1f);
			TestColor(TEXT("fill at the end"), Plate->GetParams().Color(ESKKBPlateColor::Fill), Azure);
			TestEqual(TEXT("selection radius at a half"), Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 0.875f, 1e-4f);

			Plate->Advance(1.f);
			TestEqual(TEXT("selection radius at the end"), Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f);
		});

		It("starts a new transition from what it shows", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());

			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			USKKBPlateStyle* OrangeStyle = MakeStyle(TEXT("accent"), 0.f);
			Plate->SetStyle(OrangeStyle);
			Plate->TransitionTo(MakeStyle(TEXT("sub"), 0.f), 0.2f, 0.2f);
			Plate->Advance(0.1f);
			Plate->TransitionTo(OrangeStyle, 0.2f, 0.2f);
			TestColor(TEXT("fill right after"), Plate->GetParams().Color(ESKKBPlateColor::Fill), FLinearColor(0.5f, 0.2f, 0.5f, 0.65f));
			Plate->Advance(0.2f);
			TestColor(TEXT("fill at the end"), Plate->GetParams().Color(ESKKBPlateColor::Fill), Orange);
		});
	});
}

#endif
