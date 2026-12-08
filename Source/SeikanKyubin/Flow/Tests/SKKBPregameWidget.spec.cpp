#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Flow/Tests/SKKBPregameWidgetTestDouble.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBPregameWidgetTest
{
	USKKBPregameWidgetTestDouble* MakePregame()
	{
		USKKBPregameWidgetTestDouble* Pregame = NewObject<USKKBPregameWidgetTestDouble>(GetTransientPackage());
		Pregame->Assemble();
		return Pregame;
	}
}

BEGIN_DEFINE_SPEC(FSKKBPregameWidgetSpec, "SKKB.Pregame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;
END_DEFINE_SPEC(FSKKBPregameWidgetSpec)

void FSKKBPregameWidgetSpec::Define()
{
	using namespace SKKBPregameWidgetTest;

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
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			UWidget* Focus = IViewFlowRevealable::Execute_GetFlowDefaultFocus(Pregame);
			TestNotNull(TEXT("not none"), Focus);
			TestTrue(TEXT("Start's hit button"), Focus == Pregame->Btn_Start->GetHit());
		});
	});

	Describe("views", [this]()
	{
		It("sends Start to gameplay and Back to main by default", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			TestEqual(TEXT("action view"), Pregame->ActionView, FName(TEXT("gameplay")));
			TestEqual(TEXT("back view"), Pregame->BackView, FName(TEXT("main")));
		});
	});

	Describe("construct", [this]()
	{
		It("binds the click of Start and the click of Back", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			TestTrue(TEXT("Start is bound"), Pregame->StartClickIsBound());
			TestTrue(TEXT("Back is bound"), Pregame->BackClickIsBound());
		});

		It("sets an explicit Down rule from Start to Back", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			const UWidgetNavigation* Navigation = Pregame->Btn_Start->GetHit()->Navigation;
			TestNotNull(TEXT("navigation"), Navigation);
			if (Navigation)
			{
				TestTrue(TEXT("rule"), Navigation->Down.Rule == EUINavigationRule::Explicit);
				TestTrue(TEXT("target"), Navigation->Down.Widget.Get() == Pregame->Btn_Back->GetHit());
			}
		});

		It("sets an explicit Up rule from Back to Start", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			const UWidgetNavigation* Navigation = Pregame->Btn_Back->GetHit()->Navigation;
			TestNotNull(TEXT("navigation"), Navigation);
			if (Navigation)
			{
				TestTrue(TEXT("rule"), Navigation->Up.Rule == EUINavigationRule::Explicit);
				TestTrue(TEXT("target"), Navigation->Up.Widget.Get() == Pregame->Btn_Start->GetHit());
			}
		});
	});

	Describe("sound", [this]()
	{
		It("requests no View Transition when the director refuses the view", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			TArray<ESKKBUISound> Requested;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requested](ESKKBUISound Event)
			{
				Requested.Add(Event);
			});
			Pregame->Btn_Start->OnClicked.Broadcast();
			Pregame->Btn_Back->OnClicked.Broadcast();
			SKKBUISound::OnRequested().Remove(Handle);

			TestFalse(TEXT("View Transition requested"), Requested.Contains(ESKKBUISound::ViewTransition));
		});
	});

	Describe("reveal", [this]()
	{
		It("writes the reveal to Content", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			IViewFlowRevealable::Execute_SetFlowReveal(Pregame, 0.5f, false);
			TestEqual(TEXT("content opacity"), Pregame->Content->GetRenderOpacity(), 0.875f, 1e-4f);
		});
	});
}

#endif
