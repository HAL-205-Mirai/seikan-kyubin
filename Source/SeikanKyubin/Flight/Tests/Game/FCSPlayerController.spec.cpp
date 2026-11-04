#include "Misc/AutomationTest.h"
#include "EnhancedActionKeyMapping.h"
#include "Flight/Game/FCSPlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace FCSPlayerControllerSpec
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

BEGIN_DEFINE_SPEC(FFCSPlayerControllerSpec, "FCS.Flight.Game.FCSPlayerController",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const UInputAction* Pause = nullptr;
	const UInputMappingContext* Global = nullptr;

	bool RequireAssets()
	{
		if (!Pause || !Global)
		{
			AddError(TEXT("BP_FCSPlayerController pause input is missing; run Scripts/Editor/Setup/setup_input_assets.py"));
			return false;
		}
		return true;
	}

END_DEFINE_SPEC(FFCSPlayerControllerSpec)

void FFCSPlayerControllerSpec::Define()
{
	BeforeEach([this]()
	{
		Pause = nullptr;
		Global = nullptr;
		if (const UClass* PCClass = LoadClass<AFCSPlayerController>(nullptr, TEXT("/Game/Flight/BP_FCSPlayerController.BP_FCSPlayerController_C")))
		{
			Pause = GetDefault<AFCSPlayerController>(PCClass)->GetPauseAction();
			Global = GetDefault<AFCSPlayerController>(PCClass)->GetGlobalContext();
		}
	});

	It("wires IA_Pause and IMC_Global on BP_FCSPlayerController", [this]()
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
			TestNotNull(*FString::Printf(TEXT("mapping for %s"), *Key.ToString()), FCSPlayerControllerSpec::Find(Global, Pause, Key));
		}
	});
}

#endif
