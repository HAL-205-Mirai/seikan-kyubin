#include "Misc/AutomationTest.h"

#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Plate/SKKBPlate.h"
#include "UI/Plate/SKKBPlateStyle.h"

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
		Style->Border.Thickness = SelectionRadius * 4.f;
		return Style;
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
			const FSKKBPlateParams Params = SKKBPlate::Resolve(nullptr, &GetTestColor);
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
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Style, &GetTestColor);
			TestColor(TEXT("border"), Params.Color(ESKKBPlateColor::Border), FLinearColor(1.f, 0.2f, 0.f, 0.4f));
		});

		It("gives a disabled layer its token's colour with alpha 0, so a blend keeps the hue", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->Stripes.Token = TEXT("sub");
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Style, &GetTestColor);
			TestColor(TEXT("stripes"), Params.Color(ESKKBPlateColor::Stripes), FLinearColor(0.f, 0.2f, 1.f, 0.f));
		});

		It("copies the shape and the values of each layer", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->CornerShape = ESKKBPlateCornerShape::Round;
			Style->CornerCut = FVector4f(1.f, 2.f, 3.f, 4.f);
			Style->Bleed = 7.f;
			Style->SelectionFill.Radius = 0.25f;
			Style->SelectionFill.Shape = ESKKBPlateSelectionShape::Wipe;
			Style->SelectionFill.WipeAngleDeg = 35.f;
			Style->Stripes.Spacing = 9.f;
			Style->Stripes.Thickness = 2.f;
			Style->Stripes.AngleDeg = 30.f;
			Style->Border.Thickness = 3.f;
			Style->Border.DashLength = 6.f;
			Style->Border.DashGap = 5.f;
			Style->OuterGlow.Radius = 11.f;
			Style->InnerGlow.Radius = 12.f;
			Style->Underline.Height = 4.f;
			Style->Underline.Inset = 0.2f;
			Style->Brackets.ArmLength = 13.f;
			Style->Brackets.Thickness = 1.f;
			Style->Brackets.Offset = 8.f;
			Style->Brackets.Scale = 1.06f;
			Style->SlantDeg = 10.f;
			Style->Offset.Offset = FVector2f(14.f, 15.f);
			Style->SelectionLead.Width = 0.3f;
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Style, &GetTestColor);
			TestEqual(TEXT("corner cut"), Params.CornerCut, FVector4f(1.f, 2.f, 3.f, 4.f));
			const float Expected[] = {1.f, 7.f, 0.25f, 9.f, 2.f, 30.f, 3.f, 6.f, 5.f, 11.f, 12.f, 4.f, 0.2f, 13.f, 1.f, 8.f, 1.06f, 1.f, 35.f,
				10.f, 14.f, 15.f, 0.3f};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Expected); ++Index)
			{
				TestEqual(*SKKBPlate::GetParameterName(static_cast<ESKKBPlateScalar>(Index)).ToString(), Params.Scalars[Index], Expected[Index]);
			}
		});
	});

	Describe("Lerp", [this]()
	{
		It("moves every value by Alpha and the selection radius by SelectionAlpha", [this]()
		{
			const FSKKBPlateParams From = SKKBPlate::Resolve(MakeStyle(TEXT("accent"), 0.f), &GetTestColor);
			const FSKKBPlateParams To = SKKBPlate::Resolve(MakeStyle(TEXT("sub"), 1.f), &GetTestColor);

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
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(MakePalette()));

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
			const FSKKBPlateParams From = SKKBPlate::Resolve(Off, &GetTestColor);
			const FSKKBPlateParams To = SKKBPlate::Resolve(On, &GetTestColor);
			TestColor(TEXT("lead on its way in"), SKKBPlate::Lerp(From, To, 0.25f, 0.25f).Color(ESKKBPlateColor::SelectionLead), Orange);
			TestColor(TEXT("lead on its way out"), SKKBPlate::Lerp(To, From, 0.75f, 0.75f).Color(ESKKBPlateColor::SelectionLead), Orange);
		});

		It("gives the offset layer its colour", [this]()
		{
			USKKBPlateStyle* Style = NewObject<USKKBPlateStyle>(GetTransientPackage());
			Style->Offset.bEnabled = true;
			Style->Offset.Token = TEXT("sub");
			TestColor(TEXT("offset"), SKKBPlate::Resolve(Style, &GetTestColor).Color(ESKKBPlateColor::Offset), Azure);
		});

		It("still blends between two styles that both show the fill", [this]()
		{
			USKKBPlateStyle* OrangeFill = MakeStyle(TEXT("accent"), 1.f);
			OrangeFill->SelectionFill.Token = TEXT("accent");
			const FSKKBPlateParams From = SKKBPlate::Resolve(OrangeFill, &GetTestColor);
			const FSKKBPlateParams To = SKKBPlate::Resolve(MakeStyle(TEXT("accent"), 1.f), &GetTestColor);
			TestColor(TEXT("halfway"), SKKBPlate::Lerp(From, To, 0.5f, 0.5f).Color(ESKKBPlateColor::SelectionFill), FLinearColor(0.5f, 0.2f, 0.5f, 0.65f));
		});
	});

	Describe("plate", [this]()
	{
		It("shows a style at once with SetStyle", [this]()
		{
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(MakePalette()));

			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			Plate->SetStyle(MakeStyle(TEXT("accent"), 1.f));
			TestColor(TEXT("fill"), Plate->GetParams().Color(ESKKBPlateColor::Fill), Orange);
			TestEqual(TEXT("selection radius"), Plate->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f);
		});

		It("blends to the next style over the transition, and eases the selection radius out over its own time", [this]()
		{
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(MakePalette()));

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
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(MakePalette()));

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
