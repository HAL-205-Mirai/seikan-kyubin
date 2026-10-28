#include "Misc/AutomationTest.h"
#include "EnhancedActionKeyMapping.h"
#include "Flight/Game/FCSPlayerController.h"
#include "Flight/Input/BindingCatalog.h"
#include "Flight/Input/ShipInputActions.h"
#include "Flight/Ship/ShipPawn.h"
#include "InputMappingContext.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBindingAssetsSpec, "FCS.Flight.Input.BindingAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const UInputMappingContext* ShipContext = nullptr;
	const UInputMappingContext* JetContext = nullptr;
	const UInputMappingContext* DriveContext = nullptr;

	bool RequireAssets()
	{
		if (!ShipContext || !JetContext || !DriveContext)
		{
			AddError(TEXT("BP_Ship's mapping contexts are missing; run Scripts/Editor/Setup/setup_input_assets.py"));
			return false;
		}
		return true;
	}

	/** Context's player-mappable mappings must be exactly the catalog's Mode entries with their default keys; only FixedKeys stay unnamed. */
	void ExpectMatchesCatalog(const UInputMappingContext* Context, EShipControlMode Mode, const TArray<FKey>& FixedKeys)
	{
		const FString ContextName = Context->GetName();
		TSet<FName> Seen;
		TArray<FString> Fixed;
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (!Mapping.IsPlayerMappable())
			{
				Fixed.Add(Mapping.Key.ToString());
				continue;
			}
			const FName Name = Mapping.GetMappingName();
			const FBindingEntry* Entry = BindingCatalog::Find(Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s: %s is in the catalog"), *ContextName, *Name.ToString()), Entry))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s: %s belongs to this mode"), *ContextName, *Name.ToString()), Entry->Mode == Mode);
			TestEqual(*FString::Printf(TEXT("%s: %s default key"), *ContextName, *Name.ToString()), Mapping.Key.ToString(), Entry->DefaultKey.ToString());
			TestFalse(*FString::Printf(TEXT("%s: %s appears once"), *ContextName, *Name.ToString()), Seen.Contains(Name));
			Seen.Add(Name);
		}
		int32 Expected = 0;
		for (const FBindingEntry& Entry : BindingCatalog::Entries())
		{
			Expected += Entry.Mode == Mode ? 1 : 0;
		}
		TestEqual(*FString::Printf(TEXT("%s rebindable mappings"), *ContextName), Seen.Num(), Expected);
		TArray<FString> ExpectedFixed;
		for (const FKey& Key : FixedKeys)
		{
			ExpectedFixed.Add(Key.ToString());
		}
		Fixed.Sort();
		ExpectedFixed.Sort();
		TestEqual(*FString::Printf(TEXT("%s fixed keys"), *ContextName), FString::Join(Fixed, TEXT(",")), FString::Join(ExpectedFixed, TEXT(",")));
	}

END_DEFINE_SPEC(FBindingAssetsSpec)

void FBindingAssetsSpec::Define()
{
	BeforeEach([this]()
	{
		ShipContext = nullptr;
		JetContext = nullptr;
		DriveContext = nullptr;
		if (const UClass* ShipClass = LoadClass<AShipPawn>(nullptr, TEXT("/Game/Flight/BP_Ship.BP_Ship_C")))
		{
			ShipContext = GetDefault<AShipPawn>(ShipClass)->GetInputActions().Context;
			JetContext = GetDefault<AShipPawn>(ShipClass)->GetJetInputActions().Context;
			DriveContext = GetDefault<AShipPawn>(ShipClass)->GetDriveInputActions().Context;
		}
	});

	It("makes IMC_Ship's mappings rebindable under the catalog names, leaving the sticks and the mouse fixed", [this]()
	{
		if (RequireAssets())
		{
			ExpectMatchesCatalog(ShipContext, EShipControlMode::OuterWilds, { EKeys::Gamepad_Left2D, EKeys::Gamepad_Right2D, EKeys::Mouse2D });
		}
	});

	It("makes IMC_Jet's mappings rebindable under the catalog names, leaving the sticks and the mouse fixed", [this]()
	{
		if (RequireAssets())
		{
			ExpectMatchesCatalog(JetContext, EShipControlMode::Jet, { EKeys::Gamepad_LeftY, EKeys::Gamepad_LeftX, EKeys::Gamepad_Right2D, EKeys::Mouse2D });
		}
	});

	It("makes IMC_Drive's mappings rebindable under the catalog names, leaving the sticks and the mouse fixed", [this]()
	{
		if (RequireAssets())
		{
			ExpectMatchesCatalog(DriveContext, EShipControlMode::Drive, { EKeys::Gamepad_Left2D, EKeys::Gamepad_Right2D, EKeys::Mouse2D });
		}
	});

	It("leaves the pause keys fixed", [this]()
	{
		const UClass* PCClass = LoadClass<AFCSPlayerController>(nullptr, TEXT("/Game/Flight/BP_FCSPlayerController.BP_FCSPlayerController_C"));
		const UInputMappingContext* Global = PCClass ? GetDefault<AFCSPlayerController>(PCClass)->GetGlobalContext() : nullptr;
		if (TestNotNull(TEXT("IMC_Global"), Global))
		{
			for (const FEnhancedActionKeyMapping& Mapping : Global->GetMappings())
			{
				TestFalse(*FString::Printf(TEXT("%s is not rebindable"), *Mapping.Key.ToString()), Mapping.IsPlayerMappable());
			}
		}
	});
}

#endif
