#include "Misc/AutomationTest.h"
#include "Flight/Control/FlightTuning.h"
#include "Flight/Control/Jet/JetControlParams.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FJetControlParamsSpec, "FCS.Flight.Control.Jet.JetControlParams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FJetControlParamsSpec)

void FJetControlParamsSpec::Define()
{
	It("defaults to the spec's values", [this]()
	{
		const FJetControlParams J;
		TestEqual(TEXT("LevelTopSpeed"), J.LevelTopSpeed, 120.f);
		TestEqual(TEXT("MaxThrustAccel"), J.MaxThrustAccel, 19.6f);
		TestEqual(TEXT("AfterburnerMultiplier"), J.AfterburnerMultiplier, 1.8f);
		TestEqual(TEXT("ThrottleChangeRate"), J.ThrottleChangeRate, 0.5f);
		TestEqual(TEXT("AlignGain"), J.AlignGain, 8.f);
		TestEqual(TEXT("CornerSpeed"), J.CornerSpeed, 94.f);
		TestEqual(TEXT("MinTurnFactor"), J.MinTurnFactor, 0.25f);
		TestEqual(TEXT("PitchRate"), J.PitchRate, 65.f);
		TestEqual(TEXT("YawRate"), J.YawRate, 40.f);
		TestEqual(TEXT("RollRate"), J.RollRate, 140.f);
		TestEqual(TEXT("ControlInterpSpeed"), J.ControlInterpSpeed, 5.f);
		TestEqual(TEXT("MaxAngularAccel"), J.MaxAngularAccel, 720.f);
		TestEqual(TEXT("AutoLevelGain"), J.AutoLevelGain, 2.5f);
		TestEqual(TEXT("ArmLength"), J.ArmLength, 14.f);
		TestEqual(TEXT("CameraHeight"), J.CameraHeight, 2.5f);
		TestEqual(TEXT("CameraLagSpeed"), J.CameraLagSpeed, 10.f);
		TestEqual(TEXT("CameraRotationLagSpeed"), J.CameraRotationLagSpeed, 12.f);
		TestFalse(TEXT("bCameraCollisionTest"), J.bCameraCollisionTest);
		TestEqual(TEXT("BaseFOV"), J.BaseFOV, 90.f);
		TestEqual(TEXT("AfterburnerFOVBonus"), J.AfterburnerFOVBonus, 14.f);
		TestEqual(TEXT("FOVInterpSpeed"), J.FOVInterpSpeed, 4.f);
		TestEqual(TEXT("FreeLookSensitivity"), J.FreeLookSensitivity, 6.6f);
		TestEqual(TEXT("FreeLookStickRate"), J.FreeLookStickRate, 140.f);
		TestEqual(TEXT("FreeLookReturnSpeed"), J.FreeLookReturnSpeed, 8.f);
		TestEqual(TEXT("FreeLookYawLimit"), J.FreeLookYawLimit, 170.f);
		TestEqual(TEXT("FreeLookPitchLimit"), J.FreeLookPitchLimit, 80.f);
		TestFalse(TEXT("bInvertFreeLookPitch"), J.bInvertFreeLookPitch);
		TestFalse(TEXT("bInvertPitch"), J.bInvertPitch);
		TestEqual(TEXT("StickLookEngageThreshold"), J.StickLookEngageThreshold, 0.05f);
	});

	It("is part of the tuning asset", [this]()
	{
		TestEqual(TEXT("JetParams.CornerSpeed"), GetDefault<UFlightTuning>()->JetParams.CornerSpeed, 94.f);
	});

#if WITH_METADATA
	It("repeats every FlightParamLimits bound in the ClampMin/ClampMax metadata", [this]()
	{
		const auto ExpectMeta = [this](const FName Property, const TCHAR* Key, float Expected)
		{
			const FProperty* Prop = FJetControlParams::StaticStruct()->FindPropertyByName(Property);
			const FString What = FString::Printf(TEXT("%s %s"), *Property.ToString(), Key);
			if (TestNotNull(*What, Prop) && TestTrue(*(What + TEXT(" is set")), Prop->HasMetaData(Key)))
			{
				TestEqual(*What, Prop->GetFloatMetaData(Key), Expected);
			}
		};
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, LevelTopSpeed), TEXT("ClampMin"), FlightParamLimits::MinReferenceSpeed);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, CornerSpeed), TEXT("ClampMin"), FlightParamLimits::MinReferenceSpeed);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, AfterburnerMultiplier), TEXT("ClampMin"), FlightParamLimits::MinAfterburnerMultiplier);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, MinTurnFactor), TEXT("ClampMax"), FlightParamLimits::MaxTurnFactor);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, BaseFOV), TEXT("ClampMin"), FlightParamLimits::MinCameraFOV);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, BaseFOV), TEXT("ClampMax"), FlightParamLimits::MaxCameraFOV);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, FreeLookYawLimit), TEXT("ClampMax"), FlightParamLimits::MaxFreeLookYaw);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FJetControlParams, FreeLookPitchLimit), TEXT("ClampMax"), FlightParamLimits::MaxFreeLookPitch);
	});
#endif
}

#endif
