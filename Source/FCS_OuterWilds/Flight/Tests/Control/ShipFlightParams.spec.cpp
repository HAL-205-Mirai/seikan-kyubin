#include "Misc/AutomationTest.h"
#include "Flight/Control/ShipFlightParams.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShipFlightParamsSpec, "FCS.Flight.Control.ShipFlightParams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FShipFlightParamsSpec)

void FShipFlightParamsSpec::Define()
{
	It("defaults the mouse look to 0.15 per unit of mouse delta (what 3x gave before the scale changed)", [this]()
	{
		TestEqual(TEXT("MouseSensitivity"), FShipFlightParams().MouseSensitivity, 0.15f);
	});

	It("gives the brake twice the thrusters' 20 m/s^2, and a quarter-second time constant near rest", [this]()
	{
		TestEqual(TEXT("BrakeAccel"), FShipFlightParams().BrakeAccel, 40.f);
		TestEqual(TEXT("BrakeGain"), FShipFlightParams().BrakeGain, 4.f);
	});

#if WITH_METADATA
	It("repeats its FlightParamLimits bounds in the ClampMin/ClampMax metadata", [this]()
	{
		const auto ExpectMeta = [this](const FName Property, const TCHAR* Key, float Expected)
		{
			const FProperty* Prop = FShipFlightParams::StaticStruct()->FindPropertyByName(Property);
			const FString What = FString::Printf(TEXT("%s %s"), *Property.ToString(), Key);
			if (TestNotNull(*What, Prop) && TestTrue(*(What + TEXT(" is set")), Prop->HasMetaData(Key)))
			{
				TestEqual(*What, Prop->GetFloatMetaData(Key), Expected);
			}
		};
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FShipFlightParams, StickDeadzone), TEXT("ClampMax"), FlightParamLimits::MaxDeadzone);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FShipFlightParams, TriggerDeadzone), TEXT("ClampMax"), FlightParamLimits::MaxDeadzone);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FShipFlightParams, StickExponent), TEXT("ClampMin"), FlightParamLimits::MinStickExponent);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FShipFlightParams, CameraFOV), TEXT("ClampMin"), FlightParamLimits::MinCameraFOV);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FShipFlightParams, CameraFOV), TEXT("ClampMax"), FlightParamLimits::MaxCameraFOV);
	});
#endif
}

#endif
