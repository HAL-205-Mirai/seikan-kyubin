#include "Misc/AutomationTest.h"
#include "Flight/Control/Drive/DriveControlParams.h"
#include "Flight/Control/FlightTuning.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDriveControlParamsSpec, "FCS.Flight.Control.Drive.DriveControlParams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FDriveControlParamsSpec)

void FDriveControlParamsSpec::Define()
{
	It("defaults to the design's values", [this]()
	{
		const FDriveControlParams D;
		TestEqual(TEXT("TurnRate"), D.TurnRate, 60.f);
		TestEqual(TEXT("AimYawRate"), D.AimYawRate, 90.f);
		TestEqual(TEXT("AimPitchRate"), D.AimPitchRate, 70.f);
		TestEqual(TEXT("MaxPitch"), D.MaxPitch, 80.f);
		TestEqual(TEXT("LevelGain"), D.LevelGain, 2.5f);
		TestEqual(TEXT("StickThrustAccel"), D.StickThrustAccel, 10.f);
		TestEqual(TEXT("MaxReverseSpeed"), D.MaxReverseSpeed, 10.f);
		TestFalse(TEXT("bInvertPitch: mouse / stick up raises the nose"), D.bInvertPitch);
	});

	It("is part of the tuning asset", [this]()
	{
		TestEqual(TEXT("DriveParams.MaxPitch"), GetDefault<UFlightTuning>()->DriveParams.MaxPitch, 80.f);
	});

#if WITH_METADATA
	It("repeats every FlightParamLimits bound in the ClampMin/ClampMax metadata", [this]()
	{
		const auto ExpectMeta = [this](const FName Property, const TCHAR* Key, float Expected)
		{
			const FProperty* Prop = FDriveControlParams::StaticStruct()->FindPropertyByName(Property);
			const FString What = FString::Printf(TEXT("%s %s"), *Property.ToString(), Key);
			if (TestNotNull(*What, Prop) && TestTrue(*(What + TEXT(" is set")), Prop->HasMetaData(Key)))
			{
				TestEqual(*What, Prop->GetFloatMetaData(Key), Expected);
			}
		};
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FDriveControlParams, MaxPitch), TEXT("ClampMax"), FlightParamLimits::MaxDrivePitch);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FDriveControlParams, MaxReverseSpeed), TEXT("ClampMin"), FlightParamLimits::MinReferenceSpeed);
	});
#endif
}

#endif
