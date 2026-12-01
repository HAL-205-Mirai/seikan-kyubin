#include "Misc/AutomationTest.h"
#include "Components/InputComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "EnhancedActionKeyMapping.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "FlightShipPawn.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/ScopeExit.h"
#include "UI/HudTypes.h"
#include "UObject/UnrealType.h"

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

	/** The HUD frame the controller gathers while its ship carries an order of cargo with a RuleClass rule. */
	FHudSpeedRequirement GatherRequirementCarrying(TSubclassOf<UCargoRule> RuleClass)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		APawn* Ship = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		FHudFrameInput Frame;
		if (!TestNotNull(TEXT("game state"), GameState) || !TestNotNull(TEXT("ship"), Ship) || !TestNotNull(TEXT("controller"), Controller))
		{
			return Frame.SpeedRequirement;
		}
		World->SetGameState(GameState);
		GameState->DispatchBeginPlay();
		Controller->Possess(Ship);
		UCargoTypeDefinition* CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		CargoType->RuleTemplate = NewObject<UCargoRule>(CargoType, RuleClass);
		const FOrderId Id = GameState->GetOrderBoard()->Add(CargoType, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
		TestTrue(TEXT("picked up"), GameState->GetOrderBoard()->TryPickup(Id, Ship));
		Controller->GatherHudFrame(Frame);
		return Frame.SpeedRequirement;
	}

	/** The HUD frame after flying at 116 m/s for half a second and 40 m/s for one and a half seconds. */
	FHudFrameInput GatherObjectiveCarrying(EOrderObjective Objective, float TargetSpeedMs = 0.f)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		APawn* Ship = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
		ASKKBPlayerController* Controller = World->SpawnActor<ASKKBPlayerController>();
		FHudFrameInput Frame;
		if (!TestNotNull(TEXT("game state"), GameState) || !TestNotNull(TEXT("ship"), Ship) || !TestNotNull(TEXT("controller"), Controller))
		{
			return Frame;
		}
		World->SetGameState(GameState);
		GameState->DispatchBeginPlay();
		Controller->Possess(Ship);
		const FOrderId Id = GameState->GetOrderBoard()->Add(nullptr, DeliveryTest::MakePlace(TEXT("PlanetA")),
			DeliveryTest::MakeShipArrival(TEXT("PlanetB")), Objective, TargetSpeedMs);
		if (!TestTrue(TEXT("picked up"), GameState->GetOrderBoard()->TryPickup(Id, Ship)))
		{
			return Frame;
		}
		UPawnMovementComponent* Movement = Ship->GetMovementComponent();
		Movement->Velocity = FVector(11600.0, 0.0, 0.0);
		GameState->GetOrderRules()->Advance(0.5f);
		Movement->Velocity = FVector(4000.0, 0.0, 0.0);
		GameState->GetOrderRules()->Advance(1.5f);
		Controller->GatherHudFrame(Frame);
		return Frame;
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

		// A bare world has no local player, so the menu widget is refused after the aim is released.
		// The engine words that error in the editor's language: expect its own text (UserWidget.cpp, UMG/NotLocalPlayer).
		FFormatNamedArguments NotLocalPlayerArgs;
		NotLocalPlayerArgs.Add(TEXT("PlayerController"), FText::FromName(Controller->GetFName()));
		const FText NotLocalPlayerError = FText::Format(FText::AsLocalizable_Advanced(TEXT("UMG"), TEXT("NotLocalPlayer"),
			TEXT("Only Local Player Controllers can be assigned to widgets. {PlayerController} is not a Local Player Controller.")),
			NotLocalPlayerArgs);
		AddExpectedErrorPlain(NotLocalPlayerError.ToString(), EAutomationExpectedErrorFlags::Contains, 1);
		Controller->OpenPauseMenu();
		TestFalse(TEXT("aim released"), Controller->IsAimHeld());
		TestFalse(TEXT("override cleared"), Ship->GetFOVOverride(FOVDeg));
		TestFalse(TEXT("framing released"), Ship->IsCameraFramingHeld());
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

	It("gathers the time limit countdown while the ship carries express cargo", [this]()
	{
		const FHudSpeedRequirement Requirement = GatherRequirementCarrying(UTimeLimitRule::StaticClass());
		const UTimeLimitRule* Defaults = GetDefault<UTimeLimitRule>();
		TestTrue(TEXT("active"), Requirement.bActive);
		TestTrue(TEXT("arming after the pickup"), Requirement.bArming);
		TestFalse(TEXT("not failed"), Requirement.bFailed);
		TestEqual(TEXT("limit"), Requirement.TimeLimitS, Defaults->LimitSeconds);
		TestTrue(TEXT("time left set"), Requirement.TimeLeftS.IsSet());
		TestEqual(TEXT("time left while arming"), Requirement.TimeLeftS.Get(-1.f), Defaults->LimitSeconds);
		TestFalse(TEXT("the rule's own title"), Requirement.TitleText.IsEmpty());
	});

	It("gathers no time limit for the keep-speed rule", [this]()
	{
		const FHudSpeedRequirement Requirement = GatherRequirementCarrying(UMinSpeedRule::StaticClass());
		TestTrue(TEXT("active"), Requirement.bActive);
		TestFalse(TEXT("no time left"), Requirement.TimeLeftS.IsSet());
		TestFalse(TEXT("the rule's own title"), Requirement.TitleText.IsEmpty());
	});

	It("gathers the carried Max Speed objective with its record", [this]()
	{
		const FHudFrameInput Frame = GatherObjectiveCarrying(EOrderObjective::MaxSpeed, 115.f);
		TestTrue(TEXT("shown"), Frame.Objective.bVisible);
		TestEqual(TEXT("title"), Frame.Objective.Title.ToString(), FString(TEXT("パーフェクト要件")));
		TestEqual(TEXT("detail"), Frame.Objective.Detail.ToString(), FString(TEXT("最高速度 116/ 115")));
	});

	It("gathers the carried Average Speed objective from timed flight samples", [this]()
	{
		const FHudFrameInput Frame = GatherObjectiveCarrying(EOrderObjective::AverageSpeed, 60.f);
		TestTrue(TEXT("shown"), Frame.Objective.bVisible);
		TestEqual(TEXT("title"), Frame.Objective.Title.ToString(), FString(TEXT("パーフェクト要件")));
		TestEqual(TEXT("detail"), Frame.Objective.Detail.ToString(), FString(TEXT("平均速度 59/ 60")));
	});

	It("gathers the carried Shooting Gate objective", [this]()
	{
		const FHudFrameInput Frame = GatherObjectiveCarrying(EOrderObjective::ShootingGate);
		TestTrue(TEXT("shown"), Frame.Objective.bVisible);
		TestEqual(TEXT("detail"), Frame.Objective.Detail.ToString(), FString(TEXT("ゲート射出")));
	});

	It("gathers no objective line for an ordinary order", [this]()
	{
		const FHudFrameInput Frame = GatherObjectiveCarrying(EOrderObjective::None);
		TestFalse(TEXT("hidden"), Frame.Objective.bVisible);
		TestTrue(TEXT("no detail"), Frame.Objective.Detail.IsEmpty());
	});
}

#endif
