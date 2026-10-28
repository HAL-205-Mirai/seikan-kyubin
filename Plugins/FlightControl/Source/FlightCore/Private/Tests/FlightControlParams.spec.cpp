#include "Misc/AutomationTest.h"
#include "FlightControlParams.h"
#include "FlightControlTuning.h"
#include "FlightCoreLimits.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightControlParamsSpec, "FlightControl.Core.FlightControlParams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFlightControlParamsSpec)

void FFlightControlParamsSpec::Define()
{
	It("defaults to the design's turn, pitch and visual tilt values", [this]()
	{
		const FFlightControlParams C;
		TestEqual(TEXT("TurnRate"), C.TurnRate, 60.f);
		TestEqual(TEXT("PitchRate"), C.PitchRate, 65.f);
		TestEqual(TEXT("MaxVisualRoll"), C.MaxVisualRoll, 70.f);
		TestEqual(TEXT("MaxVisualPitch"), C.MaxVisualPitch, 20.f);
		TestEqual(TEXT("VisualTiltSpeed"), C.VisualTiltSpeed, 8.f);
	});

	It("keeps af98902's speed, pitch limit, level-off, controller, camera and free look defaults", [this]()
	{
		const FFlightControlParams C;
		TestEqual(TEXT("Acceleration"), C.Acceleration, 20.f);
		TestEqual(TEXT("Deceleration"), C.Deceleration, 20.f);
		TestEqual(TEXT("TopSpeed"), C.TopSpeed, 120.f);
		TestEqual(TEXT("AfterburnerMultiplier"), C.AfterburnerMultiplier, 1.8f);
		TestEqual(TEXT("AlignGain"), C.AlignGain, 8.f);
		TestFalse(TEXT("bInvertPitch"), C.bInvertPitch);
		TestEqual(TEXT("ControlInterpSpeed"), C.ControlInterpSpeed, 5.f);
		TestEqual(TEXT("MaxAngularAccel"), C.MaxAngularAccel, 720.f);
		TestEqual(TEXT("AutoLevelGain"), C.AutoLevelGain, 2.5f);
		TestEqual(TEXT("MaxPitch"), C.MaxPitch, 80.f);
		TestEqual(TEXT("PitchLimitGain"), C.PitchLimitGain, 2.5f);
		TestEqual(TEXT("ArmLength"), C.ArmLength, 14.f);
		TestEqual(TEXT("CameraHeight"), C.CameraHeight, 2.5f);
		TestEqual(TEXT("CameraLagSpeed"), C.CameraLagSpeed, 10.f);
		TestEqual(TEXT("CameraRotationLagSpeed"), C.CameraRotationLagSpeed, 12.f);
		TestFalse(TEXT("bCameraCollisionTest"), C.bCameraCollisionTest);
		TestEqual(TEXT("BaseFOV"), C.BaseFOV, 90.f);
		TestEqual(TEXT("AfterburnerFOVBonus"), C.AfterburnerFOVBonus, 14.f);
		TestEqual(TEXT("FOVInterpSpeed"), C.FOVInterpSpeed, 4.f);
		TestEqual(TEXT("FreeLookSensitivity"), C.FreeLookSensitivity, 6.6f);
		TestEqual(TEXT("FreeLookStickRate"), C.FreeLookStickRate, 140.f);
		TestEqual(TEXT("FreeLookReturnSpeed"), C.FreeLookReturnSpeed, 8.f);
		TestEqual(TEXT("FreeLookYawLimit"), C.FreeLookYawLimit, 170.f);
		TestEqual(TEXT("FreeLookPitchLimit"), C.FreeLookPitchLimit, 80.f);
		TestFalse(TEXT("bInvertFreeLookPitch"), C.bInvertFreeLookPitch);
		TestEqual(TEXT("StickLookEngageThreshold"), C.StickLookEngageThreshold, 0.05f);
	});

	It("is part of the tuning asset", [this]()
	{
		TestEqual(TEXT("Control.TurnRate"), GetDefault<UFlightControlTuning>()->Control.TurnRate, 60.f);
	});

#if WITH_METADATA
	It("repeats every FlightCoreLimits bound in the ClampMin/ClampMax metadata", [this]()
	{
		const auto ExpectMeta = [this](const FName Property, const TCHAR* Key, float Expected)
		{
			const FProperty* Prop = FFlightControlParams::StaticStruct()->FindPropertyByName(Property);
			const FString What = FString::Printf(TEXT("%s %s"), *Property.ToString(), Key);
			if (TestNotNull(*What, Prop) && TestTrue(*(What + TEXT(" is set")), Prop->HasMetaData(Key)))
			{
				TestEqual(*What, Prop->GetFloatMetaData(Key), Expected);
			}
		};
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, AfterburnerMultiplier), TEXT("ClampMin"), FlightCoreLimits::MinAfterburnerMultiplier);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, MaxPitch), TEXT("ClampMax"), FlightCoreLimits::MaxPitch);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, MaxVisualRoll), TEXT("ClampMax"), FlightCoreLimits::MaxVisualRoll);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, MaxVisualPitch), TEXT("ClampMax"), FlightCoreLimits::MaxVisualPitch);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, BaseFOV), TEXT("ClampMin"), FlightCoreLimits::MinCameraFOV);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, BaseFOV), TEXT("ClampMax"), FlightCoreLimits::MaxCameraFOV);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, FreeLookYawLimit), TEXT("ClampMax"), FlightCoreLimits::MaxFreeLookYaw);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, FreeLookPitchLimit), TEXT("ClampMax"), FlightCoreLimits::MaxFreeLookPitch);
	});
#endif
}

#endif
