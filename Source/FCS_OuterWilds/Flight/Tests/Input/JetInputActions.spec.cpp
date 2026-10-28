#include "Misc/AutomationTest.h"
#include "EnhancedActionKeyMapping.h"
#include "Flight/Input/ShipInputActions.h"
#include "Flight/Ship/ShipPawn.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace JetInputActionsSpec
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

	/** Runs a mapping's modifiers on a unit 1D press, as Enhanced Input does. */
	float Press1D(const FEnhancedActionKeyMapping& Mapping)
	{
		FInputActionValue Value(1.f);
		for (const TObjectPtr<UInputModifier>& Modifier : Mapping.Modifiers)
		{
			Value = Modifier->ModifyRaw(nullptr, Value, 0.f);
		}
		return Value.Get<float>();
	}
}

BEGIN_DEFINE_SPEC(FJetInputActionsSpec, "FCS.Flight.Input.JetInputActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FShipInputActions Ship;
	FJetInputActions Jet;

	bool RequireAssets()
	{
		if (!Ship.IsComplete() || !Jet.IsComplete())
		{
			AddError(TEXT("BP_Ship Jet input assets are missing; run Scripts/Editor/Setup/setup_input_assets.py"));
			return false;
		}
		return true;
	}

	void ExpectAxis(const UInputAction* Action, const FKey& Key, float Expected)
	{
		const FEnhancedActionKeyMapping* Mapping = JetInputActionsSpec::Find(Jet.Context, Action, Key);
		if (TestNotNull(*FString::Printf(TEXT("mapping for %s"), *Key.ToString()), Mapping))
		{
			TestEqual(*FString::Printf(TEXT("%s press"), *Key.ToString()), JetInputActionsSpec::Press1D(*Mapping), Expected);
		}
	}

	void ExpectMapped(const UInputAction* Action, const FKey& Key)
	{
		TestNotNull(*FString::Printf(TEXT("mapping for %s"), *Key.ToString()), JetInputActionsSpec::Find(Jet.Context, Action, Key));
	}

END_DEFINE_SPEC(FJetInputActionsSpec)

void FJetInputActionsSpec::Define()
{
	BeforeEach([this]()
	{
		Ship = FShipInputActions();
		Jet = FJetInputActions();
		if (const UClass* ShipClass = LoadClass<AShipPawn>(nullptr, TEXT("/Game/Flight/BP_Ship.BP_Ship_C")))
		{
			Ship = GetDefault<AShipPawn>(ShipClass)->GetInputActions();
			Jet = GetDefault<AShipPawn>(ShipClass)->GetJetInputActions();
		}
	});

	It("wires every Jet input asset from /Game/Flight/Input on BP_Ship", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		const UObject* Assets[] = { Jet.Pitch, Jet.Roll, Jet.Yaw, Jet.Throttle, Jet.Afterburner, Jet.FreeLook, Jet.Look, Jet.LookStick, Jet.Context };
		for (const UObject* Asset : Assets)
		{
			TestTrue(*FString::Printf(TEXT("%s is under /Game/Flight/Input"), *Asset->GetPathName()),
				Asset->GetPathName().StartsWith(TEXT("/Game/Flight/Input/")));
		}
		TestEqual(TEXT("context"), Jet.Context->GetName(), FString(TEXT("IMC_Jet")));
	});

	It("creates each action with its value type, the axes accumulating so opposite keys cancel", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		for (const UInputAction* Axis : { Jet.Pitch.Get(), Jet.Roll.Get(), Jet.Yaw.Get(), Jet.Throttle.Get() })
		{
			TestTrue(*FString::Printf(TEXT("%s Axis1D"), *Axis->GetName()), Axis->ValueType == EInputActionValueType::Axis1D);
			TestTrue(*FString::Printf(TEXT("%s cumulative"), *Axis->GetName()), Axis->AccumulationBehavior == EInputActionAccumulationBehavior::Cumulative);
		}
		TestTrue(TEXT("Afterburner"), Jet.Afterburner->ValueType == EInputActionValueType::Boolean);
		TestTrue(TEXT("FreeLook"), Jet.FreeLook->ValueType == EInputActionValueType::Boolean);
		TestTrue(TEXT("Look"), Jet.Look->ValueType == EInputActionValueType::Axis2D);
		TestTrue(TEXT("LookStick"), Jet.LookStick->ValueType == EInputActionValueType::Axis2D);
	});

	It("maps the gamepad", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		ExpectAxis(Jet.Pitch, EKeys::Gamepad_LeftY, -1.f); // stick pushed forward = nose down
		ExpectAxis(Jet.Roll, EKeys::Gamepad_LeftX, 1.f);
		ExpectAxis(Jet.Yaw, EKeys::Gamepad_RightShoulder, 1.f);
		ExpectAxis(Jet.Yaw, EKeys::Gamepad_LeftShoulder, -1.f);
		ExpectAxis(Jet.Throttle, EKeys::Gamepad_RightTriggerAxis, 1.f);
		ExpectAxis(Jet.Throttle, EKeys::Gamepad_LeftTriggerAxis, -1.f);
		ExpectMapped(Jet.Afterburner, EKeys::Gamepad_FaceButton_Bottom);
		ExpectMapped(Ship.AutoLevel, EKeys::Gamepad_FaceButton_Top);
		ExpectMapped(Jet.LookStick, EKeys::Gamepad_Right2D);
		ExpectMapped(Ship.ToggleGravity, EKeys::Gamepad_Special_Left);
		ExpectMapped(Ship.Respawn, EKeys::Gamepad_DPad_Down);
	});

	It("turns the free look up with the right stick pushed up, as with the mouse moved up", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		const FEnhancedActionKeyMapping* Stick = JetInputActionsSpec::Find(Jet.Context, Jet.LookStick, EKeys::Gamepad_Right2D);
		if (!TestNotNull(TEXT("right stick"), Stick))
		{
			return;
		}
		// The engine reports the right stick's Y as + down (the left stick's and the mouse's as + up).
		FInputActionValue Value = FInputActionValue(FVector2D(0.3, -1.0));
		for (const TObjectPtr<UInputModifier>& Modifier : Stick->Modifiers)
		{
			Value = Modifier->ModifyRaw(nullptr, Value, 0.f);
		}
		TestTrue(*FString::Printf(TEXT("right stick up -> %s"), *Value.Get<FVector2D>().ToString()), Value.Get<FVector2D>().Equals(FVector2D(0.3, 1.0), 1e-6));
	});

	It("maps the keyboard and mouse", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		ExpectAxis(Jet.Pitch, EKeys::S, 1.f);
		ExpectAxis(Jet.Pitch, EKeys::W, -1.f);
		ExpectAxis(Jet.Roll, EKeys::D, 1.f);
		ExpectAxis(Jet.Roll, EKeys::A, -1.f);
		ExpectAxis(Jet.Yaw, EKeys::E, 1.f);
		ExpectAxis(Jet.Yaw, EKeys::Q, -1.f);
		ExpectAxis(Jet.Throttle, EKeys::LeftShift, 1.f);
		ExpectAxis(Jet.Throttle, EKeys::LeftControl, -1.f);
		ExpectMapped(Jet.Afterburner, EKeys::SpaceBar);
		ExpectMapped(Ship.AutoLevel, EKeys::R);
		ExpectMapped(Jet.FreeLook, EKeys::RightMouseButton);
		ExpectMapped(Jet.Look, EKeys::Mouse2D);
		ExpectMapped(Ship.ToggleGravity, EKeys::G);
		ExpectMapped(Ship.Respawn, EKeys::BackSpace);
	});

	It("has exactly the designed mappings and leaves the pause keys to IMC_Global", [this]()
	{
		if (!RequireAssets())
		{
			return;
		}
		TestEqual(TEXT("mapping count"), Jet.Context->GetMappings().Num(), 25);
		for (const FEnhancedActionKeyMapping& Mapping : Jet.Context->GetMappings())
		{
			TestFalse(*FString::Printf(TEXT("%s is a pause key"), *Mapping.Key.ToString()),
				Mapping.Key == EKeys::Escape || Mapping.Key == EKeys::P || Mapping.Key == EKeys::Gamepad_Special_Right);
		}
	});
}

#endif
