#include "Misc/AutomationTest.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/Tests/SKKBHeroButtonWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBHeroButtonWidgetTest
{
	USKKBHeroButtonWidgetTestDouble* MakeHero()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = NewObject<USKKBHeroButtonWidgetTestDouble>(GetTransientPackage());
		Hero->Assemble();
		Hero->RunInitialized();
		Hero->RunPreConstruct();
		Hero->RunConstruct();
		return Hero;
	}

	float ReadScalar(const UMaterialInstanceDynamic& Material, const TCHAR* Name)
	{
		float Value = -1.f;
		Material.GetScalarParameterValue(FName(Name), Value);
		return Value;
	}
}

BEGIN_DEFINE_SPEC(FSKKBHeroButtonWidgetSpec, "SKKB.HeroButton",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;
END_DEFINE_SPEC(FSKKBHeroButtonWidgetSpec)

void FSKKBHeroButtonWidgetSpec::Define()
{
	using namespace SKKBHeroButtonWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
		MotionGuard = MakeUnique<FSKKBMotionProfileTestGuard>();
	});

	AfterEach([this]()
	{
		MotionGuard.Reset();
		ProfileGuard.Reset();
	});

	It("writes the progress to the Progress scalar of the fill ring material", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = MakeHero();
		Hero->SetFill(0.25f);
		TestEqual(TEXT("progress"), ReadScalar(*Hero->RingMaterial, TEXT("Progress")), 0.25f);
		Hero->SetFill(1.f);
		TestEqual(TEXT("progress"), ReadScalar(*Hero->RingMaterial, TEXT("Progress")), 1.f);
	});

	It("writes the ring thickness to the Thickness scalar at pre-construct", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = NewObject<USKKBHeroButtonWidgetTestDouble>(GetTransientPackage());
		Hero->Assemble();
		Hero->RingThickness = 0.35f;
		Hero->RunInitialized();
		Hero->RunPreConstruct();
		TestEqual(TEXT("thickness"), ReadScalar(*Hero->RingMaterial, TEXT("Thickness")), 0.35f);
	});

	It("writes the token colours at pre-construct, which is all the designer runs", [this]()
	{
		const FLinearColor Pink(1.f, 0.1f, 0.5f, 1.f);
		ProfileGuard->Profile->DefaultPalette->Swatches.Pop = Pink;
		USKKBHeroButtonWidgetTestDouble* Hero = NewObject<USKKBHeroButtonWidgetTestDouble>(GetTransientPackage());
		Hero->Assemble();
		Hero->RunPreConstruct();

		TestTrue(TEXT("chevrons"), Hero->Img_Chevrons->GetColorAndOpacity().Equals(Pink, 1e-4f));
		FLinearColor Bar = FLinearColor::Black;
		Hero->RingMaterial->GetVectorParameterValue(FName(TEXT("BarColor")), Bar);
		TestTrue(TEXT("ring bar"), Bar.Equals(Pink, 1e-4f));
	});

#if WITH_METADATA
	It("offers the palette names for both tokens", [this]()
	{
		const UClass* HeroClass = USKKBHeroButtonWidget::StaticClass();
		for (const FName TokenProperty : { GET_MEMBER_NAME_CHECKED(USKKBHeroButtonWidget, RingColorToken), GET_MEMBER_NAME_CHECKED(USKKBHeroButtonWidget, ChevronColorToken) })
		{
			const FString Options = HeroClass->FindPropertyByName(TokenProperty)->GetMetaData(TEXT("GetOptions"));
			TestNotNull(*FString::Printf(TEXT("options function of %s"), *TokenProperty.ToString()), Options.IsEmpty() ? nullptr : HeroClass->FindFunctionByName(*Options));
		}
	});
#endif

	It("does nothing without a fill ring", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = MakeHero();
		Hero->Img_FillRing = nullptr;
		Hero->SetFill(0.5f);
		Hero->ApplyTheme();
		TestTrue(TEXT("no crash"), true);
	});

	It("shows the chevrons and the underline only with accents", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Main = MakeHero();
		Main->RunPreConstruct();
		TestTrue(TEXT("underline by default"), Main->Box->Look.Underline.bEnabled);
		TestNotEqual(TEXT("chevrons by default"), Main->Img_Chevrons->GetVisibility(), ESlateVisibility::Collapsed);

		USKKBHeroButtonWidgetTestDouble* Plain = MakeHero();
		Plain->bShowAccents = false;
		Plain->RunPreConstruct();
		TestFalse(TEXT("no underline"), Plain->Box->Look.Underline.bEnabled);
		TestEqual(TEXT("no chevrons"), Plain->Img_Chevrons->GetVisibility(), ESlateVisibility::Collapsed);
	});

	It("nudges the chevrons to the right while the button has focus, and back when it has not", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = MakeHero();
		Hero->ChevronNudgeDistance = 9.f;
		Hero->ChevronNudgeSpeed = 10.f;
		Hero->RunTick(1.f);
		TestEqual(TEXT("idle offset"), Hero->GetChevronOffset(), 0.f);

		Hero->EnterFocusPath();
		Hero->RunTick(1.f);
		TestEqual(TEXT("focused offset"), Hero->GetChevronOffset(), 9.f, 1e-3f);
		TestEqual(TEXT("chevron translation"), Hero->Img_Chevrons->GetRenderTransform().Translation.X, 9.);

		Hero->LeaveFocusPath();
		Hero->RunTick(1.f);
		TestEqual(TEXT("unfocused offset"), Hero->GetChevronOffset(), 0.f, 1e-3f);
	});

	It("moves the chevrons by the interpolation speed each tick", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = MakeHero();
		Hero->ChevronNudgeDistance = 10.f;
		Hero->ChevronNudgeSpeed = 5.f;
		Hero->EnterFocusPath();
		Hero->RunTick(0.1f);
		TestEqual(TEXT("half way"), Hero->GetChevronOffset(), 5.f, 1e-3f);
	});

	It("keeps the chevrons nudged while the button is pressed", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = MakeHero();
		Hero->ChevronNudgeDistance = 9.f;
		Hero->ChevronNudgeSpeed = 10.f;
		Hero->EnterFocusPath();
		Hero->Hit->OnPressed.Broadcast();
		Hero->RunTick(1.f);
		TestEqual(TEXT("pressed offset"), Hero->GetChevronOffset(), 9.f, 1e-3f);
	});

	It("does not nudge while the button is disabled and focused", [this]()
	{
		USKKBHeroButtonWidgetTestDouble* Hero = MakeHero();
		Hero->SetDisabled(true);
		Hero->EnterFocusPath();
		Hero->RunTick(1.f);
		TestEqual(TEXT("offset"), Hero->GetChevronOffset(), 0.f);
	});
}

#endif
