#include "Misc/AutomationTest.h"

// The test plays the map in the editor (PIE), which only an editor build has; FEndPlayMapCommand lives in UnrealEd.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/UI/FlightText.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SeikanShipPawn.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace SeikanShipPauseMenuPIE
{
	/** The map the game starts on; the test plays it as it ships. */
	const TCHAR* const MapPath = TEXT("/Game/World/L_SolarSystem");

	/** Wall-clock bounds of the waits, in seconds. */
	constexpr double PieStartTimeoutSeconds = 60.0;
	constexpr double ShipTimeoutSeconds = 30.0;
	constexpr double PieEndTimeoutSeconds = 30.0;

	/** What the latent commands pass to each other; weak, because PIE tears its objects down. */
	struct FRun
	{
		TWeakObjectPtr<AFCSPlayerController> Controller;
		TWeakObjectPtr<ASeikanShipPawn> Ship;
		TWeakObjectPtr<UPauseMenuWidget> Menu;

		/** Set when the wait gave up; the checks then have nothing to look at. */
		bool bGaveUp = false;
	};

	/** The first PIE world, or null while PIE has not created one. */
	UWorld* FindPieWorld()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** Waits for the PIE world's first player controller to own a pawn, within a wall-clock bound. */
	class FWaitForShipCommand : public IAutomationLatentCommand
	{
	public:
		FWaitForShipCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
			: Test(InTest)
			, Run(InRun)
		{
		}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (StartSeconds < 0.0)
			{
				StartSeconds = Now;
			}

			if (UWorld* World = FindPieWorld())
			{
				if (PieSeenSeconds < 0.0)
				{
					PieSeenSeconds = Now;
				}
				APlayerController* Controller = World->GetFirstPlayerController();
				if (Controller && Controller->GetPawn())
				{
					Run->Controller = Cast<AFCSPlayerController>(Controller);
					Run->Ship = Cast<ASeikanShipPawn>(Controller->GetPawn());
					return true;
				}
				if (Now - PieSeenSeconds > ShipTimeoutSeconds)
				{
					Test->AddError(FString::Printf(TEXT("the PIE world's first player controller had no pawn after %.0f s"), ShipTimeoutSeconds));
					Run->bGaveUp = true;
					return true;
				}
			}
			else if (Now - StartSeconds > PieStartTimeoutSeconds)
			{
				Test->AddError(FString::Printf(TEXT("no PIE world after %.0f s"), PieStartTimeoutSeconds));
				Run->bGaveUp = true;
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
		double StartSeconds = -1.0;
		double PieSeenSeconds = -1.0;
	};

	/** Waits until the PIE session has ended, so the next test does not start inside it. */
	class FWaitForPieEndCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWaitForPieEndCommand(FAutomationTestBase* InTest)
			: Test(InTest)
		{
		}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (StartSeconds < 0.0)
			{
				StartSeconds = Now;
			}
			if (!FindPieWorld())
			{
				return true;
			}
			if (Now - StartSeconds > PieEndTimeoutSeconds)
			{
				Test->AddError(FString::Printf(TEXT("the PIE session had not ended after %.0f s"), PieEndTimeoutSeconds));
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		double StartSeconds = -1.0;
	};

	/** Opens the pause menu and lets one frame pass, so the controller's input mode has focused it. */
	class FOpenMenuCommand : public IAutomationLatentCommand
	{
	public:
		FOpenMenuCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
			: Test(InTest)
			, Run(InRun)
		{
		}

		virtual bool Update() override
		{
			if (bOpened)
			{
				return true;
			}
			bOpened = true;
			if (AFCSPlayerController* const PC = Run->Controller.Get())
			{
				PC->OpenPauseMenu();
				Run->Menu = PC->GetPauseMenu();
			}
			return false; // the next tick: the input mode has applied the focus
		}

	private:
		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
		bool bOpened = false;
	};

	/** The plugin ship's menu: mode rows, key table and reset hidden, focus on the language row. */
	class FCheckPluginShipMenuCommand : public IAutomationLatentCommand
	{
	public:
		FCheckPluginShipMenuCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
			: Test(InTest)
			, Run(InRun)
		{
		}

		virtual bool Update() override
		{
			if (!Run->bGaveUp)
			{
				Check();
			}
			return true;
		}

	private:
		void Check()
		{
			AFCSPlayerController* const PC = Run->Controller.Get();
			ASeikanShipPawn* const Ship = Run->Ship.Get();
			UPauseMenuWidget* const Menu = Run->Menu.Get();
			if (!Test->TestNotNull(TEXT("the first player controller"), PC)
				|| !Test->TestNotNull(TEXT("the pause menu opened"), Menu)
				|| !Test->TestNotNull(TEXT("the pawn is an ASeikanShipPawn"), Ship))
			{
				return;
			}
			Test->TestTrue(TEXT("the session plays L_SolarSystem"), PC->GetWorld()->GetOutermost()->GetName().EndsWith(TEXT("L_SolarSystem")));

			// a. The plugin ship has no control modes: the mode-driven rows and the key table are gone.
			Test->TestFalse(TEXT("the plugin ship's menu hides the control rows"), Menu->ShowsControlModes());
			Test->TestTrue(TEXT("the plugin ship's menu has no key table"), Menu->GetTableText().IsEmpty());

			// b. The menu opens on the language in play, and its d-pad steps go language, graphics, resume and back.
			const UFlightInputSettings* const Settings = PC->GetFlightInputSettings();
			if (!Test->TestNotNull(TEXT("the flight input settings"), Settings))
			{
				return;
			}
			const EFlightLanguage Language = Settings->GetLanguage();
			const bool bJapanese = Language == EFlightLanguage::Japanese;
			Test->TestEqualSensitive(TEXT("the menu opens on the language in play"), Menu->GetFocusedLabel(), FlightText::LanguageName(Language));
			const TArray<FString> GraphicsLabels = bJapanese
				? TArray<FString>{TEXT("自動"), TEXT("低"), TEXT("中"), TEXT("高")}
				: TArray<FString>{TEXT("Auto"), TEXT("Low"), TEXT("Medium"), TEXT("High")};
			const FString FirstDown = Menu->NavigateFocus(EUINavigation::Down);
			Test->TestTrue(*FString::Printf(TEXT("down from the language reaches a graphics row (got '%s')"), *FirstDown),
				GraphicsLabels.Contains(FirstDown));
			Test->TestEqualSensitive(TEXT("down again reaches resume"), Menu->NavigateFocus(EUINavigation::Down),
				FlightText::Get(EFlightText::Resume, Language));
			const FString BackUp = Menu->NavigateFocus(EUINavigation::Up);
			Test->TestTrue(*FString::Printf(TEXT("up from resume reaches a graphics row (got '%s')"), *BackUp),
				GraphicsLabels.Contains(BackUp));
			Test->TestEqualSensitive(TEXT("up again reaches the language in play"), Menu->NavigateFocus(EUINavigation::Up),
				FlightText::LanguageName(Language));
		}

		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeikanShipPauseMenuInPIETest, "SeikanKyubin.Ship.PauseMenuPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSeikanShipPauseMenuInPIETest::RunTest(const FString& Parameters)
{
	using namespace SeikanShipPauseMenuPIE;

	// In the editor AutomationOpenMap loads the map and starts a PIE session on it, then queues a wait for the match
	// to start. Starting PIE again here would end that session and leave a second one running after the test.
	if (!AutomationOpenMap(MapPath))
	{
		AddError(FString::Printf(TEXT("could not open %s"), MapPath));
		return false;
	}

	const TSharedRef<FRun> Run = MakeShared<FRun>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForShipCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FOpenMenuCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckPluginShipMenuCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPieEndCommand(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR