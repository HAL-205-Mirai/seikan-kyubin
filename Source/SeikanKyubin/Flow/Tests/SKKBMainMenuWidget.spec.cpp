#include "Misc/AutomationTest.h"
#include "UI/Sound/SKKBUISoundProfile.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "GeneralProjectSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Flow/Tests/SKKBMainMenuWidgetTestDouble.h"
#include "Flow/Tests/SKKBCreditPanelWidgetTestDouble.h"
#include "Flow/Tests/SKKBSettingsPanelWidgetTestDouble.h"
#include "Audio/SKKBAudioSettings.h"
#include "UI/Components/SKKBSettingLevelRowWidget.h"
#include "UI/Components/SKKBSettingRowWidget.h"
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

		It("is the focus of the settings page while it is shown", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->FinishPageFade();
			TestTrue(TEXT("first row of the settings page"), IViewFlowRevealable::Execute_GetFlowDefaultFocus(Menu) == Menu->GetPanel()->Row_Fullscreen->GetHit());
		});
	});

	Describe("construct", [this]()
	{
		It("moves Start, Setting, Credit and Exit in a ring, with the row of Credit and Exit side by side", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			UButton* Start = Menu->Btn_Start->GetHit();
			UButton* Setting = Menu->Btn_Setting->GetHit();
			UButton* Credit = Menu->Btn_Credit->GetHit();
			UButton* Exit = Menu->Btn_Exit->GetHit();
			const auto ExpectExplicit = [this](UButton* From, EUINavigation Direction, UButton* To, const TCHAR* What)
			{
				const UWidgetNavigation* Navigation = From->Navigation;
				if (!TestNotNull(What, Navigation))
				{
					return;
				}
				const FWidgetNavigationData& Data = Direction == EUINavigation::Up ? Navigation->Up : Navigation->Down;
				TestTrue(What, Data.Rule == EUINavigationRule::Explicit && Data.Widget.Get() == To);
			};
			const auto ExpectLeftRight = [this](UButton* From, UButton* To, const TCHAR* What)
			{
				TestTrue(What, From->Navigation && From->Navigation->Left.Rule == EUINavigationRule::Explicit
					&& From->Navigation->Left.Widget.Get() == To && From->Navigation->Right.Rule == EUINavigationRule::Explicit
					&& From->Navigation->Right.Widget.Get() == To);
			};
			ExpectExplicit(Start, EUINavigation::Down, Setting, TEXT("Start down"));
			ExpectExplicit(Start, EUINavigation::Up, Exit, TEXT("Start up wraps to Exit"));
			ExpectExplicit(Setting, EUINavigation::Up, Start, TEXT("Setting up"));
			ExpectExplicit(Setting, EUINavigation::Down, Credit, TEXT("Setting down"));
			ExpectExplicit(Credit, EUINavigation::Up, Setting, TEXT("Credit up"));
			ExpectExplicit(Credit, EUINavigation::Down, Start, TEXT("Credit down wraps to Start"));
			ExpectExplicit(Exit, EUINavigation::Up, Setting, TEXT("Exit up"));
			ExpectExplicit(Exit, EUINavigation::Down, Start, TEXT("Exit down wraps to Start"));
			ExpectLeftRight(Credit, Exit, TEXT("Credit left and right go to Exit"));
			ExpectLeftRight(Exit, Credit, TEXT("Exit left and right go to Credit"));
			for (UButton* Hit : { Start, Setting })
			{
				TestTrue(TEXT("left stops"), Hit->Navigation->Left.Rule == EUINavigationRule::Stop);
				TestTrue(TEXT("right stops"), Hit->Navigation->Right.Rule == EUINavigationRule::Stop);
			}
		});

		It("binds the click of Start, Setting, Credit and Exit", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			TestTrue(TEXT("Start is bound"), Menu->StartClickIsBound());
			TestTrue(TEXT("Setting is bound"), Menu->Btn_Setting->OnClicked.IsBound());
			TestTrue(TEXT("Credit is bound"), Menu->Btn_Credit->OnClicked.IsBound());
			TestTrue(TEXT("Exit is bound"), Menu->Btn_Exit->OnClicked.IsBound());
		});

		It("keeps ActionView at pregame by default", [this]()
		{
			TestEqual(TEXT("action view"), MakeMenu()->ActionView, FName(TEXT("pregame")));
		});
	});

	Describe("settings page", [this]()
	{
		It("replaces the title and the buttons and focuses the page when Setting is clicked", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->FinishPageFade();
			TestEqual(TEXT("title"), Menu->Switcher_Title->GetActiveWidgetIndex(), 1);
			TestEqual(TEXT("deck"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 1);
			TestTrue(TEXT("focus"), Menu->FocusedWidget.Get() == Menu->GetPanel()->Row_Fullscreen->GetHit());
		});

		It("shows the current values when it opens", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->GetPanel()->AudioSettings->SetBgmVolume(40);
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->FinishPageFade();
			TestEqual(TEXT("bgm"), Menu->GetPanel()->Row_BgmVolume->Value, 40);
		});

		It("goes back to the buttons and focuses Setting when the page asks to go back", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->FinishPageFade();
			Menu->GetPanel()->OnBackRequested.Broadcast();
			Menu->FinishPageFade();
			TestEqual(TEXT("title"), Menu->Switcher_Title->GetActiveWidgetIndex(), 0);
			TestEqual(TEXT("deck"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 0);
			TestTrue(TEXT("focus"), Menu->FocusedWidget.Get() == Menu->Btn_Setting->GetHit());
			TestTrue(TEXT("default focus is Start again"), IViewFlowRevealable::Execute_GetFlowDefaultFocus(Menu) == Menu->Btn_Start->GetHit());
		});

		It("fades the old page out, changes the page, then fades the new one in", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			int32 Requests = 0;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requests](ESKKBUISound Event)
			{
				Requests += Event == ESKKBUISound::PageTransition ? 1 : 0;
			});
			const float HalfFade = USKKBMotionProfile::Get().Duration.Fast / 2.f;
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->AdvancePageFade(HalfFade);
			TestEqual(TEXT("old page still shown"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 0);
			TestEqual(TEXT("half out"), Menu->Switcher_Deck->GetRenderOpacity(), 0.5f, 1e-3f);
			TestEqual(TEXT("title with it"), Menu->Switcher_Title->GetRenderOpacity(), 0.5f, 1e-3f);
			TestEqual(TEXT("takes no click"), Menu->Switcher_Deck->GetVisibility(), ESlateVisibility::HitTestInvisible);
			Menu->AdvancePageFade(HalfFade * 2.f);
			TestEqual(TEXT("new page"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 1);
			TestEqual(TEXT("not visible yet"), Menu->Switcher_Deck->GetRenderOpacity(), 0.f);
			TestTrue(TEXT("still fading"), Menu->IsPageFading());
			TestEqual(TEXT("silent until visible"), Requests, 0);
			Menu->AdvancePageFade(HalfFade * 2.f);
			SKKBUISound::OnRequested().Remove(Handle);
			TestEqual(TEXT("one transition"), Requests, 1);
			TestEqual(TEXT("fully shown"), Menu->Switcher_Deck->GetRenderOpacity(), 1.f);
			TestFalse(TEXT("done"), Menu->IsPageFading());
			TestEqual(TEXT("takes clicks again"), Menu->Switcher_Deck->GetVisibility(), ESlateVisibility::SelfHitTestInvisible);
		});

		It("is back on the buttons when the view starts to show", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->FinishPageFade();
			IViewFlowRevealable::Execute_SetFlowReveal(Menu, 0.f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Menu, 0.1f, false);
			TestEqual(TEXT("title"), Menu->Switcher_Title->GetActiveWidgetIndex(), 0);
			TestEqual(TEXT("deck"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 0);
		});

		It("keeps the page while the reveal goes on", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			IViewFlowRevealable::Execute_SetFlowReveal(Menu, 0.5f, false);
			Menu->Btn_Setting->OnClicked.Broadcast();
			Menu->FinishPageFade();
			IViewFlowRevealable::Execute_SetFlowReveal(Menu, 0.8f, true);
			TestEqual(TEXT("deck"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 1);
		});
	});

	Describe("credit page", [this]()
	{
		It("opens the credit page and focuses Back when Credit is clicked", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Credit->OnClicked.Broadcast();
			Menu->FinishPageFade();
			TestEqual(TEXT("title"), Menu->Switcher_Title->GetActiveWidgetIndex(), 2);
			TestEqual(TEXT("deck"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 2);
			TestTrue(TEXT("focus"), Menu->FocusedWidget.Get() == Menu->GetCreditPanel()->GetInitialFocus());
			TestTrue(TEXT("default focus is the credit page"), IViewFlowRevealable::Execute_GetFlowDefaultFocus(Menu) == Menu->GetCreditPanel()->GetInitialFocus());
		});

		It("goes back to the buttons and focuses Credit when the credit page asks to go back", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Credit->OnClicked.Broadcast();
			Menu->FinishPageFade();
			Menu->GetCreditPanel()->OnBackRequested.Broadcast();
			Menu->FinishPageFade();
			TestEqual(TEXT("title"), Menu->Switcher_Title->GetActiveWidgetIndex(), 0);
			TestEqual(TEXT("deck"), Menu->Switcher_Deck->GetActiveWidgetIndex(), 0);
			TestTrue(TEXT("focus"), Menu->FocusedWidget.Get() == Menu->Btn_Credit->GetHit());
			TestTrue(TEXT("default focus is Start again"), IViewFlowRevealable::Execute_GetFlowDefaultFocus(Menu) == Menu->Btn_Start->GetHit());
		});
	});

	Describe("version text", [this]()
	{
		It("shows the project version with the offline suffix when the record is not online", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			const FString Expected = GetDefault<UGeneralProjectSettings>()->ProjectVersion + TEXT("-OFF");
			TestEqualSensitive(TEXT("version"), Menu->Txt_Version->GetText().ToString(), Expected);
		});

		It("shows -ON while the record is online and -OFF when it drops", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			const FString Version = GetDefault<UGeneralProjectSettings>()->ProjectVersion;
			Menu->bRecordOnline = true;
			Menu->UpdateVersionText();
			TestEqualSensitive(TEXT("online"), Menu->Txt_Version->GetText().ToString(), Version + TEXT("-ON"));
			Menu->bRecordOnline = false;
			Menu->UpdateVersionText();
			TestEqualSensitive(TEXT("offline"), Menu->Txt_Version->GetText().ToString(), Version + TEXT("-OFF"));
		});
	});

	Describe("exit", [this]()
	{
		It("quits the game when Exit is clicked", [this]()
		{
			USKKBMainMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->Btn_Exit->OnClicked.Broadcast();
			TestEqual(TEXT("quit requests"), Menu->QuitCount, 1);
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
