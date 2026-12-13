#include "Misc/AutomationTest.h"

#include "Components/SizeBox.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBBoxTest
{
	const FLinearColor Orange(1.f, 0.2f, 0.f, 0.8f);
	const FLinearColor Azure(0.f, 0.2f, 1.f, 0.5f);
	const FLinearColor HalfWay(0.5f, 0.2f, 0.5f, 0.65f);
	const FVector2D WideSize(200., 40.);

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

	void SetTestShape(USKKBStyleProfile& Profile)
	{
		Profile.Shape.SlantDeg = 10.f;
		Profile.Shape.Offset = FVector2f(6.f, 9.f);
		Profile.Shape.Line.Regular = 1.f;
		Profile.Shape.Line.Strong = 3.f;
	}

	USKKBStyleProfile* MakeProfile()
	{
		USKKBStyleProfile* Profile = NewObject<USKKBStyleProfile>(GetTransientPackage());
		SetTestShape(*Profile);
		Profile->Shape.Selection.Shape = ESKKBPlateSelectionShape::Wipe;
		Profile->Shape.Selection.WipeAngleDeg = 35.f;
		Profile->Shape.Selection.LeadWidth = 21.f;
		return Profile;
	}

	FSKKBPlateLayer MakeLayer(FName Token)
	{
		FSKKBPlateLayer Layer;
		Layer.bEnabled = true;
		Layer.Token = Token;
		return Layer;
	}

	FSKKBPlateBorder MakeBorder(FName Token, ESKKBLineWeight Weight)
	{
		FSKKBPlateBorder Border;
		Border.bEnabled = true;
		Border.Token = Token;
		Border.Weight = Weight;
		return Border;
	}

	FSKKBPlateSelectionFill MakeSelectionFill(FName Token, float Radius)
	{
		FSKKBPlateSelectionFill Fill;
		Fill.bEnabled = true;
		Fill.Token = Token;
		Fill.Radius = Radius;
		return Fill;
	}

	/**
	 * Default: fill and regular border in accent, content accent.
	 * Focus: selection fill in sub, strong border in sub, content sub. Active: fill in sub.
	 * Disabled: stripes in sub, content sub. Disabled Focus: strong border in accent.
	 */
	void SetTestLooks(FSKKBBoxLook& Look, FSKKBBoxStates& States)
	{
		Look.Fill = MakeLayer(TEXT("accent"));
		Look.Border = MakeBorder(TEXT("accent"), ESKKBLineWeight::Regular);
		Look.Content = TEXT("accent");

		States.Focus.bOverride_SelectionFill = true;
		States.Focus.SelectionFill = MakeSelectionFill(TEXT("sub"), 1.f);
		States.Focus.bOverride_Border = true;
		States.Focus.Border = MakeBorder(TEXT("sub"), ESKKBLineWeight::Strong);
		States.Focus.bOverride_Content = true;
		States.Focus.Content = TEXT("sub");

		States.Active.bOverride_Fill = true;
		States.Active.Fill = MakeLayer(TEXT("sub"));

		States.Disabled.bOverride_Stripes = true;
		States.Disabled.Stripes = MakeLayer(TEXT("sub"));
		States.Disabled.bOverride_Content = true;
		States.Disabled.Content = TEXT("sub");

		States.DisabledFocus.bOverride_Border = true;
		States.DisabledFocus.Border = MakeBorder(TEXT("accent"), ESKKBLineWeight::Strong);
	}

	USKKBBox* MakeBox()
	{
		USKKBBox* Box = NewObject<USKKBBox>(GetTransientPackage());
		Box->Material = nullptr;
		SetTestLooks(Box->Look, Box->States);
		return Box;
	}
}

BEGIN_DEFINE_SPEC(FSKKBBoxSpec, "SKKB.Box",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void TestColor(const TCHAR* What, const FLinearColor& Actual, const FLinearColor& Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s is %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 1e-4f));
	}

	void TestSameParams(const TCHAR* What, const FSKKBPlateParams& Actual, const FSKKBPlateParams& Expected)
	{
		for (int32 Index = 0; Index < Actual.Colors.Num(); ++Index)
		{
			TestColor(*FString::Printf(TEXT("%s: %s"), What, *SKKBPlate::GetParameterName(static_cast<ESKKBPlateColor>(Index)).ToString()), Actual.Colors[Index], Expected.Colors[Index]);
		}
		for (int32 Index = 0; Index < Actual.Scalars.Num(); ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s: %s"), What, *SKKBPlate::GetParameterName(static_cast<ESKKBPlateScalar>(Index)).ToString()), Actual.Scalars[Index], Expected.Scalars[Index], 1e-5f);
		}
		TestEqual(*FString::Printf(TEXT("%s: corner cut"), What), Actual.CornerCut, Expected.CornerCut);
	}

END_DEFINE_SPEC(FSKKBBoxSpec)

void FSKKBBoxSpec::Define()
{
	using namespace SKKBBoxTest;

	Describe("cascade", [this]()
	{
		It("gives the Default state the Default look", [this]()
		{
			const USKKBBox* Box = MakeBox();
			const FSKKBBoxLook Resolved = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Default);
			TestEqual(TEXT("fill token"), Resolved.Fill.Token, FName(TEXT("accent")));
			TestFalse(TEXT("selection fill"), Resolved.SelectionFill.bEnabled);
			TestFalse(TEXT("stripes"), Resolved.Stripes.bEnabled);
			TestTrue(TEXT("border weight"), Resolved.Border.Weight == ESKKBLineWeight::Regular);
			TestEqual(TEXT("content"), Resolved.Content, FName(TEXT("accent")));
		});

		It("gives Focus the Default look with the Focus overrides", [this]()
		{
			const USKKBBox* Box = MakeBox();
			const FSKKBBoxLook Resolved = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Focus);
			TestTrue(TEXT("selection fill"), Resolved.SelectionFill.bEnabled);
			TestEqual(TEXT("selection fill token"), Resolved.SelectionFill.Token, FName(TEXT("sub")));
			TestTrue(TEXT("border weight"), Resolved.Border.Weight == ESKKBLineWeight::Strong);
			TestEqual(TEXT("content"), Resolved.Content, FName(TEXT("sub")));
			TestEqual(TEXT("fill token"), Resolved.Fill.Token, FName(TEXT("accent")));
			TestFalse(TEXT("stripes"), Resolved.Stripes.bEnabled);
		});

		It("gives Active the Default look with the Active overrides and nothing of Focus", [this]()
		{
			const USKKBBox* Box = MakeBox();
			const FSKKBBoxLook Resolved = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Active);
			TestEqual(TEXT("fill token"), Resolved.Fill.Token, FName(TEXT("sub")));
			TestFalse(TEXT("selection fill"), Resolved.SelectionFill.bEnabled);
			TestTrue(TEXT("border weight"), Resolved.Border.Weight == ESKKBLineWeight::Regular);
			TestEqual(TEXT("content"), Resolved.Content, FName(TEXT("accent")));
		});

		It("gives Disabled the Default look with the Disabled overrides", [this]()
		{
			const USKKBBox* Box = MakeBox();
			const FSKKBBoxLook Resolved = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Disabled);
			TestTrue(TEXT("stripes"), Resolved.Stripes.bEnabled);
			TestEqual(TEXT("content"), Resolved.Content, FName(TEXT("sub")));
			TestEqual(TEXT("fill token"), Resolved.Fill.Token, FName(TEXT("accent")));
			TestTrue(TEXT("border weight"), Resolved.Border.Weight == ESKKBLineWeight::Regular);
			TestFalse(TEXT("selection fill"), Resolved.SelectionFill.bEnabled);
		});

		It("gives Disabled Focus the Disabled look with the Disabled Focus overrides and nothing of Focus", [this]()
		{
			const USKKBBox* Box = MakeBox();
			const FSKKBBoxLook Resolved = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::DisabledFocus);
			TestTrue(TEXT("border weight"), Resolved.Border.Weight == ESKKBLineWeight::Strong);
			TestEqual(TEXT("border token"), Resolved.Border.Token, FName(TEXT("accent")));
			TestTrue(TEXT("stripes from Disabled"), Resolved.Stripes.bEnabled);
			TestEqual(TEXT("content from Disabled"), Resolved.Content, FName(TEXT("sub")));
			TestFalse(TEXT("selection fill of Focus"), Resolved.SelectionFill.bEnabled);
		});

		It("gives a layer that is not ticked the layer of the level before, whatever it holds", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->States.Focus.Fill = MakeLayer(TEXT("sub"));
			Box->States.DisabledFocus.Stripes = FSKKBPlateLayer();
			const FSKKBBoxLook Focus = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Focus);
			TestEqual(TEXT("focus fill"), Focus.Fill.Token, FName(TEXT("accent")));
			const FSKKBBoxLook DisabledFocus = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::DisabledFocus);
			TestTrue(TEXT("disabled focus stripes are those of Disabled"), DisabledFocus.Stripes.bEnabled);
		});

		It("replaces the whole layer when it is ticked", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->States.Focus.Border = FSKKBPlateBorder();
			Box->States.Focus.Border.Weight = ESKKBLineWeight::Strong;
			const FSKKBBoxLook Focus = SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Focus);
			TestTrue(TEXT("token is the one of the override"), Focus.Border.Token.IsNone());
			TestFalse(TEXT("enabled is the one of the override"), Focus.Border.bEnabled);
		});

		It("overrides Visible and leaves the shape alone", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->Look.bVisible = false;
			Box->Look.bSlanted = true;
			Box->States.Disabled.bOverride_Visible = true;
			Box->States.Disabled.bVisible = true;
			TestFalse(TEXT("Default"), SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Default).bVisible);
			TestTrue(TEXT("Disabled"), SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Disabled).bVisible);
			TestTrue(TEXT("Disabled Focus inherits Disabled"), SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::DisabledFocus).bVisible);
			TestTrue(TEXT("slant"), SKKBBox::ResolveLook(Box->Look, Box->States, ESKKBUIState::Disabled).bSlanted);
		});
	});

	Describe("plate params", [this]()
	{
		It("takes the selection shape, angle and lead width from Shape.Selection, not from Motion", [this]()
		{
			USKKBStyleProfile* Profile = MakeProfile();
			const FSKKBPlateParams Wipe = SKKBPlate::Resolve(FSKKBBoxLook(), *Profile, WideSize, &GetTestColor);
			TestEqual(TEXT("wipe"), Wipe.Scalar(ESKKBPlateScalar::SelectionWipe), 1.f);
			TestEqual(TEXT("angle"), Wipe.Scalar(ESKKBPlateScalar::SelectionWipeAngleDeg), 35.f);
			TestEqual(TEXT("lead width"), Wipe.Scalar(ESKKBPlateScalar::SelectionLeadWidth), 21.f);

			Profile->Shape.Selection.Shape = ESKKBPlateSelectionShape::Circle;
			TestEqual(TEXT("circle"), SKKBPlate::Resolve(FSKKBBoxLook(), *Profile, WideSize, &GetTestColor).Scalar(ESKKBPlateScalar::SelectionWipe), 0.f);
		});

		It("takes the shape and the layers of the look, and the lengths from the style profile", [this]()
		{
			FSKKBBoxLook Look;
			Look.CornerShape = ESKKBPlateCornerShape::Round;
			Look.CornerSize = ESKKBCornerSize::Large;
			Look.Corners.bTopLeft = false;
			Look.bSlanted = true;
			Look.Border = MakeBorder(TEXT("accent"), ESKKBLineWeight::Strong);
			Look.Border.Opacity = 0.5f;
			Look.OuterGlow.Radius = 11.f;
			USKKBStyleProfile* Profile = MakeProfile();
			Profile->Shape.Corner.Large = 3.5f;
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Look, *Profile, WideSize, &GetTestColor);
			TestEqual(TEXT("corner cut"), Params.CornerCut, FVector4f(0.f, 3.5f, 3.5f, 3.5f));
			TestEqual(TEXT("roundness"), Params.Scalar(ESKKBPlateScalar::Roundness), 1.f);
			TestEqual(TEXT("slant"), Params.Scalar(ESKKBPlateScalar::SlantDeg), 10.f);
			TestEqual(TEXT("border thickness"), Params.Scalar(ESKKBPlateScalar::BorderThickness), 3.f);
			TestEqual(TEXT("offset x"), Params.Scalar(ESKKBPlateScalar::OffsetX), 6.f);
			TestEqual(TEXT("offset y"), Params.Scalar(ESKKBPlateScalar::OffsetY), 9.f);
			TestEqual(TEXT("outer glow radius"), Params.Scalar(ESKKBPlateScalar::OuterGlowRadius), 11.f);
			TestColor(TEXT("border"), Params.Color(ESKKBPlateColor::Border), FLinearColor(1.f, 0.2f, 0.f, 0.4f));
		});

		It("takes the look's offset instead of the style profile's when the look overrides it", [this]()
		{
			FSKKBBoxLook Look;
			Look.bOverrideOffsetDistance = true;
			Look.OffsetDistance = FVector2f(2.f, 3.f);
			const FSKKBPlateParams Params = SKKBPlate::Resolve(Look, *MakeProfile(), WideSize, &GetTestColor);
			TestEqual(TEXT("offset x"), Params.Scalar(ESKKBPlateScalar::OffsetX), 2.f);
			TestEqual(TEXT("offset y"), Params.Scalar(ESKKBPlateScalar::OffsetY), 3.f);
		});

		It("takes the bleed from ComputeBleed", [this]()
		{
			FSKKBBoxLook Look;
			Look.bSlanted = true;
			Look.OuterGlow.bEnabled = true;
			const USKKBStyleProfile* Profile = MakeProfile();
			TestEqual(TEXT("bleed"), SKKBPlate::Resolve(Look, *Profile, WideSize, &GetTestColor).Scalar(ESKKBPlateScalar::Bleed), SKKBPlate::ComputeBleed(Look, *Profile, WideSize));
			TestTrue(TEXT("bleed is not 0"), SKKBPlate::ComputeBleed(Look, *Profile, WideSize) > 0.f);
		});

		It("has a selection fill that is off at radius 0, so that it grows when a state turns it on", [this]()
		{
			FSKKBBoxLook Look;
			Look.SelectionFill.Radius = 1.f;
			TestEqual(TEXT("off"), SKKBPlate::Resolve(Look, *MakeProfile(), WideSize, &GetTestColor).Scalar(ESKKBPlateScalar::SelectionRadius), 0.f);
			Look.SelectionFill = MakeSelectionFill(TEXT("sub"), 0.4f);
			TestEqual(TEXT("on"), SKKBPlate::Resolve(Look, *MakeProfile(), WideSize, &GetTestColor).Scalar(ESKKBPlateScalar::SelectionRadius), 0.4f);
		});
	});

	Describe("bleed", [this]()
	{
		const auto GetBleed = [](const FSKKBBoxLook& Look) { return SKKBPlate::ComputeBleed(Look, *MakeProfile(), WideSize); };
		const float SlantOverhang = FMath::Tan(FMath::DegreesToRadians(10.f)) * 20.f;
		const float BracketsExtent = 5.76f + 2.f + 17.f + 0.06f * 100.f;

		const auto MakeBracketsLook = []()
		{
			FSKKBBoxLook Look;
			Look.Brackets.bEnabled = true;
			Look.Brackets.Offset = 5.76f;
			Look.Brackets.Thickness = 2.f;
			Look.Brackets.ArmLength = 17.f;
			Look.Brackets.Scale = 1.06f;
			return Look;
		};

		It("is 0 for a plate with no layer that draws outside it and no slant", [this, GetBleed]()
		{
			FSKKBBoxLook Look;
			Look.OuterGlow.Radius = 50.f;
			Look.Brackets.bEnabled = false;
			TestEqual(TEXT("bleed"), GetBleed(Look), 0.f);
		});

		It("covers the overhang of the slant, which grows with the height of the plate", [this, GetBleed, SlantOverhang]()
		{
			FSKKBBoxLook Look;
			Look.bSlanted = true;
			TestEqual(TEXT("bleed at 40 high"), GetBleed(Look), SlantOverhang, 1e-4f);
			TestEqual(TEXT("bleed at 80 high"), SKKBPlate::ComputeBleed(Look, *MakeProfile(), FVector2D(200., 80.)), SlantOverhang * 2.f, 1e-4f);
		});

		It("covers the offset of the style profile when the offset layer is on", [this, GetBleed]()
		{
			FSKKBBoxLook Look;
			Look.Offset.bEnabled = true;
			TestEqual(TEXT("bleed"), GetBleed(Look), 9.f);
		});

		It("covers the look's offset when the look overrides it", [this, GetBleed]()
		{
			FSKKBBoxLook Look;
			Look.Offset.bEnabled = true;
			Look.bOverrideOffsetDistance = true;
			Look.OffsetDistance = FVector2f(2.f, -3.f);
			TestEqual(TEXT("bleed"), GetBleed(Look), 3.f);
		});

		It("covers the radius of the outer glow when it is on", [this, GetBleed]()
		{
			FSKKBBoxLook Look;
			Look.OuterGlow.bEnabled = true;
			Look.OuterGlow.Radius = 11.52f;
			TestEqual(TEXT("bleed"), GetBleed(Look), 11.52f);
		});

		It("covers the offset, thickness, arm and scale of the brackets when they are on", [this, GetBleed, BracketsExtent, MakeBracketsLook]()
		{
			TestEqual(TEXT("bleed"), GetBleed(MakeBracketsLook()), BracketsExtent, 1e-3f);
		});

		It("adds the largest layer to the slant", [this, GetBleed, SlantOverhang, BracketsExtent, MakeBracketsLook]()
		{
			FSKKBBoxLook Look = MakeBracketsLook();
			Look.bSlanted = true;
			Look.Offset.bEnabled = true;
			Look.OuterGlow.bEnabled = true;
			Look.OuterGlow.Radius = 11.52f;
			TestEqual(TEXT("bleed"), GetBleed(Look), SlantOverhang + BracketsExtent, 1e-3f);
		});
	});

	Describe("size and shear", [this]()
	{
		It("sizes to the child plus the padding", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->Padding = FMargin(10.f, 4.f, 6.f, 8.f);
			USizeBox* Child = NewObject<USizeBox>(GetTransientPackage());
			Child->SetWidthOverride(100.f);
			Child->SetHeightOverride(40.f);
			Box->SetContent(Child);

			const TSharedRef<SWidget> Widget = Box->TakeWidget();
			Widget->SlatePrepass(1.f);
			TestEqual(TEXT("desired size"), FVector2D(Widget->GetDesiredSize()), FVector2D(116., 52.));
		});

		It("leans the child against the slant of the style profile when the look is slanted, and clears the shear when it is not", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			ProfileGuard.Profile->Shape.SlantDeg = 10.f;
			USKKBBox* Box = MakeBox();
			Box->Look.bSlanted = true;
			USizeBox* Child = NewObject<USizeBox>(GetTransientPackage());
			Box->SetContent(Child);
			TestEqual(TEXT("shear with a slanted look"), Child->GetRenderTransform().Shear, FVector2D(-10., 0.));

			Box->Look.bSlanted = false;
			Box->SynchronizeProperties();
			TestEqual(TEXT("shear with a look that is not slanted"), Child->GetRenderTransform().Shear, FVector2D::ZeroVector);
		});
	});

	Describe("state", [this]()
	{
		It("shows the Default look when no state was set", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			SetTestShape(*ProfileGuard.Profile);
			FSKKBMotionProfileTestGuard MotionGuard;
			USKKBBox* Box = MakeBox();
			Box->SynchronizeProperties();
			TestTrue(TEXT("state"), Box->GetState() == ESKKBUIState::Default);
			TestColor(TEXT("fill"), Box->GetParams().Color(ESKKBPlateColor::Fill), Orange);
			TestEqual(TEXT("border thickness"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 1.f);
			TestColor(TEXT("content"), Box->GetContentColor(), Orange);
		});

		It("shows a state at once with SnapToState", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			SetTestShape(*ProfileGuard.Profile);
			FSKKBMotionProfileTestGuard MotionGuard;
			USKKBBox* Box = MakeBox();
			Box->SnapToState(ESKKBUIState::Default);
			Box->SnapToState(ESKKBUIState::Focus);
			TestTrue(TEXT("state"), Box->GetState() == ESKKBUIState::Focus);
			TestEqual(TEXT("border thickness"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 3.f);
			TestEqual(TEXT("selection radius"), Box->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f);
			TestColor(TEXT("content"), Box->GetContentColor(), Azure);
		});

		It("blends to the next state over the duration of the transition, and eases the selection radius over its own duration and curve", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			SetTestShape(*ProfileGuard.Profile);
			FSKKBMotionProfileTestGuard MotionGuard;
			MotionGuard.Profile->Duration.Fast = 0.2f;
			MotionGuard.Profile->Duration.Medium = 0.4f;
			USKKBBox* Box = MakeBox();
			Box->SnapToState(ESKKBUIState::Default);
			Box->SetState(ESKKBUIState::Focus);
			TestTrue(TEXT("state"), Box->GetState() == ESKKBUIState::Focus);
			TestEqual(TEXT("border thickness at 0"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 1.f);
			TestEqual(TEXT("selection radius at 0"), Box->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 0.f);

			Box->Advance(0.1f);
			TestEqual(TEXT("border thickness halfway"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 2.f, 1e-4f);
			TestColor(TEXT("content halfway"), Box->GetContentColor(), HalfWay);
			TestEqual(TEXT("selection radius at a quarter"), Box->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f - FMath::Cube(0.75f), 1e-4f);

			Box->Advance(0.1f);
			TestEqual(TEXT("border thickness at the end"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 3.f, 1e-4f);
			TestEqual(TEXT("selection radius at a half"), Box->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 0.875f, 1e-4f);

			Box->Advance(1.f);
			TestEqual(TEXT("selection radius at the end"), Box->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius), 1.f);
		});

		It("eases every value with the easing of the transition", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			SetTestShape(*ProfileGuard.Profile);
			FSKKBMotionProfileTestGuard MotionGuard;
			MotionGuard.Profile->Duration.Fast = 0.2f;
			USKKBBox* Box = MakeBox();
			Box->Transition.Easing = ESKKBEasingToken::Out;
			Box->SnapToState(ESKKBUIState::Default);
			Box->SetState(ESKKBUIState::Focus);
			Box->Advance(0.05f);
			TestEqual(TEXT("border thickness at a quarter"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 1.f + 2.f * (1.f - FMath::Cube(0.75f)), 1e-4f);
		});

		It("takes the override of the seconds before the token of the transition", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			SetTestShape(*ProfileGuard.Profile);
			FSKKBMotionProfileTestGuard MotionGuard;
			USKKBBox* Box = MakeBox();
			Box->Transition.bOverrideSeconds = true;
			Box->Transition.OverrideSeconds = 0.05f;
			Box->SnapToState(ESKKBUIState::Default);
			Box->SetState(ESKKBUIState::Focus);
			Box->Advance(0.025f);
			TestEqual(TEXT("border thickness halfway"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 2.f, 1e-4f);
			Box->Advance(0.025f);
			TestEqual(TEXT("border thickness at the end"), Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness), 3.f, 1e-4f);
		});

		It("starts the next transition from what it shows, so that no parameter jumps, and goes back to the look of the state", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			SetTestShape(*ProfileGuard.Profile);
			FSKKBMotionProfileTestGuard MotionGuard;
			MotionGuard.Profile->Duration.Fast = 0.2f;
			MotionGuard.Profile->Duration.Medium = 0.4f;
			USKKBBox* Box = MakeBox();
			Box->SnapToState(ESKKBUIState::Default);
			Box->SetState(ESKKBUIState::Focus);
			Box->Advance(0.1f);

			const FSKKBPlateParams Shown = Box->GetParams();
			const FLinearColor ShownContent = Box->GetContentColor();
			Box->SetState(ESKKBUIState::Default);
			TestSameParams(TEXT("right after the interruption"), Box->GetParams(), Shown);
			TestColor(TEXT("content right after the interruption"), Box->GetContentColor(), ShownContent);

			float LastThickness = Shown.Scalar(ESKKBPlateScalar::BorderThickness);
			float LastRadius = Shown.Scalar(ESKKBPlateScalar::SelectionRadius);
			for (int32 Frame = 1; Frame <= 30; ++Frame)
			{
				Box->Advance(1.f / 60.f);
				const float Thickness = Box->GetParams().Scalar(ESKKBPlateScalar::BorderThickness);
				const float Radius = Box->GetParams().Scalar(ESKKBPlateScalar::SelectionRadius);
				TestTrue(*FString::Printf(TEXT("frame %d: the thickness goes down"), Frame), Thickness <= LastThickness + 1e-5f);
				TestTrue(*FString::Printf(TEXT("frame %d: the radius goes down"), Frame), Radius <= LastRadius + 1e-5f);
				LastThickness = Thickness;
				LastRadius = Radius;
			}
			TestEqual(TEXT("border thickness at the end"), LastThickness, 1.f, 1e-4f);
			TestEqual(TEXT("selection radius at the end"), LastRadius, 0.f, 1e-4f);
			TestColor(TEXT("content at the end"), Box->GetContentColor(), Orange);
		});

		It("collapses while the look of the state does not show, and restores the visibility it had", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			FSKKBMotionProfileTestGuard MotionGuard;
			USKKBBox* Box = MakeBox();
			Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Box->Look.bVisible = false;
			Box->States.Disabled.bOverride_Visible = true;
			Box->States.Disabled.bVisible = true;

			Box->SnapToState(ESKKBUIState::Default);
			TestTrue(TEXT("Default"), Box->GetVisibility() == ESlateVisibility::Collapsed);
			Box->SetState(ESKKBUIState::Disabled);
			TestTrue(TEXT("Disabled"), Box->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
			Box->SetState(ESKKBUIState::DisabledFocus);
			TestTrue(TEXT("Disabled Focus"), Box->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
			Box->SetState(ESKKBUIState::Default);
			TestTrue(TEXT("Default again"), Box->GetVisibility() == ESlateVisibility::Collapsed);
		});
	});

#if WITH_EDITOR
	Describe("override start value", [this]()
	{
		It("copies the level before when an override is ticked", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->States.Focus.bOverride_Fill = true;
			SKKBBox::SeedOverride(Box->Look, Box->States, ESKKBUIState::Focus, GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Fill));
			TestTrue(TEXT("enabled"), Box->States.Focus.Fill.bEnabled);
			TestEqual(TEXT("token"), Box->States.Focus.Fill.Token, FName(TEXT("accent")));
		});

		It("keeps a value the user entered", [this]()
		{
			USKKBBox* Box = MakeBox();
			SKKBBox::SeedOverride(Box->Look, Box->States, ESKKBUIState::Focus, GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Border));
			TestEqual(TEXT("token"), Box->States.Focus.Border.Token, FName(TEXT("sub")));
			TestTrue(TEXT("weight"), Box->States.Focus.Border.Weight == ESKKBLineWeight::Strong);
		});

		It("leaves an override that is not ticked alone", [this]()
		{
			USKKBBox* Box = MakeBox();
			SKKBBox::SeedOverride(Box->Look, Box->States, ESKKBUIState::Focus, GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Fill));
			TestFalse(TEXT("enabled"), Box->States.Focus.Fill.bEnabled);
		});

		It("copies the Disabled look for Disabled Focus", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->States.DisabledFocus.bOverride_Stripes = true;
			Box->States.DisabledFocus.bOverride_Content = true;
			SKKBBox::SeedOverride(Box->Look, Box->States, ESKKBUIState::DisabledFocus, GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Stripes));
			SKKBBox::SeedOverride(Box->Look, Box->States, ESKKBUIState::DisabledFocus, GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Content));
			TestTrue(TEXT("stripes of Disabled"), Box->States.DisabledFocus.Stripes.bEnabled);
			TestEqual(TEXT("content of Disabled"), Box->States.DisabledFocus.Content, FName(TEXT("sub")));
		});

		It("copies Visible", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->Look.bVisible = false;
			Box->States.Active.bOverride_Visible = true;
			SKKBBox::SeedOverride(Box->Look, Box->States, ESKKBUIState::Active, GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Visible));
			TestFalse(TEXT("visible"), Box->States.Active.bVisible);
		});

		It("runs when the details panel ticks an override of a state", [this]()
		{
			USKKBBox* Box = MakeBox();
			Box->States.Active.bOverride_Border = true;

			FProperty* Flag = FSKKBBoxStateOverride::StaticStruct()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(FSKKBBoxStateOverride, bOverride_Border));
			FEditPropertyChain Chain;
			Chain.AddTail(USKKBBox::StaticClass()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(USKKBBox, States)));
			Chain.AddTail(FSKKBBoxStates::StaticStruct()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(FSKKBBoxStates, Active)));
			Chain.AddTail(Flag);
			FPropertyChangedEvent Event(Flag, EPropertyChangeType::ValueSet);
			FPropertyChangedChainEvent ChainEvent(Chain, Event);
			Box->PostEditChangeChainProperty(ChainEvent);

			TestEqual(TEXT("token"), Box->States.Active.Border.Token, FName(TEXT("accent")));
		});
	});
#endif
}

#endif
