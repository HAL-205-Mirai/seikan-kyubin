#include "Misc/AutomationTest.h"

// The test plays the map in the editor (PIE), which only an editor build has; FEndPlayMapCommand lives in UnrealEd.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "Ship/SeikanShipModuleComponent.h"
#include "Ship/SeikanShipPawn.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/Package.h"

namespace SeikanShipModulePIE
{
	/** The map the game starts on; the test plays it as it ships. */
	const TCHAR* const MapPath = TEXT("/Game/World/L_SolarSystem");

	/** The flight plugin's mapping context the ship adds to its controller. */
	const TCHAR* const FlightContextPath = TEXT("/FlightControl/Input/IMC_Flight.IMC_Flight");

	/** Wall-clock bounds of the waits, in seconds. */
	constexpr double PieStartTimeoutSeconds = 60.0;
	constexpr double ShipTimeoutSeconds = 30.0;
	constexpr double PieEndTimeoutSeconds = 30.0;

	/** What the latent commands pass to each other; weak, because PIE tears its objects down. */
	struct FRun
	{
		TWeakObjectPtr<APlayerController> Controller;
		TWeakObjectPtr<ASeikanShipPawn> Ship;

		/** Set when the wait gave up; the check then has nothing to look at. */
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

	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystem(const APlayerController* Controller)
	{
		return Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
	}

	/** True when the controller's own subsystem holds Context; unlike the ship's query it works while unpossessed. */
	bool HasContext(const APlayerController* Controller, const UInputMappingContext* Context)
	{
		const UEnhancedInputLocalPlayerSubsystem* Subsystem = GetInputSubsystem(Controller);
		return Subsystem && Context && Subsystem->HasMappingContext(Context);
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
					Run->Controller = Controller;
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

	/** Checks a module's context through two unpossess/possess round trips in the PIE session. */
	class FCheckModuleContextsCommand : public IAutomationLatentCommand
	{
	public:
		FCheckModuleContextsCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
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
			APlayerController* const PC = Run->Controller.Get();
			ASeikanShipPawn* const Ship = Run->Ship.Get();

			// a. The player flies the Blueprint ship from the game.
			if (!Test->TestNotNull(TEXT("the first player controller"), PC)
				|| !Test->TestNotNull(TEXT("the pawn is an ASeikanShipPawn"), Ship))
			{
				return;
			}
			Test->TestTrue(TEXT("the session plays L_SolarSystem"), PC->GetWorld()->GetOutermost()->GetName().EndsWith(TEXT("L_SolarSystem")));
			Test->TestTrue(TEXT("the ship is BP_SeikanShip"),Ship->GetClass()->GetPathName().EndsWith(TEXT("BP_SeikanShip_C")));
			Test->TestTrue(TEXT("the player controller owns the ship"), Ship->GetController() == PC);
			Test->TestTrue(TEXT("GetPlayerShip finds the player's ship"), ASeikanShipPawn::GetPlayerShip(PC) == Ship);

			// b. The plugin's flight context is on the controller's subsystem.
			const UInputMappingContext* const FlightContext = LoadObject<UInputMappingContext>(nullptr, FlightContextPath);
			if (!Test->TestNotNull(TEXT("IMC_Flight loads"), FlightContext))
			{
				return;
			}
			Test->TestTrue(TEXT("IMC_Flight is active after the first possession"), HasContext(PC, FlightContext));

			// The ship's own modules (BP_SeikanShip has a CargoLaunchModule) already list their contexts.
			const int32 ContextsBefore = Ship->GetModuleInputContexts().Num();

			// c. A module that joins the possessed ship binds and adds its context at once.
			UInputMappingContext* const Context = NewObject<UInputMappingContext>(GetTransientPackage(), TEXT("IMC_ModuleProbe"), RF_Transient);
			USeikanShipModuleComponent* const Module = NewObject<USeikanShipModuleComponent>(Ship, TEXT("ModuleProbe"), RF_Transient);
			FSeikanShipInputContext& Entry = Module->InputContexts.AddDefaulted_GetRef();
			Entry.Context = Context;
			Entry.Priority = 1;
			Test->TestFalse(TEXT("the module's context is not active before the module registers"), Ship->IsInputContextActive(Context));

			Module->RegisterComponent();
			Test->TestTrue(TEXT("the module's context is active once it registers"), Ship->IsInputContextActive(Context));
			Test->TestEqual(TEXT("the module is bound once on the possessed ship's input component"), Module->GetBindCount(), 1);

			// d, e, f. Two round trips: the context leaves the old controller and returns once, bound once more each time.
			for (int32 Trip = 1; Trip <= 2; ++Trip)
			{
				const FString Label = FString::Printf(TEXT("round trip %d"), Trip);

				PC->UnPossess();
				Test->TestNull(*(Label + TEXT(": the ship has no controller after UnPossess")), Ship->GetController());
				Test->TestFalse(*(Label + TEXT(": the module's context is off the old controller")), HasContext(PC, Context));

				PC->Possess(Ship);
				Test->TestTrue(*(Label + TEXT(": the controller owns the ship again")), Ship->GetController() == PC);
				Test->TestTrue(*(Label + TEXT(": the module's context is active again")), HasContext(PC, Context));
				Test->TestTrue(*(Label + TEXT(": the ship reports the module's context active")), Ship->IsInputContextActive(Context));
				Test->TestEqual(*(Label + TEXT(": the module is bound once more, not twice")), Module->GetBindCount(), 1 + Trip);
				Test->TestTrue(*(Label + TEXT(": IMC_Flight is still active")), HasContext(PC, FlightContext));
			}

			// g. Removing the module takes its context off the controller.
			Module->DestroyComponent();
			Test->TestFalse(TEXT("the module's context is off the controller after the module is destroyed"), HasContext(PC, Context));
			Test->TestFalse(TEXT("the ship reports the context inactive after the module is destroyed"), Ship->IsInputContextActive(Context));
			Test->TestEqual(TEXT("the ship lists only its own modules' contexts after the probe module is destroyed"), Ship->GetModuleInputContexts().Num(), ContextsBefore);
			Test->TestTrue(TEXT("IMC_Flight survives the module"), HasContext(PC, FlightContext));
		}

		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeikanShipModulesInPIETest, "SeikanKyubin.Ship.ModulesInPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSeikanShipModulesInPIETest::RunTest(const FString& Parameters)
{
	using namespace SeikanShipModulePIE;

	// In the editor AutomationOpenMap loads the map and starts a PIE session on it, then queues a wait for the match
	// to start. Starting PIE again here would end that session and leave a second one running after the test.
	if (!AutomationOpenMap(MapPath))
	{
		AddError(FString::Printf(TEXT("could not open %s"), MapPath));
		return false;
	}

	const TSharedRef<FRun> Run = MakeShared<FRun>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForShipCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckModuleContextsCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPieEndCommand(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
