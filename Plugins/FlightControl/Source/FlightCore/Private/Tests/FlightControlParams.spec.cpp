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
		TestEqual(TEXT("MaxPitch"), C.MaxPitch, 70.f);
		TestEqual(TEXT("MaxVisualRoll"), C.MaxVisualRoll, 60.f);
		TestEqual(TEXT("MaxVisualPitch"), C.MaxVisualPitch, 20.f);
		TestEqual(TEXT("VisualTiltSpeed"), C.VisualTiltSpeed, 8.f);
	});

	It("defaults to the design's drift, release-boost and grip-loss values", [this]()
	{
		const FFlightControlParams C;
		TestEqual(TEXT("DriftSecondsPerLevel"), C.DriftSecondsPerLevel, 1.f);
		TestEqual(TEXT("DriftMinSpeed"), C.DriftMinSpeed, 16.f);
		TestEqual(TEXT("DriftHoldSpeed"), C.DriftHoldSpeed, 60.f);
		TestEqual(TEXT("DriftMaxSpeed"), C.DriftMaxSpeed, 80.f);
		TestEqual(TEXT("DriftAngleDeg"), C.DriftAngleDeg, 35.f);
		TestEqual(TEXT("DriftArcRateNeutral"), C.DriftArcRateNeutral, 35.f);
		TestEqual(TEXT("DriftArcRateTight"), C.DriftArcRateTight, 60.f);
		TestEqual(TEXT("DriftArcRateWide"), C.DriftArcRateWide, 15.f);
		TestEqual(TEXT("DriftSwitchSeconds"), C.DriftSwitchSeconds, 0.7f);
		TestEqual(TEXT("DriftBoostSeconds"), C.DriftBoostSeconds, 0.6f);
		TestEqual(TEXT("DriftBoostAccel"), C.DriftBoostAccel, 360.f);
		TestEqual(TEXT("DriftBoostSpeed"), C.DriftBoostSpeed, 240.f);
		TestEqual(TEXT("ContactGripLossSeconds"), C.ContactGripLossSeconds, 0.35f);
	});

	It("defaults to the design's camera roll values", [this]()
	{
		const FFlightControlParams C;
		TestEqual(TEXT("CameraRollMax"), C.CameraRollMax, 15.f);
		TestEqual(TEXT("CameraRollDeadzone"), C.CameraRollDeadzone, 0.1f);
		TestEqual(TEXT("CameraRollInterpSpeed"), C.CameraRollInterpSpeed, 3.f);
	});

	It("keeps af98902's speed, level-off, controller, camera and free look defaults", [this]()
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
		TestEqual(TEXT("PitchLimitGain"), C.PitchLimitGain, 2.5f);
		TestEqual(TEXT("ArmLength"), C.ArmLength, 14.f);
		TestEqual(TEXT("CameraHeight"), C.CameraHeight, 2.5f);
		TestEqual(TEXT("CameraLagSpeed"), C.CameraLagSpeed, 10.f);
		TestEqual(TEXT("CameraRotationLagSpeed"), C.CameraRotationLagSpeed, 12.f);
		TestFalse(TEXT("bChaseCamera: the plugin's ships keep the spring arm"), C.bChaseCamera);
		TestEqual(TEXT("CameraPositionDamping: the plugin's ships have the plain lag"), C.CameraPositionDamping, 0.f);
		TestEqual(TEXT("CameraLookLagSpeed: the plugin's ships look straight at the ship"), C.CameraLookLagSpeed, 0.f);
		TestEqual(TEXT("CameraLookDamping"), C.CameraLookDamping, 0.f);
		TestEqual(TEXT("CameraLookMaxOffsetDeg"), C.CameraLookMaxOffsetDeg, 0.f);
		TestEqual(TEXT("CameraLookAheadSec"), C.CameraLookAheadSec, 0.f);
		TestEqual(TEXT("CameraLookAheadBuildRate"), C.CameraLookAheadBuildRate, 3.f);
		TestEqual(TEXT("CameraLookAheadReleaseRate"), C.CameraLookAheadReleaseRate, 10.f);
		TestTrue(TEXT("bCameraLookAheadFromVelocity"), C.bCameraLookAheadFromVelocity);
		TestFalse(TEXT("bCameraLookAheadSlowerHeading"), C.bCameraLookAheadSlowerHeading);
		TestEqual(TEXT("CameraDriftSlideLagSec"), C.CameraDriftSlideLagSec, 0.f);
		TestFalse(TEXT("bCameraLookLeads"), C.bCameraLookLeads);
		TestEqual(TEXT("CameraSpeedTiltDeg"), C.CameraSpeedTiltDeg, 2.f);
		TestEqual(TEXT("CameraTiltInterpSpeed"), C.CameraTiltInterpSpeed, 6.f);
		TestEqual(TEXT("CameraBaseTiltDeg"), C.CameraBaseTiltDeg, 0.f);
		TestFalse(TEXT("bCameraFramingCurve"), C.bCameraFramingCurve);
		TestFalse(TEXT("bCameraFollowInShipFrame"), C.bCameraFollowInShipFrame);
		TestEqual(TEXT("ArmLengthCruise"), C.ArmLengthCruise, 14.f);
		TestEqual(TEXT("ArmLengthBurn"), C.ArmLengthBurn, 14.f);
		TestEqual(TEXT("ArmLengthGate"), C.ArmLengthGate, 14.f);
		TestEqual(TEXT("FOVCruise"), C.FOVCruise, 90.f);
		TestEqual(TEXT("FOVBurn"), C.FOVBurn, 90.f);
		TestEqual(TEXT("FOVGate"), C.FOVGate, 90.f);
		TestEqual(TEXT("CameraFramingGateSpeedMs"), C.CameraFramingGateSpeedMs, 432.f);
		TestEqual(TEXT("CameraShakeAmplitude: the plugin's ships do not shake"), C.CameraShakeAmplitude, 0.f);
		TestEqual(TEXT("CameraBurnShakeAmplitude: the plugin's ships do not shake"), C.CameraBurnShakeAmplitude, 0.f);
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
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraRollMax), TEXT("ClampMax"), FlightCoreLimits::MaxCameraRoll);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraSpeedTiltDeg), TEXT("ClampMax"), FlightCoreLimits::MaxCameraSpeedTilt);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraRollDeadzone), TEXT("ClampMax"), 1.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraRollMax), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraRollDeadzone), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftSecondsPerLevel), TEXT("ClampMin"), FlightCoreLimits::MinDriftSecondsPerLevel);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftMinSpeed), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftMaxSpeed), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftHoldSpeed), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftAngleDeg), TEXT("ClampMin"), FlightCoreLimits::MinDriftAngle);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftAngleDeg), TEXT("ClampMax"), FlightCoreLimits::MaxDriftAngle);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftArcRateNeutral), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftArcRateTight), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftArcRateWide), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftSwitchSeconds), TEXT("ClampMin"), FlightCoreLimits::MinDriftSwitchSeconds);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftBoostSeconds), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftBoostAccel), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, DriftBoostSpeed), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, ContactGripLossSeconds), TEXT("ClampMin"), 0.f);
		ExpectMeta(GET_MEMBER_NAME_CHECKED(FFlightControlParams, CameraRollInterpSpeed), TEXT("ClampMin"), 0.f);
	});
#endif
}

#endif
