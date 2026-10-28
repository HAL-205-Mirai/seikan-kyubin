#include "Misc/AutomationTest.h"
#include "EnhancedActionKeyMapping.h"
#include "Flight/Input/ShipInputActions.h"
#include "Flight/Ship/ShipPawn.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDriveInputActionsSpec, "FCS.Flight.Input.DriveInputActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipInputActions Ship;
	FJetInputActions Jet;
	FDriveInputActions Drive;

	bool RequireAssets()
	{
		if (!Ship.IsComplete() || !Jet.IsComplete() || !Drive.IsComplete())
		{
			AddError(TEXT("BP_Ship Drive input assets are missing; run Scripts/Editor/Setup/setup_input_assets.py"));
			return false;
		}
		return true;
	}

	const FEnhancedActionKeyMapping* Find(const UInputAction* Action, const FKey& Key) const
	{
		for (const FEnhancedActionKeyMapping& Mapping : Drive.Context->GetMappings())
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

	void ExpectMove(const FKey& Key, const FVector2D& Expected)
	{
		const FVector2D Got = Press(Drive.Move, Key, FInputActionValue(FVector2D(1.0, 0.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("%s -> %s"), *Key.ToString(), *Got.ToString()), Got.Equals(Expected, 1e-6));
	}

	void ExpectThrottle(const FKey& Key, float Expected)
	{
		TestEqual(*FString::Printf(TEXT("%s throttle"), *Key.ToString()), Press(Jet.Throttle, Key, FInputActionValue(1.f)).Get<float>(), Expected);
	}

	void ExpectMapped(const UInputAction* Action, const FKey& Key)
	{
		TestNotNull(*FString::Printf(TEXT("%s -> %s"), *Key.ToString(), Action ? *Action->GetName() : TEXT("?")), Find(Action, Key));
	}

END_DEFINE_SPEC(FDriveInputActionsSpec)

void FDriveInputActionsSpec::Define()
{
	BeforeEach([this]()
	{
		Ship = FShipInputActions();
		Jet = FJetInputActions();
		Drive = FDriveInputActions();
		if (const UClass* ShipClass = LoadClass<AShipPawn>(nullptr, TEXT("/Game/Flight/BP_Ship.BP_Ship_C")))
		{
			const AShipPawn* Defaults = GetDefault<AShipPawn>(ShipClass);
			Ship = Defaults->GetInputActions();
			Jet = Defaults->GetJetInputActions();
			Drive = Defaults->GetDriveInputActions();
		}
	});

	It("wires IA_DriveMove and IMC_Drive from /Game/Flight/Input on BP_Ship", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		TestEqual(TEXT("move"), Drive.Move->GetPathName(), FString(TEXT("/Game/Flight/Input/IA_DriveMove.IA_DriveMove")));
		TestEqual(TEXT("context"), Drive.Context->GetPathName(), FString(TEXT("/Game/Flight/Input/IMC_Drive.IMC_Drive")));
	});

	It("accumulates the 2D move so chords add up and opposite keys cancel", [this]()
	{
		if (RequireAssets())
		{
			TestTrue(TEXT("Axis2D"), Drive.Move->ValueType == EInputActionValueType::Axis2D);
			TestTrue(TEXT("cumulative"), Drive.Move->AccumulationBehavior == EInputActionAccumulationBehavior::Cumulative);
		}
	});

	It("maps the gamepad: left stick drives, right stick aims, triggers set the throttle", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		ExpectMapped(Drive.Move, EKeys::Gamepad_Left2D);
		ExpectMapped(Ship.Look, EKeys::Gamepad_Right2D);
		ExpectThrottle(EKeys::Gamepad_RightTriggerAxis, 1.f);
		ExpectThrottle(EKeys::Gamepad_LeftTriggerAxis, -1.f);
		ExpectMapped(Jet.Afterburner, EKeys::Gamepad_FaceButton_Bottom);
		ExpectMapped(Ship.ToggleGravity, EKeys::Gamepad_Special_Left);
		ExpectMapped(Ship.Respawn, EKeys::Gamepad_DPad_Down);
	});

	It("aims with the right stick pushed up as the mouse moved up: both +Y", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		// The engine reports the right stick's Y as + down (the left stick's and the mouse's as + up).
		const FVector2D StickUp = Press(Ship.Look, EKeys::Gamepad_Right2D, FInputActionValue(FVector2D(0.3, -1.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("right stick up -> %s"), *StickUp.ToString()), StickUp.Equals(FVector2D(0.3, 1.0), 1e-6));
	});

	It("maps the keyboard and mouse: WASD drives, the mouse aims", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		ExpectMove(EKeys::W, FVector2D(0.0, 1.0));
		ExpectMove(EKeys::S, FVector2D(0.0, -1.0));
		ExpectMove(EKeys::D, FVector2D(1.0, 0.0));
		ExpectMove(EKeys::A, FVector2D(-1.0, 0.0));
		// Enhanced Input reports moving the mouse up as +Y; IMC_Drive passes it through, so it aims the nose up.
		const FVector2D MouseUp = Press(Ship.LookMouse, EKeys::Mouse2D, FInputActionValue(FVector2D(0.0, 1.0))).Get<FVector2D>();
		TestTrue(*FString::Printf(TEXT("mouse up -> %s"), *MouseUp.ToString()), MouseUp.Equals(FVector2D(0.0, 1.0), 1e-6));
		ExpectThrottle(EKeys::LeftShift, 1.f);
		ExpectThrottle(EKeys::LeftControl, -1.f);
		ExpectMapped(Jet.Afterburner, EKeys::SpaceBar);
		ExpectMapped(Ship.ToggleGravity, EKeys::G);
		ExpectMapped(Ship.Respawn, EKeys::BackSpace);
	});

	It("has exactly the designed mappings: no attitude keys, free look, auto-level or pause keys", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		TestEqual(TEXT("mapping count"), Drive.Context->GetMappings().Num(), 17);
		const TSet<const UInputAction*> Unused = { Ship.Translate.Get(), Ship.ThrustUp.Get(), Ship.ThrustDown.Get(), Ship.AutoLevel.Get(),
			Jet.Pitch.Get(), Jet.Roll.Get(), Jet.Yaw.Get(), Jet.FreeLook.Get(), Jet.Look.Get(), Jet.LookStick.Get() };
		for (const FEnhancedActionKeyMapping& Mapping : Drive.Context->GetMappings())
		{
			TestFalse(*FString::Printf(TEXT("%s maps %s"), *Mapping.Key.ToString(), *GetNameSafe(Mapping.Action)), Unused.Contains(Mapping.Action.Get()));
			TestFalse(*FString::Printf(TEXT("%s is a pause key"), *Mapping.Key.ToString()),
				Mapping.Key == EKeys::Escape || Mapping.Key == EKeys::P || Mapping.Key == EKeys::Gamepad_Special_Right);
		}
	});
}

#endif
