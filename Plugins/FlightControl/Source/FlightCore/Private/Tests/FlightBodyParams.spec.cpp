#include "Misc/AutomationTest.h"
#include "FlightBodyParams.h"
#include "FlightCoreLimits.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightBodyParamsSpec, "FlightControl.Core.FlightBodyParams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFlightBodyParamsSpec)

void FFlightBodyParamsSpec::Define()
{
	It("defaults to a centred model whose nose is +X", [this]()
	{
		const FFlightBodyParams P;
		TestEqual(TEXT("MeshYawOffsetDeg"), P.MeshYawOffsetDeg, 0.f);
		TestEqual(TEXT("GroundClearance"), P.GroundClearance, 0.f);
	});

	It("keeps af98902's input, contact and camera-probe defaults", [this]()
	{
		const FFlightBodyParams P;
		TestEqual(TEXT("StickDeadzone"), P.StickDeadzone, 0.15f);
		TestEqual(TEXT("StickExponent"), P.StickExponent, 1.5f);
		TestEqual(TEXT("TriggerDeadzone"), P.TriggerDeadzone, 0.05f);
		TestEqual(TEXT("CameraProbeRadius"), P.CameraProbeRadius, 0.12f);
		TestEqual(TEXT("Friction"), P.Friction, 0.8f);
		TestEqual(TEXT("Restitution"), P.Restitution, 0.2f);
		TestEqual(TEXT("ContactWindow"), P.ContactWindow, 0.25f);
		TestEqual(TEXT("ContactAltitude"), P.ContactAltitude, 0.25f);
		TestEqual(TEXT("LandedMaxSpeed"), P.LandedMaxSpeed, 0.5f);
		TestEqual(TEXT("LandedMaxAngularSpeed"), P.LandedMaxAngularSpeed, 5.f);
		TestEqual(TEXT("LandedHoldTime"), P.LandedHoldTime, 0.5f);
		TestEqual(TEXT("MinImpactSpeed"), P.MinImpactSpeed, 0.3f);
		TestEqual(TEXT("ImpactWarnSpeed"), P.ImpactWarnSpeed, 3.f);
		TestEqual(TEXT("ImpactDangerSpeed"), P.ImpactDangerSpeed, 8.f);
		TestEqual(TEXT("AltitudeTraceRange"), P.AltitudeTraceRange, 10000.f);
	});

#if WITH_METADATA
	It("repeats its FlightCoreLimits bounds in the ClampMin/ClampMax metadata", [this]()
	{
		const auto ExpectMeta = [this](const FName Property, const TCHAR* Key, float Expected)
		{
			const FProperty* Prop = FFlightBodyParams::StaticStruct()->FindPropertyByName(Property);
			const FString What = FString::Printf(TEXT("%s %s"), *Property.ToString(), Key);
			if (TestNotNull(*What, Prop) && TestTrue(*(What + TEXT(" is set")), Prop->HasMetaData(Key)))
			{
				TestEqual(*What, Prop->GetFloatMetaData(Key), Expected);
			}
		};
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightBodyParams, StickDeadzone), TEXT("ClampMax"), FlightCoreLimits::MaxDeadzone);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightBodyParams, TriggerDeadzone), TEXT("ClampMax"), FlightCoreLimits::MaxDeadzone);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightBodyParams, StickExponent), TEXT("ClampMin"), FlightCoreLimits::MinStickExponent);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Restitution), TEXT("ClampMax"), 1.f);
	});
#endif
}

#endif
