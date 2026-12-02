#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Flow/Tests/SKKBMainMenuWidgetTestDouble.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Button/Tests/SKKBHeroButtonWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBMainMenuWidgetTest
{
	USKKBMainMenuWidgetTestDouble* MakeMenu()
	{
		USKKBMainMenuWidgetTestDouble* Menu = NewObject<USKKBMainMenuWidgetTestDouble>(GetTransientPackage());
		Menu->Assemble();
		return Menu;
	}

	USKKBHeroButtonWidgetTestDouble& Hero(USKKBMainMenuWidgetTestDouble& Menu)
	{
		return *CastChecked<USKKBHeroButtonWidgetTestDouble>(Menu.Btn_Start);
	}

	float ReadProgress(USKKBMainMenuWidgetTestDouble& Menu)
	{
		float Value = -1.f;
		Hero(Menu).RingMaterial->GetScalarParameterValue(TEXT("Progress"), Value);
		return Value;
	}
}

BEGIN_DEFINE_SPEC(FSKKBMainMenuWidgetSpec, "SKKB.MainMenu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;
END_DEFINE_SPEC(FSKKBMainMenuWidgetSpec)

void FSKKBMainMenuWidgetSpec::Define()
{
	using namespace SKKBMainMenuWidgetTest;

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

	Describe("default focus", [this]()
	{
		It("is the hit button of Start", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			UWidget* Focus = IViewFlowRevealable::Execute_GetFlowDefaultFocus(Menu);
			TestTrue(TEXT("Start's hit button"), Focus == Menu->Btn_Start->GetHit());
			TestNotNull(TEXT("not none"), Focus);
		});
	});

	Describe("construct", [this]()
	{
		It("sets an explicit Down rule from the hit button of Start to the hit button of Tutorial", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			const UWidgetNavigation* Navigation = Menu->Btn_Start->GetHit()->Navigation;
			TestNotNull(TEXT("navigation"), Navigation);
			if (Navigation)
			{
				TestTrue(TEXT("rule"), Navigation->Down.Rule == EUINavigationRule::Explicit);
				TestTrue(TEXT("target"), Navigation->Down.Widget.Get() == Menu->Btn_Tutorial->GetHit());
			}
		});

		It("binds the click of Start and no click of a tile", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			TestTrue(TEXT("Start is bound"), Menu->StartClickIsBound());
			for (USKKBButtonWidget* Tile : TArray<USKKBButtonWidget*>{ Menu->Btn_Tutorial, Menu->Btn_Data, Menu->Btn_Setting, Menu->Btn_Exit })
			{
				TestFalse(*FString::Printf(TEXT("%s is unbound"), *Tile->GetName()), Tile->OnClicked.IsBound());
			}
		});

		It("keeps ActionView at pregame by default", [this]()
		{
			TestEqual(TEXT("action view"), MakeMenu()->ActionView, FName(TEXT("pregame")));
		});
	});

	Describe("fill cue", [this]()
	{
		It("fills the ring of Start for the target start", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Hero(*Menu).RunConstruct();
			IViewFlowRevealable::Execute_SetFlowFill(Menu, TEXT("start"), 0.6f);
			TestEqual(TEXT("progress"), ReadProgress(*Menu), 0.6f);
		});

		It("ignores any other target", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Hero(*Menu).RunConstruct();
			IViewFlowRevealable::Execute_SetFlowFill(Menu, TEXT("start"), 0.6f);
			IViewFlowRevealable::Execute_SetFlowFill(Menu, TEXT("other"), 0.1f);
			TestEqual(TEXT("progress"), ReadProgress(*Menu), 0.6f);
		});
	});

	Describe("reveal", [this]()
	{
		It("writes the reveal to TiltContent", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			IViewFlowRevealable::Execute_SetFlowReveal(Menu, 0.5f, false);
			TestEqual(TEXT("content opacity"), Menu->TiltContent->GetRenderOpacity(), 0.875f, 1e-4f);
		});
	});
}

#endif
