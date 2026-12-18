#include "Misc/AutomationTest.h"
#include "Components/InputComponent.h"
#include "EnhancedActionKeyMapping.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Flight/Game/SKKBGameState.h"
#include "FlightShipPawn.h"
#include "GameRound/GameRoundClockComponent.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "UObject/UnrealType.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBPlayerControllerSpec
{
	const FEnhancedActionKeyMapping* Find(const UInputMappingContext* Context, const UInputAction* Action, const FKey& Key)
	{
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (Mapping.Action == Action && Mapping.Key == Key)
			{
				return &Mapping;
			}
		}
		return nullptr;
	}
}

BEGIN_DEFINE_SPEC(FSKKBPlayerControllerSpec, "SKKB.Flight.Game.SKKBPlayerController",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const UInputAction* Pause = nullptr;
	const UInputMappingContext* Global = nullptr;

	bool RequireAssets()
	{
		if (!Pause || !Global)
		{
			AddError(TEXT("BP_SKKBPlayerController pause input is missing: /Game/Flight/Input/IA_Pause and /Game/Flight/Input/IMC_Global"));
			return false;
		}
		return true;
	}

END_DEFINE_SPEC(FSKKBPlayerControllerSpec)

void FSKKBPlayerControllerSpec::Define()
{
	BeforeEach([this]()
	{
		Pause = nullptr;
		Global = nullptr;
		if (const UClass* PCClass = LoadClass<ASKKBPlayerController>(nullptr, TEXT("/Game/Flight/BP_SKKBPlayerController.BP_SKKBPlayerController_C")))
		{
			Pause = GetDefault<ASKKBPlayerController>(PCClass)->GetPauseAction();
			Global = GetDefault<ASKKBPlayerController>(PCClass)->GetGlobalContext();
		}
	});

	It("wires IA_Pause and IMC_Global on BP_SKKBPlayerController", [this]()
	{
		if (RequireAssets())
		{
			TestEqual(TEXT("action"), Pause->GetPathName(), FString(TEXT("/Game/Flight/Input/IA_Pause.IA_Pause")));
			TestEqual(TEXT("context"), Global->GetPathName(), FString(TEXT("/Game/Flight/Input/IMC_Global.IMC_Global")));
		}
	});

	It("triggers while paused, so it can close the menu", [this]()
	{
		if (RequireAssets())
		{
			TestTrue(TEXT("bTriggerWhenPaused"), Pause->bTriggerWhenPaused);
			TestTrue(TEXT("Boolean"), Pause->ValueType == EInputActionValueType::Boolean);
		}
	});

	It("maps Esc, P and the gamepad Menu button, nothing else", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		int32 PauseMappings = 0;
		for (const FEnhancedActionKeyMapping& Mapping : Global->GetMappings())
		{
			if (Mapping.Action == Pause)
			{
				++PauseMappings;
			}
		}
		TestEqual(TEXT("pause mapping count"), PauseMappings, 3);
		for (const FKey& Key : { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right })
		{
			TestNotNull(*FString::Printf(TEXT("mapping for %s"), *Key.ToString()), SKKBPlayerControllerSpec::Find(Global, Pause, Key));
		}
	});

	It("leaves the pause keys fixed", [this]()
	{
		const UClass* PCClass = LoadClass<ASKKBPlayerController>(nullptr, TEXT("/Game/Flight/BP_SKKBPlayerController.BP_SKKBPlayerController_C"));
		const UInputMappingContext* Global = PCClass ? GetDefault<ASKKBPlayerController>(PCClass)->GetGlobalContext() : nullptr;
		if (TestNotNull(TEXT("IMC_Global"), Global))
		{
			for (const FEnhancedActionKeyMapping& Mapping : Global->GetMappings())
			{
				TestFalse(*FString::Printf(TEXT("%s is not rebindable"), *Mapping.Key.ToString()), Mapping.IsPlayerMappable());
			}
		}
	});

	It("clears the aim view override when the pause menu takes the cursor", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		AFlightShipPawn* Ship = World->SpawnActor<AFlightShipPawn>();
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		if (!TestNotNull(TEXT("ship"), Ship) || !TestNotNull(TEXT("controller"), Controller))
		{
			return;
		}
		Controller->Possess(Ship);
		Controller->StartAim();
		float FOVDeg = 0.f;
		TestTrue(TEXT("aiming sets the override"), Ship->GetFOVOverride(FOVDeg));
		TestTrue(TEXT("aiming holds framing"), Ship->IsCameraFramingHeld());

		// A bare controller has no menu class, so the menu does not open; the aim is released first.
		Controller->OpenPauseMenu();
		TestFalse(TEXT("aim released"), Controller->IsAimHeld());
		TestFalse(TEXT("override cleared"), Ship->GetFOVOverride(FOVDeg));
		TestFalse(TEXT("framing released"), Ship->IsCameraFramingHeld());
	});

	It("blocks the pause menu once the round clock has ended", [this]()
	{
		IConsoleVariable* BootToStart = IConsoleManager::Get().FindConsoleVariable(TEXT("viewflow.BootToStart"));
		if (!TestNotNull(TEXT("viewflow.BootToStart"), BootToStart))
		{
			return;
		}
		const int32 BootToStartBefore = BootToStart->GetInt();
		BootToStart->Set(1, ECVF_SetByCode);
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("world"), World))
		{
			BootToStart->Set(BootToStartBefore, ECVF_SetByCode);
			return;
		}
		ON_SCOPE_EXIT
		{
			BootToStart->Set(BootToStartBefore, ECVF_SetByCode);
			World->DestroyWorld(false);
		};
		World->InitializeActorsForPlay(FURL());
		AViewFlowDirector* Director = World->SpawnActor<AViewFlowDirector>(AViewFlowDirector::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("director"), Director))
		{
			return;
		}
		Director->Flow = NewObject<UViewFlowAsset>(Director);
		FViewFlowView& Gameplay = Director->Flow->Views.AddDefaulted_GetRef();
		Gameplay.Id = TEXT("gameplay");
		Gameplay.NextView = TEXT("ending");
		Director->Flow->Views.AddDefaulted_GetRef().Id = TEXT("ending");
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		GameState->DispatchBeginPlay();
		Director->Snap(TEXT("gameplay"));
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		if (!TestNotNull(TEXT("controller"), Controller))
		{
			return;
		}

		TestTrue(TEXT("pause allowed before the round"), Controller->IsRoundOnScreen());
		UGameRoundClockComponent* RoundClock = GameState->GetGameRoundClock();
		if (TestNotNull(TEXT("round clock"), RoundClock))
		{
			RoundClock->BeginRoundForTest(true, 0.f);
			TestTrue(TEXT("pause allowed while the clock runs"), Controller->IsRoundOnScreen());
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS() + 0.1f);
			TestTrue(TEXT("the clock ended"), RoundClock->HasEnded());
			TestFalse(TEXT("pause blocked after the clock ended"), Controller->IsRoundOnScreen());
			GameState->ResetRound();
			TestTrue(TEXT("pause allowed after the reset"), Controller->IsRoundOnScreen());
		}
	});

	It("does not open the menu without a menu class", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		if (TestNotNull(TEXT("controller"), Controller))
		{
			Controller->OpenPauseMenu();
			TestFalse(TEXT("open"), Controller->IsPauseMenuOpen());
			TestFalse(TEXT("paused"), UGameplayStatics::IsGamePaused(World));
		}
	});

	It("assigns the pause menu class on the player controller blueprint", [this]()
	{
		const UClass* PCClass = LoadClass<ASKKBPlayerController>(nullptr, TEXT("/Game/Flight/BP_SKKBPlayerController.BP_SKKBPlayerController_C"));
		const FClassProperty* Property = FindFProperty<FClassProperty>(ASKKBPlayerController::StaticClass(), TEXT("PauseMenuClass"));
		if (TestNotNull(TEXT("controller class"), PCClass) && TestNotNull(TEXT("menu class property"), Property))
		{
			TestNotNull(TEXT("pause menu class"), Property->GetObjectPropertyValue_InContainer(PCClass->GetDefaultObject()));
		}
	});

	It("aims at 88 degrees and holds the camera's framing", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		AFlightShipPawn* Ship = World->SpawnActor<AFlightShipPawn>();
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		if (!TestNotNull(TEXT("ship"), Ship) || !TestNotNull(TEXT("controller"), Controller)) return;
		Controller->Possess(Ship);
		Controller->StartAim();
		float FOVDeg = 0.f;
		TestTrue(TEXT("override set"), Ship->GetFOVOverride(FOVDeg));
		TestEqual(TEXT("aim FOV"), FOVDeg, 88.f);
		TestTrue(TEXT("framing held"), Ship->IsCameraFramingHeld());
		Controller->StopAim();
		TestFalse(TEXT("override cleared"), Ship->GetFOVOverride(FOVDeg));
		TestFalse(TEXT("framing released"), Ship->IsCameraFramingHeld());
	});

	It("uses 88 degrees on the player controller blueprint", [this]()
	{
		const UClass* PCClass = LoadClass<ASKKBPlayerController>(nullptr, TEXT("/Game/Flight/BP_SKKBPlayerController.BP_SKKBPlayerController_C"));
		const FFloatProperty* Property = FindFProperty<FFloatProperty>(ASKKBPlayerController::StaticClass(), TEXT("AimFOVDeg"));
		if (TestNotNull(TEXT("controller class"), PCClass) && TestNotNull(TEXT("aim FOV property"), Property))
		{
			TestEqual(TEXT("blueprint aim FOV"), Property->GetPropertyValue_InContainer(PCClass->GetDefaultObject()), 88.f);
		}
	});

	It("takes the chase camera's inertia away while aiming, and gives it back on release or unpossess", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		AFlightShipPawn* Ship = World->SpawnActor<AFlightShipPawn>();
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		if (!TestNotNull(TEXT("ship"), Ship) || !TestNotNull(TEXT("controller"), Controller))
		{
			return;
		}
		Controller->Possess(Ship);
		TestFalse(TEXT("inertia before aiming"), Ship->IsCameraInertiaBlocked());
		Controller->StartAim();
		TestTrue(TEXT("no inertia while aiming"), Ship->IsCameraInertiaBlocked());
		Controller->StopAim();
		TestFalse(TEXT("inertia back on release"), Ship->IsCameraInertiaBlocked());

		Controller->StartAim();
		TestTrue(TEXT("framing held before unpossess"), Ship->IsCameraFramingHeld());
		Controller->UnPossess();
		TestFalse(TEXT("inertia back when the controller lets the ship go mid-aim"), Ship->IsCameraInertiaBlocked());
		TestFalse(TEXT("framing released on unpossess"), Ship->IsCameraFramingHeld());
	});

	It("binds nothing to F2 or the gamepad right thumbstick", [this]()
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		if (!TestNotNull(TEXT("controller"), Controller))
		{
			return;
		}
		// A bare controller has no input system yet; this creates PlayerInput and runs SetupInputComponent.
		Controller->InitInputSystem();
		UInputComponent* Input = Controller->InputComponent;
		if (!TestNotNull(TEXT("input component"), Input))
		{
			return;
		}
		for (const FKey& Key : { EKeys::F2, EKeys::Gamepad_RightThumbstick })
		{
			bool bBound = false;
			for (const FInputKeyBinding& Binding : Input->KeyBindings)
			{
				if (Binding.Chord.Key == Key)
				{
					bBound = true;
					break;
				}
			}
			TestFalse(*FString::Printf(TEXT("nothing bound to %s"), *Key.ToString()), bBound);
		}
	});

}

#endif
