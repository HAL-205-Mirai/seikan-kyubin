#include "Misc/AutomationTest.h"

#include "Flight/Control/ShipControlMode.h"
#include "Flight/Ship/FlightShipQuery.h"
#include "Ship/SeikanShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipQuerySpec, "SeikanKyubin.Ship.Query",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSeikanShipQuerySpec)

void FSeikanShipQuerySpec::Define()
{
	It("the plugin ship answers the flight ship query without the prototype's systems", [this]()
	{
		// The plugin ship has no modes, no delivery HUD and no respawn hold: the pause menu and the key overlay
		// hide what would only tune the old systems.
		IFlightShipQuery* const Ship = Cast<IFlightShipQuery>(GetMutableDefault<ASeikanShipPawn>());
		if (!TestNotNull(TEXT("ASeikanShipPawn implements IFlightShipQuery"), Ship))
		{
			return;
		}
		TestFalse(TEXT("the plugin ship has no control modes"), Ship->HasControlModes());
		TestFalse(TEXT("the plugin ship has no delivery HUD"), Ship->IsDeliveryHUDActive());
		TestTrue(TEXT("the plugin ship has no respawn hold progress"), Ship->GetRespawnProgress() == 0.f);
		Ship->SetControlMode(EShipControlMode::Drive);
		// GetControlMode() means nothing while HasControlModes() is false; the pause menu has no mode rows to read it.
		TestTrue(TEXT("the plugin ship ignores the mode switch and stays at Jet"), Ship->GetControlMode() == EShipControlMode::Jet);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS