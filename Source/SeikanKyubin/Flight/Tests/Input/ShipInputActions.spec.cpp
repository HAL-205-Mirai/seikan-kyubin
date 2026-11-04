#include "Misc/AutomationTest.h"
#include "EnhancedActionKeyMapping.h"
#include "Flight/Input/ShipInputActions.h"
#include "Flight/Ship/ShipPawn.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShipInputActionsSpec, "FCS.Flight.Input.ShipInputActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipInputActions Actions;

	const FEnhancedActionKeyMapping* Find(const UInputAction* Action, const FKey& Key) const
	{
		for (const FEnhancedActionKeyMapping& Mapping : Actions.Context->GetMappings())
		{
			if (Mapping.Action == Action && Mapping.Key == Key)
			{
				return &Mapping;
			}
		}
		return nullptr;
	}

	/** Runs a mapping's modifiers on a unit press, as Enhanced Input does. */
	FInputActionValue Press(const UInputAction* Action, const FKey& Key, const FInputActionValue& Unit)
	{
		const FEnhancedActionKeyMapping* Mapping = Find(Action, Key);
		if (!TestNotNull(*FString::Printf(TEXT("mapping for %s"), *Key.ToString()), Mapping))
		{
			return FInputActionValue();
		}
		FInputActionValue Value = Unit;
		for (const TObjectPtr<UInputModifier>& Modifier : Mapping->Modifiers)
		{
			Value = Modifier->ModifyRaw(nullptr, Value, 0.f);
		}
		return Value;
	}

	void Expect2D(const FKey& Key, const FVector2D& Expected)
	{
		const FVector2D Got = Press(Actions.Translate, Key, FInputActionValue(FVector2D(1.0, 0.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("%s -> %s"), *Key.ToString(), *Got.ToString()), Got.Equals(Expected, 1e-6));
	}

	bool RequireAssets()
	{
		if (!Actions.IsComplete())
		{
			AddError(TEXT("BP_Ship input assets are missing; run Scripts/Editor/Setup/setup_input_assets.py"));
			return false;
		}
		return true;
	}

END_DEFINE_SPEC(FShipInputActionsSpec)

void FShipInputActionsSpec::Define()
{
	BeforeEach([this]()
	{
		// The input assets are wired on BP_Ship; read them from its class defaults.
		Actions = FShipInputActions();
		if (const UClass* ShipClass = LoadClass<AShipPawn>(nullptr, TEXT("/Game/Flight/BP_Ship.BP_Ship_C")))
		{
			Actions = GetDefault<AShipPawn>(ShipClass)->GetInputActions();
		}
	});

	It("wires every input asset from /Game/Flight/Input on BP_Ship", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		const UObject* Assets[] = { Actions.Translate, Actions.Look, Actions.LookMouse, Actions.ThrustUp,
			Actions.ThrustDown, Actions.AutoLevel, Actions.Brake, Actions.ToggleGravity, Actions.Respawn, Actions.Context };
		for (const UObject* Asset : Assets)
		{
			TestTrue(*FString::Printf(TEXT("%s is under /Game/Flight/Input"), *Asset->GetPathName()),
				Asset->GetPathName().StartsWith(TEXT("/Game/Flight/Input/")));
		}
	});

	It("creates each action with its value type", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		TestTrue(TEXT("Translate"), Actions.Translate->ValueType == EInputActionValueType::Axis2D);
		TestTrue(TEXT("Look"), Actions.Look->ValueType == EInputActionValueType::Axis2D);
		TestTrue(TEXT("LookMouse"), Actions.LookMouse->ValueType == EInputActionValueType::Axis2D);
		TestTrue(TEXT("ThrustUp"), Actions.ThrustUp->ValueType == EInputActionValueType::Axis1D);
		TestTrue(TEXT("ThrustDown"), Actions.ThrustDown->ValueType == EInputActionValueType::Axis1D);
		TestTrue(TEXT("AutoLevel"), Actions.AutoLevel->ValueType == EInputActionValueType::Boolean);
		TestTrue(TEXT("Brake"), Actions.Brake->ValueType == EInputActionValueType::Boolean);
		TestTrue(TEXT("ToggleGravity"), Actions.ToggleGravity->ValueType == EInputActionValueType::Boolean);
		TestTrue(TEXT("Respawn"), Actions.Respawn->ValueType == EInputActionValueType::Boolean);
	});

	It("accumulates Translate so chords add up and opposites cancel", [this]()
	{
		if (RequireAssets())
		{
			TestTrue(TEXT("Translate"), Actions.Translate->AccumulationBehavior == EInputActionAccumulationBehavior::Cumulative);
		}
	});

	It("maps the gamepad", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		TestNotNull(TEXT("left stick"), Find(Actions.Translate, EKeys::Gamepad_Left2D));
		TestNotNull(TEXT("right stick"), Find(Actions.Look, EKeys::Gamepad_Right2D));
		TestNotNull(TEXT("RT"), Find(Actions.ThrustUp, EKeys::Gamepad_RightTriggerAxis));
		TestNotNull(TEXT("LT"), Find(Actions.ThrustDown, EKeys::Gamepad_LeftTriggerAxis));
		TestNotNull(TEXT("Y"), Find(Actions.AutoLevel, EKeys::Gamepad_FaceButton_Top));
		TestNotNull(TEXT("X"), Find(Actions.Brake, EKeys::Gamepad_FaceButton_Left));
		TestNotNull(TEXT("View"), Find(Actions.ToggleGravity, EKeys::Gamepad_Special_Left));
		TestNotNull(TEXT("D-pad down"), Find(Actions.Respawn, EKeys::Gamepad_DPad_Down));
	});

	It("has no roll bindings (the original game has none)", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		for (const FEnhancedActionKeyMapping& Mapping : Actions.Context->GetMappings())
		{
			TestFalse(*FString::Printf(TEXT("%s bound"), *Mapping.Key.ToString()),
				Mapping.Key == EKeys::Gamepad_RightShoulder || Mapping.Key == EKeys::Gamepad_LeftShoulder
				|| Mapping.Key == EKeys::Q || Mapping.Key == EKeys::E);
		}
	});

	It("maps the keyboard and mouse", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		Expect2D(EKeys::W, FVector2D(0.0, 1.0));
		Expect2D(EKeys::S, FVector2D(0.0, -1.0));
		Expect2D(EKeys::D, FVector2D(1.0, 0.0));
		Expect2D(EKeys::A, FVector2D(-1.0, 0.0));
		TestNotNull(TEXT("Left Alt"), Find(Actions.ThrustUp, EKeys::LeftAlt));
		TestNotNull(TEXT("Left Ctrl"), Find(Actions.ThrustDown, EKeys::LeftControl));
		TestNotNull(TEXT("R"), Find(Actions.AutoLevel, EKeys::R));
		TestNotNull(TEXT("F"), Find(Actions.Brake, EKeys::F));
		TestNotNull(TEXT("G"), Find(Actions.ToggleGravity, EKeys::G));
		TestNotNull(TEXT("Backspace"), Find(Actions.Respawn, EKeys::BackSpace));
		TestNotNull(TEXT("mouse"), Find(Actions.LookMouse, EKeys::Mouse2D));
	});

	It("has exactly the designed mappings", [this]()
	{
		if (RequireAssets())
		{
			TestEqual(TEXT("mapping count"), Actions.Context->GetMappings().Num(), 19);
		}
	});

	It("reads the right stick pushed up as +Y, as it does the mouse moved up", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		// The engine reports the right stick's Y as + down (the left stick's and the mouse's as + up).
		const FVector2D StickUp = Press(Actions.Look, EKeys::Gamepad_Right2D, FInputActionValue(FVector2D(0.3, -1.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("right stick up -> %s"), *StickUp.ToString()), StickUp.Equals(FVector2D(0.3, 1.0), 1e-6));
		const FVector2D MouseUp = Press(Actions.LookMouse, EKeys::Mouse2D, FInputActionValue(FVector2D(0.0, 1.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("mouse up -> %s"), *MouseUp.ToString()), MouseUp.Equals(FVector2D(0.0, 1.0), 1e-6));
	});

	It("leaves stick deadzones to FlightMath", [this]()
	{
		const UInputSettings* Settings = UInputSettings::GetInputSettings();
		for (const TCHAR* Axis : { TEXT("Gamepad_LeftX"), TEXT("Gamepad_LeftY"), TEXT("Gamepad_RightX"), TEXT("Gamepad_RightY") })
		{
			const FInputAxisConfigEntry* Entry = Settings->AxisConfig.FindByPredicate(
				[Axis](const FInputAxisConfigEntry& E) { return E.AxisKeyName == FName(Axis); });
			if (TestNotNull(*FString::Printf(TEXT("%s configured"), Axis), Entry))
			{
				TestEqual(*FString::Printf(TEXT("%s engine deadzone"), Axis), Entry->AxisProperties.DeadZone, 0.f);
			}
		}
	});
}

#endif
