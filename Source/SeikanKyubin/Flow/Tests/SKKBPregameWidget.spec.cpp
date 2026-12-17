#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Engine/World.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flow/Tests/SKKBPregameWidgetTestDouble.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBPregameWidgetTest
{
	USKKBPregameWidgetTestDouble* MakePregame(UObject* Outer = GetTransientPackage())
	{
		USKKBPregameWidgetTestDouble* Pregame = NewObject<USKKBPregameWidgetTestDouble>(Outer);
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

		It("requests View Transition once when the director starts the transition", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			AViewFlowDirector* Director = World->SpawnActor<AViewFlowDirector>();
			UViewFlowAsset* Flow = NewObject<UViewFlowAsset>(GetTransientPackage());
			Flow->Views.AddDefaulted_GetRef().Id = TEXT("pregame");
			Flow->Views.AddDefaulted_GetRef().Id = TEXT("gameplay");
			Director->Flow = Flow;
			Director->Snap(TEXT("pregame"));

			USKKBPregameWidgetTestDouble* Pregame = MakePregame(World);
			Pregame->RunConstruct();
			TArray<ESKKBUISound> Requested;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requested](ESKKBUISound Event)
			{
				Requested.Add(Event);
			});
			Pregame->Btn_Start->OnClicked.Broadcast();
			Pregame->Btn_Start->OnClicked.Broadcast();
			SKKBUISound::OnRequested().Remove(Handle);

			TestTrue(TEXT("transitioning"), Director->IsTransitioning());
			TestEqual(TEXT("View Transition requests"), Requested.FilterByPredicate([](ESKKBUISound Event)
			{
				return Event == ESKKBUISound::ViewTransition;
			}).Num(), 1);
		});
	});

	Describe("reveal", [this]()
	{
		It("writes the reveal to the left content, the right content and the buttons", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			IViewFlowRevealable::Execute_SetFlowReveal(Pregame, 0.5f, false);
			TestEqual(TEXT("left opacity"), Pregame->LeftContent->GetRenderOpacity(), 0.875f, 1e-4f);
			TestEqual(TEXT("right opacity"), Pregame->RightContent->GetRenderOpacity(), 0.875f, 1e-4f);
			TestEqual(TEXT("buttons opacity"), Pregame->Buttons->GetRenderOpacity(), 0.875f, 1e-4f);
		});
	});

	Describe("navigation rules", [this]()
	{
		const auto TestRule = [this](const TCHAR* What, const FWidgetNavigationData& Data, EUINavigationRule Rule, const UWidget* Target)
		{
			TestTrue(What, Data.Rule == Rule && Data.Widget.Get() == Target);
		};

		It("goes up from Start to the row and down from the row to Start", [this, TestRule]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			UButton* RowHit = Pregame->GetRow()->Hit;
			TestRule(TEXT("Start up"), Pregame->Btn_Start->GetHit()->Navigation->Up, EUINavigationRule::Explicit, RowHit);
			TestRule(TEXT("row down"), RowHit->Navigation->Down, EUINavigationRule::Explicit, Pregame->Btn_Start->GetHit());
		});

		It("goes up from the inversion row to the round time row, which stops up", [this, TestRule]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			UButton* InvertHit = Pregame->GetRow()->Hit;
			UButton* RoundTimeHit = Pregame->GetRoundTimeRow()->Hit;
			TestRule(TEXT("inversion up"), InvertHit->Navigation->Up, EUINavigationRule::Explicit, RoundTimeHit);
			TestRule(TEXT("round time down"), RoundTimeHit->Navigation->Down, EUINavigationRule::Explicit, InvertHit);
			TestRule(TEXT("round time up"), RoundTimeHit->Navigation->Up, EUINavigationRule::Stop, nullptr);
		});

		It("stops left and right on Start and Back", [this, TestRule]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			const UWidgetNavigation* Start = Pregame->Btn_Start->GetHit()->Navigation;
			const UWidgetNavigation* Back = Pregame->Btn_Back->GetHit()->Navigation;
			TestRule(TEXT("Start left"), Start->Left, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Start right"), Start->Right, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Back left"), Back->Left, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Back right"), Back->Right, EUINavigationRule::Stop, nullptr);
		});

		It("keeps the left and right steps of the row", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			const UWidgetNavigation* Row = Pregame->GetRow()->Hit->Navigation;
			TestTrue(TEXT("left"), Row->Left.Rule == EUINavigationRule::Custom);
			TestTrue(TEXT("right"), Row->Right.Rule == EUINavigationRule::Custom);
		});
	});

	Describe("round time row", [this]()
	{
		It("shows 3 minutes by default and saves the time the player picks", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			TestEqual(TEXT("3 minutes"), Pregame->GetRoundTimeRow()->SelectedIndex, 1);
			Pregame->GetRoundTimeRow()->GetOption(2)->Btn_Hit->OnClicked.Broadcast();
			TestEqual(TEXT("saved"), Pregame->RoundTimeSettings->GetMinutes(), 5);
		});

		It("reads the time again when the panel starts to show", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			Pregame->RoundTimeSettings->SetMinutes(1);
			IViewFlowRevealable::Execute_SetFlowReveal(Pregame, 0.2f, false);
			TestEqual(TEXT("the time another screen saved"), Pregame->GetRoundTimeRow()->SelectedIndex, 0);
		});
	});

	Describe("inversion row", [this]()
	{
		It("shows the saved inversion when the pregame is constructed", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			TestEqual(TEXT("not inverted"), Pregame->GetRow()->SelectedIndex, USKKBPregameWidget::NormalOptionIndex);

			USKKBPregameWidgetTestDouble* Inverted = MakePregame();
			Inverted->Settings->SetInvertPitch(true);
			Inverted->RunConstruct();
			TestEqual(TEXT("inverted"), Inverted->GetRow()->SelectedIndex, USKKBPregameWidget::InvertedOptionIndex);
		});

		It("saves the inversion the player picks", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			Pregame->GetRow()->GetOption(USKKBPregameWidget::InvertedOptionIndex)->Btn_Hit->OnClicked.Broadcast();
			TestTrue(TEXT("inverted"), Pregame->Settings->IsPitchInverted());
			Pregame->GetRow()->GetOption(USKKBPregameWidget::NormalOptionIndex)->Btn_Hit->OnClicked.Broadcast();
			TestFalse(TEXT("normal"), Pregame->Settings->IsPitchInverted());
		});

		It("does not write the setting when it only shows it", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->Settings->SetInvertPitch(true);
			Pregame->RunConstruct();
			TestTrue(TEXT("still inverted"), Pregame->Settings->IsPitchInverted());
		});

		It("reads the setting again each time the panel starts to show", [this]()
		{
			USKKBPregameWidgetTestDouble* Pregame = MakePregame();
			Pregame->RunConstruct();
			Pregame->Settings->SetInvertPitch(true);
			IViewFlowRevealable::Execute_SetFlowReveal(Pregame, 0.f, false);
			TestEqual(TEXT("hidden"), Pregame->GetRow()->SelectedIndex, USKKBPregameWidget::NormalOptionIndex);
			IViewFlowRevealable::Execute_SetFlowReveal(Pregame, 0.2f, false);
			TestEqual(TEXT("starts to show"), Pregame->GetRow()->SelectedIndex, USKKBPregameWidget::InvertedOptionIndex);

			Pregame->Settings->SetInvertPitch(false);
			IViewFlowRevealable::Execute_SetFlowReveal(Pregame, 0.6f, false);
			TestEqual(TEXT("while showing"), Pregame->GetRow()->SelectedIndex, USKKBPregameWidget::InvertedOptionIndex);
		});
	});
}

#endif
