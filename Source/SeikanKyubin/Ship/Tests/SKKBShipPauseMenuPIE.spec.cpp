#include "Misc/AutomationTest.h"

// The test plays the map in the editor (PIE), which only an editor build has; FEndPlayMapCommand lives in UnrealEd.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/SKKBSettingRowWidget.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widgets/SWidget.h"

namespace SKKBShipPauseMenuPIE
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
		TWeakObjectPtr<ASKKBPlayerController> Controller;
		TWeakObjectPtr<ASKKBShipPawn> Ship;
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

	/** The hit button of the row or button named Name in the menu; null when there is none. */
	UButton* FindHit(const UPauseMenuWidget* Menu, const TCHAR* Name)
	{
		const UWidget* Widget = Menu->WidgetTree->FindWidget(Name);
		if (const USKKBSettingRowWidget* Row = Cast<USKKBSettingRowWidget>(Widget))
		{
			return Row->GetHit();
		}
		const USKKBButtonWidget* Button = Cast<USKKBButtonWidget>(Widget);
		return Button ? Button->GetHit() : nullptr;
	}

	/** True when the owning player's Slate focus is on Hit. */
	bool HasFocus(const UPauseMenuWidget* Menu, const UButton* Hit)
	{
		const ULocalPlayer* LocalPlayer = Menu->GetOwningLocalPlayer();
		const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
		return User && Hit && User->GetFocusedWidget() == Hit->GetCachedWidget();
	}

	/** Presses and releases a d-pad key as the owning player, through Slate's input pipeline. */
	void PressDPad(const UPauseMenuWidget* Menu, const FKey& Key)
	{
		const ULocalPlayer* LocalPlayer = Menu->GetOwningLocalPlayer();
		const TSharedPtr<const FSlateUser> User = LocalPlayer ? LocalPlayer->GetSlateUser() : nullptr;
		if (User && FSlateApplication::IsInitialized())
		{
			const FKeyEvent Event(Key, FModifierKeysState(), User->GetUserIndex(), false, 0, 0);
			FSlateApplication::Get().ProcessKeyDownEvent(Event);
			FSlateApplication::Get().ProcessKeyUpEvent(Event);
		}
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
					Run->Controller = Cast<ASKKBPlayerController>(Controller);
					Run->Ship = Cast<ASKKBShipPawn>(Controller->GetPawn());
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
			if (ASKKBPlayerController* const PC = Run->Controller.Get())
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

	/** The menu opens on Resume, the d-pad reaches the full screen row and the Y row, and Down returns. */
	class FCheckMenuNavigationCommand : public IAutomationLatentCommand
	{
	public:
		FCheckMenuNavigationCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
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
			const UPauseMenuWidget* const Menu = Run->Menu.Get();
			if (!Test->TestNotNull(TEXT("the pause menu opened"), Menu))
			{
				return;
			}
			UButton* const Resume = FindHit(Menu, TEXT("Btn_Resume"));
			UButton* const Fullscreen = FindHit(Menu, TEXT("Row_Fullscreen"));
			UButton* const InvertY = FindHit(Menu, TEXT("Row_InvertY"));
			if (!Test->TestNotNull(TEXT("Btn_Resume"), Resume) || !Test->TestNotNull(TEXT("Row_Fullscreen"), Fullscreen)
				|| !Test->TestNotNull(TEXT("Row_InvertY"), InvertY))
			{
				return;
			}
			Test->TestTrue(TEXT("the menu opens on Resume"), HasFocus(Menu, Resume));
			PressDPad(Menu, EKeys::Gamepad_DPad_Up);
			Test->TestTrue(TEXT("up from Resume reaches the full screen row"), HasFocus(Menu, Fullscreen));
			PressDPad(Menu, EKeys::Gamepad_DPad_Up);
			Test->TestTrue(TEXT("up again reaches the Y row"), HasFocus(Menu, InvertY));
			PressDPad(Menu, EKeys::Gamepad_DPad_Down);
			Test->TestTrue(TEXT("down returns to the full screen row"), HasFocus(Menu, Fullscreen));
			PressDPad(Menu, EKeys::Gamepad_DPad_Down);
			Test->TestTrue(TEXT("down again returns to Resume"), HasFocus(Menu, Resume));
			for (const FKey& Key : { EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Down })
			{
				PressDPad(Menu, Key);
			}
			Test->TestTrue(TEXT("up and down from Quit stay in its column"), HasFocus(Menu, FindHit(Menu, TEXT("Btn_Quit"))));
		}

		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBShipPauseMenuInPIETest, "SKKB.Ship.PauseMenuPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSKKBShipPauseMenuInPIETest::RunTest(const FString& Parameters)
{
	using namespace SKKBShipPauseMenuPIE;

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
	ADD_LATENT_AUTOMATION_COMMAND(FCheckMenuNavigationCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPieEndCommand(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR