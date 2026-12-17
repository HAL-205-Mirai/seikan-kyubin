#include "Misc/AutomationTest.h"
#include "Flight/Input/FlightInputSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSettingsSaveSlotsSpec, "SKKB.Flight.Input.SettingsSaveSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FSettingsSaveSlotsSpec)

void FSettingsSaveSlotsSpec::Define()
{
	It("uses the SKKB save slot", [this]()
	{
		TestEqualSensitive(TEXT("settings save slot"), UFlightInputSettings::SaveSlot, FString(TEXT("SKKBSettings")));
	});
}

#endif
