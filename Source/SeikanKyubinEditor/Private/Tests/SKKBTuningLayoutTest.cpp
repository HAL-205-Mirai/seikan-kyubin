#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/SKKBExpresswayTuning.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "IDetailTreeNode.h"
#include "IPropertyRowGenerator.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorDelegates.h"
#include "PropertyEditorModule.h"
#include "Score/ScoreComboParams.h"
#include "SKKBExpresswayTuningCustomization.h"
#include "SKKBScoreTuningCustomization.h"
#include "SKKBShipTuningCustomization.h"
#include "SKKBTuningLayout.h"
#include "Ship/SKKBShipTuning.h"
#include "Tests/SKKBTuningLayoutTestTypes.h"
#include "UObject/UnrealType.h"

namespace
{
	/** One field's expected slot. Subgroup is null when the row sits directly in the category. */
	struct FSKKBExpectedSlot
	{
		const TCHAR* Name;
		const TCHAR* Group;
		const TCHAR* Subgroup;
	};

	/**
	 * Every field of USKKBShipTuning that the class declares itself. Fields added later fail the tests below
	 * until they have a row here (the tripwire from the plan's review focus 5).
	 */
	const FSKKBExpectedSlot GSKKBTuningLayoutShipOwnRows[] =
	{
		{ TEXT("ModelRadiusM"), TEXT("Size"), nullptr },
		{ TEXT("ModelYawDeg"), TEXT("Size"), nullptr },
		{ TEXT("CollisionRadiusM"), TEXT("Size"), nullptr },
		{ TEXT("PlanetBounce"), TEXT("SKKBBody"), TEXT("PlanetCollision") },
		{ TEXT("PlanetSlideKeep"), TEXT("SKKBBody"), TEXT("PlanetCollision") },
		{ TEXT("PlanetMinBounceSpeedMs"), TEXT("SKKBBody"), TEXT("PlanetCollision") },
		{ TEXT("PlanetMaxBounceSpeedMs"), TEXT("SKKBBody"), TEXT("PlanetCollision") },
		{ TEXT("PlanetBounceCooldownSeconds"), TEXT("SKKBBody"), TEXT("PlanetCollision") },
		// The speed effects (#40): the wing tip trails, then the speed lines.
		{ TEXT("TrailMinSpeedMs"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailFullSpeedMs"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailFollowRate"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailLifetimeS"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailMaxLengthM"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailJumpResetM"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailStartWidthM"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailEndWidthM"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("TrailAlpha"), TEXT("Effects"), TEXT("Trail") },
		{ TEXT("DustMinSpeedMs"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustMaxFlowMs"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustFollowRate"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustMaxPerSecond"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustLifetimeS"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustNearM"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustFarM"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustStreakS"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustLineWidthM"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustAlpha"), TEXT("Effects"), TEXT("SpeedLines") },
		{ TEXT("DustWhiteness"), TEXT("Effects"), TEXT("SpeedLines") },
		// The scout model's motion and glow (#51): the wings, the radar, then the glow.
		{ TEXT("WingSwingMaxDeg"), TEXT("ModelMotion"), TEXT("WingSwing") },
		{ TEXT("WingSwingGainDegPerMs2"), TEXT("ModelMotion"), TEXT("WingSwing") },
		{ TEXT("WingSwingFrequencyHz"), TEXT("ModelMotion"), TEXT("WingSwing") },
		{ TEXT("WingSwingDampingRatio"), TEXT("ModelMotion"), TEXT("WingSwing") },
		{ TEXT("DishYawSpeedDegS"), TEXT("ModelMotion"), TEXT("Radar") },
		{ TEXT("GlowThrusterIntensity"), TEXT("Effects"), TEXT("Glow") },
		{ TEXT("GlowNoseLensIntensity"), TEXT("Effects"), TEXT("Glow") },
		{ TEXT("GlowCanopyIntensity"), TEXT("Effects"), TEXT("Glow") },
		{ TEXT("GlowFeedBallIntensity"), TEXT("Effects"), TEXT("Glow") },
		// The exhaust flame (#74), in declaration order: the ramps and timings, the roll rate, the shape, the
		// colours, then the nozzle glow, the thruster and the light. They all go into Effects' Exhaust subgroup.
		{ TEXT("ExhaustThrottleRiseRate"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrottleFallRate"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustBurnerRampS"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustWarpFadeS"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustWarpCycleS"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustWarpMinSpeedMs"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustRerollHz"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLengthFull"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustCentralLenMult"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustBurnerLenMult"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustBurnerFlareMult"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustFlareSlope"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustNormalFlareMult"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustRootThick"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustMinTipThick"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustShortFrac"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustMidFrac"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustSpikeBoost"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThickWhiteThresh"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustTeethAmp"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustEdgeSoftness"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustTailOpacity"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustIntensity"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustRootGlow"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("bExhaustBurnerSparkles"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLowEndThrottle"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustFullThrottle"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustWarpBandFreq"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustWarpSaturation"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLowCoreColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLowTeethColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLowDeepColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustFullCoreColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustFullTeethColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustFullDeepColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustBurnerCoreColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustBurnerTeethColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustBurnerDeepColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustNozzleGlowStrength"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustNozzleGlowRadius"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterIdleColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterIdleIntensity"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterBurnerIntensity"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterPreheatColour"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterPreheatIntensityMin"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterPreheatIntensityMax"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustThrusterPreheatPeriodS"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLightIntensity"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustLightRadius"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustTurnBendMaxDeg"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustTurnBendFullRateDegS"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("ExhaustTurnBendLagS"), TEXT("Effects"), TEXT("Exhaust") },
		{ TEXT("DriftBoostBlueBodyColour"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostBlueEdgeColour"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostYellowBodyColour"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostYellowEdgeColour"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostRedBodyColour"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostRedEdgeColour"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostFlashStrength"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostBurstScale"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostBurstPeakS"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostBurstDecayS"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostCameraPullbackM"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftBoostRefractionPx"), TEXT("Effects"), TEXT("DriftBoost") },
		{ TEXT("DriftChargeBlueColour"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeYellowColour"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeRedColour"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeShellDiameter"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeAirflowOpacity"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeExplosionStrength"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeIntakeOpacity"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeHullFlashStrength"), TEXT("Effects"), TEXT("DriftCharge") },
		{ TEXT("DriftChargeHullFlashPeriodS"), TEXT("Effects"), TEXT("DriftCharge") },
	};

	/** Every field of FFlightControlParams, in the groups the layout puts it in. */
	const FSKKBExpectedSlot GSKKBTuningLayoutControlRows[] =
	{
		{ TEXT("Acceleration"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("Deceleration"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("TopSpeed"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("AfterburnerMultiplier"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("AlignGain"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("ContactGripLossSeconds"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("DriftSecondsPerLevel"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftMinSpeed"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftHoldSpeed"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftMaxSpeed"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftAngleDeg"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftArcRateNeutral"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftArcRateTight"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftArcRateWide"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftSwitchSeconds"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftBoostSeconds"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftBoostAccel"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftBoostSpeed"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("TurnRate"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("PitchRate"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("bInvertPitch"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("ControlInterpSpeed"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("MaxAngularAccel"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("AutoLevelGain"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("MaxPitch"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("PitchLimitGain"), TEXT("FlightAndCamera"), TEXT("Turning") },
		{ TEXT("MaxVisualRoll"), TEXT("FlightAndCamera"), TEXT("VisualTilt") },
		{ TEXT("MaxVisualPitch"), TEXT("FlightAndCamera"), TEXT("VisualTilt") },
		{ TEXT("VisualTiltSpeed"), TEXT("FlightAndCamera"), TEXT("VisualTilt") },
		{ TEXT("ArmLength"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraHeight"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLagSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraRotationLagSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bChaseCamera"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraPositionDamping"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLookLagSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLookDamping"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLookMaxOffsetDeg"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bCameraLookLeads"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraShakeAmplitude"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraBurnShakeAmplitude"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraSpeedTiltDeg"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraTiltInterpSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraBaseTiltDeg"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bCameraFramingCurve"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("ArmLengthCruise"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("ArmLengthBurn"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("ArmLengthGate"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FOVCruise"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FOVBurn"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FOVGate"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraFramingGateSpeedMs"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bCameraFollowInShipFrame"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLookAheadSec"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLookAheadBuildRate"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraLookAheadReleaseRate"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bCameraLookAheadFromVelocity"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bCameraLookAheadSlowerHeading"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraDriftSlideLagSec"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bCameraCollisionTest"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("BaseFOV"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("AfterburnerFOVBonus"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FOVInterpSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FreeLookSensitivity"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FreeLookStickRate"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FreeLookReturnSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FreeLookYawLimit"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("FreeLookPitchLimit"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("bInvertFreeLookPitch"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("StickLookEngageThreshold"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraRollMax"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraRollDeadzone"), TEXT("FlightAndCamera"), TEXT("Camera") },
		{ TEXT("CameraRollInterpSpeed"), TEXT("FlightAndCamera"), TEXT("Camera") },
	};

	/** Every field of FFlightBodyParams. */
	const FSKKBExpectedSlot GSKKBTuningLayoutBodyRows[] =
	{
		{ TEXT("MeshYawOffsetDeg"), TEXT("SKKBBody"), TEXT("Frame") },
		{ TEXT("StickDeadzone"), TEXT("SKKBBody"), TEXT("Input") },
		{ TEXT("StickExponent"), TEXT("SKKBBody"), TEXT("Input") },
		{ TEXT("TriggerDeadzone"), TEXT("SKKBBody"), TEXT("Input") },
		{ TEXT("CameraProbeRadius"), TEXT("SKKBBody"), TEXT("CameraProbe") },
		{ TEXT("Friction"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("Restitution"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("ContactWindow"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("ContactAltitude"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("LandedMaxSpeed"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("LandedMaxAngularSpeed"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("LandedHoldTime"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("MinImpactSpeed"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("ImpactWarnSpeed"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("ImpactDangerSpeed"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("GroundClearance"), TEXT("SKKBBody"), TEXT("Contact") },
		{ TEXT("AltitudeTraceRange"), TEXT("SKKBBody"), TEXT("Contact") },
	};

	/** Every field of FSKKBScoreParams, in the named group it belongs to. */
	const FSKKBExpectedSlot GSKKBTuningLayoutScoreRows[] =
	{
		{ TEXT("ComboWindowSeconds"), TEXT("Combo"), nullptr },
		{ TEXT("MultMax"), TEXT("Combo"), nullptr },
		{ TEXT("InterruptPayoutRatio"), TEXT("Combo"), nullptr },
		{ TEXT("PlanetContactRearmSeconds"), TEXT("Combo"), nullptr },
		{ TEXT("RateMove"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("RateMid"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("RateHigh"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("RateBurn"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("SpeedMoveMin"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("SpeedMid"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("SpeedHigh"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("SpeedBurnTier"), TEXT("SpeedIncome"), nullptr },
		{ TEXT("NearMiss"), TEXT("NearMiss"), nullptr },
		{ TEXT("NearMissBurnBase"), TEXT("NearMiss"), nullptr },
		{ TEXT("NearMissClearanceM"), TEXT("NearMiss"), nullptr },
		{ TEXT("NearMissRearmScale"), TEXT("NearMiss"), nullptr },
		{ TEXT("NearMissMinSpeed"), TEXT("NearMiss"), nullptr },
		{ TEXT("SharpTurn"), TEXT("SharpTurn"), nullptr },
		{ TEXT("SharpTurnAngleDeg"), TEXT("SharpTurn"), nullptr },
		{ TEXT("SharpTurnRateRatio"), TEXT("SharpTurn"), nullptr },
		{ TEXT("SharpTurnMinSpeed"), TEXT("SharpTurn"), nullptr },
		{ TEXT("SharpTurnCooldownSeconds"), TEXT("SharpTurn"), nullptr },
		{ TEXT("Drift"), TEXT("Drift"), nullptr },
		{ TEXT("Delivery"), TEXT("Delivery"), nullptr },
		{ TEXT("DeliveryRuleFailedScale"), TEXT("Delivery"), nullptr },
		{ TEXT("GateDeliveryScoreScale"), TEXT("Delivery"), nullptr },
		{ TEXT("EnergyMax"), TEXT("Energy"), nullptr },
		{ TEXT("AfterburnerEnergyCost"), TEXT("Energy"), nullptr },
	};

	/**
	 * Every field of USKKBExpresswayTuning, in the category the layout shows it in. The shape's five fields are the
	 * actor's own (category Expressway|Shape), so the tuning asset has no Shape row.
	 */
	const FSKKBExpectedSlot GSKKBTuningLayoutExpresswayRows[] =
	{
		{ TEXT("PullCurve"), TEXT("Pull"), nullptr },
		{ TEXT("MaxPullAccelMs2"), TEXT("Pull"), nullptr },
		{ TEXT("MaxPullSpeedMs"), TEXT("Pull"), nullptr },
		{ TEXT("CenteringTimeS"), TEXT("Pull"), nullptr },
		{ TEXT("CenteringLeadS"), TEXT("Pull"), nullptr },
		{ TEXT("FlowAccelMs2"), TEXT("Flow"), nullptr },
		{ TEXT("FlowTopSpeedMs"), TEXT("Flow"), nullptr },
		{ TEXT("AlignAssist"), TEXT("Flow"), nullptr },
		{ TEXT("AlignFullErrorDeg"), TEXT("Flow"), nullptr },
		{ TEXT("StrafeSpeedMs"), TEXT("Flow"), nullptr },
		{ TEXT("StrafeAccelMs2"), TEXT("Flow"), nullptr },
		{ TEXT("ExitGlideRateMs2"), TEXT("Exit"), nullptr },
		{ TEXT("SideExitFadeS"), TEXT("Exit"), nullptr },
		{ TEXT("HitRecoveryHalfLifeS"), TEXT("Exit"), nullptr },
	};

	FString DescribeSKKBSlotSubgroup(const FSKKBTuningSlot& Slot)
	{
		return Slot.Subgroup.IsNone() ? FString(TEXT("None")) : Slot.Subgroup.ToString();
	}

	const FSKKBExpectedSlot* FindSKKBExpectedSlot(
		const FSKKBExpectedSlot* Rows, int32 RowCount, FName FieldName)
	{
		for (int32 RowIndex = 0; RowIndex < RowCount; ++RowIndex)
		{
			if (FName(Rows[RowIndex].Name) == FieldName)
			{
				return &Rows[RowIndex];
			}
		}
		return nullptr;
	}

	/**
	 * Whether a table row names a field of Struct: any field in the chain normally, or (for the own-fields table) only
	 * a field Struct declares itself. FindPropertyByName searches the super chain, so without the owner check an
	 * own-fields row for an inherited field would pass the table check while the classification loop skipped it.
	 */
	bool DoesSKKBRowMatchStruct(UStruct& Struct, const TCHAR* Name, bool bOwnFieldsOnly)
	{
		const FProperty* Found = Struct.FindPropertyByName(FName(Name));
		return Found != nullptr && (!bOwnFieldsOnly || Found->GetOwnerStruct() == &Struct);
	}

	/** Checks one ship struct's every field against its table, and the table against the struct. */
	void CheckSKKBShipFields(
		FAutomationTestBase& Test,
		UStruct* Struct,
		FName StructMember,
		const FSKKBExpectedSlot* Rows,
		int32 RowCount,
		bool bOwnFieldsOnly)
	{
		for (TFieldIterator<FProperty> PropertyIt(Struct); PropertyIt; ++PropertyIt)
		{
			if (bOwnFieldsOnly && PropertyIt->GetOwnerStruct() != Struct)
			{
				continue;
			}
			// A field the details view makes no row for is not part of the layout; it needs no table row.
			if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSKKBExpectedSlot* Row = FindSKKBExpectedSlot(Rows, RowCount, PropertyIt->GetFName());
			if (Row == nullptr)
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s has no row in this test's table; add it to SKKBTuningLayout and to this test."),
					*Struct->GetName(), *PropertyIt->GetName()));
				continue;
			}

			const FSKKBTuningSlot Slot = SKKBTuningLayout::ClassifyShipField(**PropertyIt, StructMember);
			const FString Label = FString::Printf(TEXT("%s.%s"), *Struct->GetName(), *PropertyIt->GetName());
			Test.TestEqualSensitive(*FString::Printf(TEXT("%s group"), *Label),
				Slot.Group.ToString(), FString(Row->Group));
			Test.TestEqualSensitive(*FString::Printf(TEXT("%s subgroup"), *Label),
				DescribeSKKBSlotSubgroup(Slot),
				Row->Subgroup == nullptr ? FString(TEXT("None")) : FString(Row->Subgroup));
		}

		for (int32 RowIndex = 0; RowIndex < RowCount; ++RowIndex)
		{
			if (!DoesSKKBRowMatchStruct(*Struct, Rows[RowIndex].Name, bOwnFieldsOnly))
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s is in this test's table but not in the struct; remove its row."),
					*Struct->GetName(), Rows[RowIndex].Name));
			}
		}
	}

	/** Checks every FSKKBScoreParams field against its table; every field must have a named group. */
	void CheckSKKBScoreFields(
		FAutomationTestBase& Test,
		const FSKKBExpectedSlot* Rows,
		int32 RowCount)
	{
		UStruct* Struct = FSKKBScoreParams::StaticStruct();
		for (TFieldIterator<FProperty> PropertyIt(Struct); PropertyIt; ++PropertyIt)
		{
			// A field the details view makes no row for is not part of the layout; it needs no table row.
			if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSKKBExpectedSlot* Row = FindSKKBExpectedSlot(Rows, RowCount, PropertyIt->GetFName());
			if (Row == nullptr)
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s has no row in this test's table; add it to SKKBTuningLayout and to this test."),
					*Struct->GetName(), *PropertyIt->GetName()));
				continue;
			}

			const FSKKBTuningSlot Slot = SKKBTuningLayout::ClassifyScoreField(**PropertyIt);
			const FString Label = FString::Printf(TEXT("%s.%s"), *Struct->GetName(), *PropertyIt->GetName());
			Test.TestEqualSensitive(*FString::Printf(TEXT("%s group"), *Label),
				Slot.Group.ToString(), FString(Row->Group));
			Test.TestTrue(*FString::Printf(TEXT("%s must not fall into Other"), *Label),
				Slot.Group != SKKBTuningLayout::ScoreOtherGroup && !Slot.Group.IsNone());
		}

		for (int32 RowIndex = 0; RowIndex < RowCount; ++RowIndex)
		{
			if (Struct->FindPropertyByName(FName(Rows[RowIndex].Name)) == nullptr)
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s is in this test's table but not in the struct; remove its row."),
					*Struct->GetName(), Rows[RowIndex].Name));
			}
		}
	}

	/** The rows the real details layout generated for one object: count and innermost group per property. */
	struct FSKKBGeneratedRows
	{
		TMap<FName, int32> CountByProperty;
		TMap<FName, FName> GroupByProperty;

		/** The top-level category each property's row was generated in. */
		TMap<FName, FName> CategoryByProperty;

		TSet<FName> CategoryNames;

		/** Top-level category internal names in the order the tree visits them (the panel's display order). */
		TArray<FName> CategoryOrder;

		int32 Count(FName PropertyName) const
		{
			const int32* Found = CountByProperty.Find(PropertyName);
			return Found ? *Found : 0;
		}
	};

	void CollectSKKBGeneratedRows(
		const TSharedRef<IDetailTreeNode>& Node, FName Category, FName Group, FSKKBGeneratedRows& OutRows)
	{
		const EDetailNodeType NodeType = Node->GetNodeType();
		const FName NodeName = Node->GetNodeName();
		if (NodeType == EDetailNodeType::Category && !NodeName.IsNone())
		{
			if (Category.IsNone())
			{
				Category = NodeName;
				OutRows.CategoryNames.Add(NodeName);
				OutRows.CategoryOrder.Add(NodeName);
			}
			else
			{
				Group = NodeName;
			}
		}
		else if (NodeType == EDetailNodeType::Item)
		{
			if (Node->GetRow().IsValid())
			{
				OutRows.CountByProperty.FindOrAdd(NodeName)++;
				OutRows.GroupByProperty.Add(NodeName, Group);
				OutRows.CategoryByProperty.Add(NodeName, Category);
			}
			else
			{
				// A group's header row: the group name that its child property rows belong to.
				Group = NodeName;
			}
		}

		TArray<TSharedRef<IDetailTreeNode>> Children;
		Node->GetChildren(Children, true);
		for (const TSharedRef<IDetailTreeNode>& Child : Children)
		{
			CollectSKKBGeneratedRows(Child, Category, Group, OutRows);
		}
	}

	/**
	 * Generates the real details layout for Object through the property row generator the details panel uses,
	 * with Customization registered for CustomizedClass. Unlike the classifier tests, this catches a category
	 * the customization loses after classification.
	 */
	bool BuildSKKBGeneratedRows(
		FAutomationTestBase& Test,
		UObject* Object,
		UStruct* CustomizedClass,
		const FOnGetDetailCustomizationInstance& Customization,
		FSKKBGeneratedRows& OutRows)
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		const TSharedRef<IPropertyRowGenerator> Generator = PropertyEditor.CreatePropertyRowGenerator(FPropertyRowGeneratorArgs());
		Generator->RegisterInstancedCustomPropertyLayout(CustomizedClass, Customization);
		Generator->SetObjects(TArray<UObject*>{ Object });

		const TArray<TSharedRef<IDetailTreeNode>>& Roots = Generator->GetRootTreeNodes();
		if (Roots.Num() == 0)
		{
			Test.AddError(FString::Printf(TEXT("No details layout was generated for %s"), *Object->GetClass()->GetName()));
			return false;
		}
		for (const TSharedRef<IDetailTreeNode>& Root : Roots)
		{
			CollectSKKBGeneratedRows(Root, NAME_None, NAME_None, OutRows);
		}
		return true;
	}
}

BEGIN_DEFINE_SPEC(FSKKBTuningLayoutSpec, "SKKB.Editor.TuningLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBTuningLayoutSpec)

void FSKKBTuningLayoutSpec::Define()
{
	It("classifies every field the ship class declares", [this]()
	{
		CheckSKKBShipFields(*this, USKKBShipTuning::StaticClass(), NAME_None,
			GSKKBTuningLayoutShipOwnRows, UE_ARRAY_COUNT(GSKKBTuningLayoutShipOwnRows), true);
	});

	It("treats only fields a details view can show as layout rows", [this]()
	{
		UClass* TuningClass = USKKBTuningLayoutSizeCollisionTuning::StaticClass();
		const auto Check = [this, TuningClass](const TCHAR* FieldName, bool bExpectedRow)
		{
			const FProperty* Property = FindFProperty<FProperty>(TuningClass, FName(FieldName));
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property))
			{
				return;
			}
			TestEqual(*FString::Printf(TEXT("%s is %sa details row"), FieldName, bExpectedRow ? TEXT("") : TEXT("not ")),
				SKKBTuningLayout::IsDetailsRow(*Property), bExpectedRow);
		};

		Check(TEXT("ModelRadiusM"), true);
		Check(TEXT("CollidingSizeValue"), true);
		// Not editable, hidden on an instance, and an inline edit condition: the property editor makes no row for any
		// of them, so the layout must skip them instead of reporting a missing handle.
		Check(TEXT("NotEditableValue"), false);
		Check(TEXT("HiddenOnInstanceValue"), false);
		Check(TEXT("bEnableSomething"), false);
	});

	It("rejects an own-fields row that names an inherited field", [this]()
	{
		UStruct* Struct = USKKBShipTuning::StaticClass();
		// Control is inherited from UFlightControlTuning: FindPropertyByName finds it, so without the owner check an
		// own-fields row for it would pass the table check while the classification loop skipped it.
		TestTrue(TEXT("Control is in the class's chain"), Struct->FindPropertyByName(FName(TEXT("Control"))) != nullptr);
		TestFalse(TEXT("Control is not an own field"),
			DoesSKKBRowMatchStruct(*Struct, TEXT("Control"), true));
		TestTrue(TEXT("Control is a field of the chain"),
			DoesSKKBRowMatchStruct(*Struct, TEXT("Control"), false));
		TestTrue(TEXT("ModelRadiusM is an own field"),
			DoesSKKBRowMatchStruct(*Struct, TEXT("ModelRadiusM"), true));
	});

	It("classifies every Control field", [this]()
	{
		CheckSKKBShipFields(*this, FFlightControlParams::StaticStruct(), SKKBTuningLayout::ControlStructMember,
			GSKKBTuningLayoutControlRows, UE_ARRAY_COUNT(GSKKBTuningLayoutControlRows), false);
	});

	It("classifies every Body field", [this]()
	{
		CheckSKKBShipFields(*this, FFlightBodyParams::StaticStruct(), SKKBTuningLayout::BodyStructMember,
			GSKKBTuningLayoutBodyRows, UE_ARRAY_COUNT(GSKKBTuningLayoutBodyRows), false);
	});

	It("classifies the Speed Effects and unknown categories", [this]()
	{
		UStruct* TestStruct = FSKKBTuningLayoutTestParams::StaticStruct();
		const auto Check = [this, TestStruct](const TCHAR* FieldName, FName StructMember, const TCHAR* ExpectedGroup, const TCHAR* ExpectedSubgroup)
		{
			const FProperty* Property = TestStruct->FindPropertyByName(FName(FieldName));
			if (Property == nullptr)
			{
				AddError(FString::Printf(TEXT("FSKKBTuningLayoutTestParams.%s is missing"), FieldName));
				return;
			}

			const FSKKBTuningSlot Slot = SKKBTuningLayout::ClassifyShipField(*Property, StructMember);
			TestEqualSensitive(*FString::Printf(TEXT("%s group"), FieldName),
				Slot.Group.ToString(), FString(ExpectedGroup));
			TestEqualSensitive(*FString::Printf(TEXT("%s subgroup"), FieldName),
				DescribeSKKBSlotSubgroup(Slot), FString(ExpectedSubgroup));
		};

		Check(TEXT("TrailWidthM"), NAME_None, TEXT("Effects"), TEXT("Trail"));
		Check(TEXT("DustWidthM"), NAME_None, TEXT("Effects"), TEXT("SpeedLines"));
		Check(TEXT("SparkleValue"), NAME_None, TEXT("Effects"), TEXT("Other"));
		Check(TEXT("GlowTestValue"), NAME_None, TEXT("Effects"), TEXT("Glow"));
		Check(TEXT("ExhaustTestValue"), NAME_None, TEXT("Effects"), TEXT("Exhaust"));
		Check(TEXT("DriftBoostTestValue"), NAME_None, TEXT("Effects"), TEXT("DriftBoost"));
		Check(TEXT("DriftChargeTestValue"), NAME_None, TEXT("Effects"), TEXT("DriftCharge"));
		Check(TEXT("WingSwingTestValue"), NAME_None, TEXT("ModelMotion"), TEXT("WingSwing"));
		Check(TEXT("DishTestValue"), NAME_None, TEXT("ModelMotion"), TEXT("Radar"));
		Check(TEXT("ModelMotionUnlistedValue"), NAME_None, TEXT("ModelMotion"), TEXT("Other"));
		Check(TEXT("UnlistedValue"), NAME_None, TEXT("Size"), TEXT("Other"));
		Check(TEXT("UnlistedValue"), SKKBTuningLayout::ControlStructMember, TEXT("FlightAndCamera"), TEXT("Other"));
		Check(TEXT("UnlistedValue"), SKKBTuningLayout::BodyStructMember, TEXT("SKKBBody"), TEXT("Other"));
	});

	It("orders the ship categories and their subgroups", [this]()
	{
		const TArrayView<const FName> Categories = SKKBTuningLayout::GetShipCategories();
		const FName ExpectedCategories[] = {
			FName(TEXT("Size")), FName(TEXT("FlightAndCamera")), FName(TEXT("Effects")),
			FName(TEXT("ModelMotion")), FName(TEXT("SKKBBody"))
		};
		TestEqual(TEXT("the ship category count"), Categories.Num(), static_cast<int32>(UE_ARRAY_COUNT(ExpectedCategories)));
		for (int32 Index = 0; Index < Categories.Num() && Index < static_cast<int32>(UE_ARRAY_COUNT(ExpectedCategories)); ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("ship category %d"), Index),
				Categories[Index].ToString(), ExpectedCategories[Index].ToString());
		}

		const TArrayView<const FName> EffectsSubgroups =
			SKKBTuningLayout::GetShipSubgroups(SKKBTuningLayout::EffectsCategory);
		const FName ExpectedEffectsSubgroups[] = {
			FName(TEXT("Trail")), FName(TEXT("SpeedLines")), FName(TEXT("Glow")), FName(TEXT("Exhaust")),
			FName(TEXT("DriftBoost")), FName(TEXT("DriftCharge"))
		};
		TestEqual(TEXT("the Effects subgroup count"), EffectsSubgroups.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(ExpectedEffectsSubgroups)));
		for (int32 Index = 0;
			Index < EffectsSubgroups.Num() && Index < static_cast<int32>(UE_ARRAY_COUNT(ExpectedEffectsSubgroups)); ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("Effects subgroup %d"), Index),
				EffectsSubgroups[Index].ToString(), ExpectedEffectsSubgroups[Index].ToString());
		}

		const TArrayView<const FName> BodySubgroups =
			SKKBTuningLayout::GetShipSubgroups(SKKBTuningLayout::SKKBBodyCategory);
		const FName ExpectedBodySubgroups[] = {
			FName(TEXT("Frame")), FName(TEXT("Input")), FName(TEXT("CameraProbe")),
			FName(TEXT("Contact")), FName(TEXT("PlanetCollision"))
		};
		TestEqual(TEXT("the Body subgroup count"), BodySubgroups.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(ExpectedBodySubgroups)));
		for (int32 Index = 0;
			Index < BodySubgroups.Num() && Index < static_cast<int32>(UE_ARRAY_COUNT(ExpectedBodySubgroups)); ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("Body subgroup %d"), Index),
				BodySubgroups[Index].ToString(), ExpectedBodySubgroups[Index].ToString());
		}
		const FText PlanetTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::SKKBBodyCategory, FName(TEXT("PlanetCollision")));
		const FString* PlanetTitleSource = FTextInspector::GetSourceString(PlanetTitle);
		if (TestNotNull(TEXT("Planet Collision title source"), PlanetTitleSource))
		{
			TestEqualSensitive(TEXT("Planet Collision English title"), *PlanetTitleSource, FString(TEXT("Planet Collision")));
		}

		const TArrayView<const FName> ModelMotionSubgroups =
			SKKBTuningLayout::GetShipSubgroups(FName(TEXT("ModelMotion")));
		const FName ExpectedModelMotionSubgroups[] = { FName(TEXT("WingSwing")), FName(TEXT("Radar")) };
		TestEqual(TEXT("the Part Motion subgroup count"), ModelMotionSubgroups.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(ExpectedModelMotionSubgroups)));
		for (int32 Index = 0;
			Index < ModelMotionSubgroups.Num() && Index < static_cast<int32>(UE_ARRAY_COUNT(ExpectedModelMotionSubgroups)); ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("ModelMotion subgroup %d"), Index),
				ModelMotionSubgroups[Index].ToString(), ExpectedModelMotionSubgroups[Index].ToString());
		}
	});

	It("classifies every score field into a named group", [this]()
	{
		CheckSKKBScoreFields(*this, GSKKBTuningLayoutScoreRows, UE_ARRAY_COUNT(GSKKBTuningLayoutScoreRows));
	});

	It("classifies every expressway field into a category the layout shows", [this]()
	{
		UStruct* Struct = USKKBExpresswayTuning::StaticClass();
		const TArrayView<const FName> Categories = SKKBTuningLayout::GetExpresswayCategories();
		for (TFieldIterator<FProperty> PropertyIt(Struct); PropertyIt; ++PropertyIt)
		{
			if (PropertyIt->GetOwnerStruct() != Struct)
			{
				continue;
			}
			// A field the details view makes no row for is not part of the layout; it needs no table row.
			if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSKKBExpectedSlot* Row = FindSKKBExpectedSlot(GSKKBTuningLayoutExpresswayRows,
				UE_ARRAY_COUNT(GSKKBTuningLayoutExpresswayRows), PropertyIt->GetFName());
			if (Row == nullptr)
			{
				AddError(FString::Printf(
					TEXT("%s.%s has no row in this test's table; add it to SKKBTuningLayout and to this test."),
					*Struct->GetName(), *PropertyIt->GetName()));
				continue;
			}

			const FName Category(PropertyIt->GetMetaData(TEXT("Category")));
			TestEqualSensitive(*FString::Printf(TEXT("%s category"), *PropertyIt->GetName()),
				Category.ToString(), FString(Row->Group));
			TestTrue(*FString::Printf(TEXT("%s is in a category the layout shows"), *PropertyIt->GetName()),
				Categories.Contains(Category));
		}

		for (int32 RowIndex = 0; RowIndex < UE_ARRAY_COUNT(GSKKBTuningLayoutExpresswayRows); ++RowIndex)
		{
			if (Struct->FindPropertyByName(FName(GSKKBTuningLayoutExpresswayRows[RowIndex].Name)) == nullptr)
			{
				AddError(FString::Printf(
					TEXT("%s.%s is in this test's table but not in the struct; remove its row."),
					*Struct->GetName(), GSKKBTuningLayoutExpresswayRows[RowIndex].Name));
			}
		}
	});

	It("lays the expressway tuning out as Flow, Exit, Pull", [this]()
	{
		USKKBExpresswayTuning* Tuning = NewObject<USKKBExpresswayTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the expressway tuning"), Tuning))
		{
			return;
		}

		FSKKBGeneratedRows Rows;
		if (!BuildSKKBGeneratedRows(*this, Tuning, USKKBExpresswayTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBExpresswayTuningCustomization::MakeInstance), Rows))
		{
			return;
		}

		// Pinned by name, not through GetExpresswayCategories: the test must catch the helper's order changing too.
		// The shape is the actor's now (R20), so the tuning has no Shape category.
		const TCHAR* const ExpectedCategories[] = { TEXT("Flow"), TEXT("Exit"), TEXT("Pull") };
		TestEqual(TEXT("the expressway layout has three categories"),
			Rows.CategoryOrder.Num(), int32(UE_ARRAY_COUNT(ExpectedCategories)));
		for (int32 CategoryIndex = 0;
			CategoryIndex < Rows.CategoryOrder.Num() && CategoryIndex < UE_ARRAY_COUNT(ExpectedCategories);
			++CategoryIndex)
		{
			TestEqualSensitive(*FString::Printf(TEXT("expressway category %d"), CategoryIndex),
				Rows.CategoryOrder[CategoryIndex].ToString(), FString(ExpectedCategories[CategoryIndex]));
		}

		for (int32 RowIndex = 0; RowIndex < UE_ARRAY_COUNT(GSKKBTuningLayoutExpresswayRows); ++RowIndex)
		{
			const FSKKBExpectedSlot& Row = GSKKBTuningLayoutExpresswayRows[RowIndex];
			const FName FieldName(Row.Name);
			const FName* GeneratedCategory = Rows.CategoryByProperty.Find(FieldName);
			TestEqual(*FString::Printf(TEXT("%s is generated exactly once"), Row.Name), Rows.Count(FieldName), 1);
			TestTrue(*FString::Printf(TEXT("%s is in the %s category"), Row.Name, Row.Group),
				GeneratedCategory != nullptr && *GeneratedCategory == FName(Row.Group));
		}
	});

	It("keeps the Size category when a field's original Category is Size", [this]()
	{
		USKKBTuningLayoutSizeCollisionTuning* Tuning =
			NewObject<USKKBTuningLayoutSizeCollisionTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the collision test tuning"), Tuning))
		{
			return;
		}

		FSKKBGeneratedRows Rows;
		if (!BuildSKKBGeneratedRows(*this, Tuning, USKKBShipTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBShipTuningCustomization::MakeInstance), Rows))
		{
			return;
		}

		TestTrue(TEXT("the Size category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("Size"))));
		TestEqual(TEXT("ModelRadiusM is generated exactly once"), Rows.Count(FName(TEXT("ModelRadiusM"))), 1);
		TestEqual(TEXT("ModelYawDeg is generated exactly once"), Rows.Count(FName(TEXT("ModelYawDeg"))), 1);
		TestEqual(TEXT("CollisionRadiusM is generated exactly once"), Rows.Count(FName(TEXT("CollisionRadiusM"))), 1);
		TestEqual(TEXT("the colliding field is generated exactly once"), Rows.Count(FName(TEXT("CollidingSizeValue"))), 1);

		// The fields the details view cannot show get no row (and no "missing handle" error).
		TestEqual(TEXT("an uneditable field is not generated"), Rows.Count(FName(TEXT("NotEditableValue"))), 0);
		TestEqual(TEXT("an instance-hidden field is not generated"), Rows.Count(FName(TEXT("HiddenOnInstanceValue"))), 0);
		TestEqual(TEXT("an inline edit condition is not generated"), Rows.Count(FName(TEXT("bEnableSomething"))), 0);

		const FName* CollidingGroup = Rows.GroupByProperty.Find(FName(TEXT("CollidingSizeValue")));
		TestTrue(TEXT("the colliding field is in the Other group"),
			CollidingGroup != nullptr && *CollidingGroup == FName(TEXT("Other")));
	});

	It("generates the scout model and planet collision rows in their groups", [this]()
	{
		USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the ship tuning"), Tuning))
		{
			return;
		}

		FSKKBGeneratedRows Rows;
		if (!BuildSKKBGeneratedRows(*this, Tuning, USKKBShipTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBShipTuningCustomization::MakeInstance), Rows))
		{
			return;
		}

		// The customization builds only the categories in GetShipCategories; these two must survive it.
		TestTrue(TEXT("the Part Motion category is generated"),
			Rows.CategoryNames.Contains(FName(TEXT("ModelMotion"))));
		TestTrue(TEXT("the Effects category is generated"),
			Rows.CategoryNames.Contains(FName(TEXT("Effects"))));

		// The panel's required order, including Part Motion between Effects and Body.
		const FName ExpectedCategoryOrder[] = {
			FName(TEXT("Size")), FName(TEXT("FlightAndCamera")), FName(TEXT("Effects")),
			FName(TEXT("ModelMotion")), FName(TEXT("SKKBBody"))
		};
		TestEqual(TEXT("the generated ship category count"), Rows.CategoryOrder.Num(),
			static_cast<int32>(UE_ARRAY_COUNT(ExpectedCategoryOrder)));
		for (int32 Index = 0;
			Index < Rows.CategoryOrder.Num() && Index < static_cast<int32>(UE_ARRAY_COUNT(ExpectedCategoryOrder)); ++Index)
		{
			TestEqualSensitive(*FString::Printf(TEXT("generated category %d"), Index),
				Rows.CategoryOrder[Index].ToString(), ExpectedCategoryOrder[Index].ToString());
		}

		const auto CheckField =
			[this, &Rows](const TCHAR* FieldName, const TCHAR* ExpectedCategory, const TCHAR* ExpectedGroup)
		{
			TestEqual(*FString::Printf(TEXT("%s is generated exactly once"), FieldName),
				Rows.Count(FName(FieldName)), 1);

			const FName* Category = Rows.CategoryByProperty.Find(FName(FieldName));
			TestTrue(*FString::Printf(TEXT("%s is in %s"), FieldName, ExpectedCategory),
				Category != nullptr && *Category == FName(ExpectedCategory));
			const FName* Group = Rows.GroupByProperty.Find(FName(FieldName));
			TestTrue(*FString::Printf(TEXT("%s is in the %s group"), FieldName, ExpectedGroup),
				Group != nullptr && *Group == FName(ExpectedGroup));
		};

		CheckField(TEXT("PlanetBounce"), TEXT("SKKBBody"), TEXT("PlanetCollision"));
		CheckField(TEXT("PlanetSlideKeep"), TEXT("SKKBBody"), TEXT("PlanetCollision"));
		CheckField(TEXT("PlanetMinBounceSpeedMs"), TEXT("SKKBBody"), TEXT("PlanetCollision"));
		CheckField(TEXT("PlanetMaxBounceSpeedMs"), TEXT("SKKBBody"), TEXT("PlanetCollision"));
		CheckField(TEXT("PlanetBounceCooldownSeconds"), TEXT("SKKBBody"), TEXT("PlanetCollision"));

		// The five Part Motion fields: the wings, then the radar.
		CheckField(TEXT("WingSwingMaxDeg"), TEXT("ModelMotion"), TEXT("WingSwing"));
		CheckField(TEXT("WingSwingGainDegPerMs2"), TEXT("ModelMotion"), TEXT("WingSwing"));
		CheckField(TEXT("WingSwingFrequencyHz"), TEXT("ModelMotion"), TEXT("WingSwing"));
		CheckField(TEXT("WingSwingDampingRatio"), TEXT("ModelMotion"), TEXT("WingSwing"));
		CheckField(TEXT("DishYawSpeedDegS"), TEXT("ModelMotion"), TEXT("Radar"));

		// The four glow fields go into Effects' Glow subgroup.
		CheckField(TEXT("GlowThrusterIntensity"), TEXT("Effects"), TEXT("Glow"));
		CheckField(TEXT("GlowNoseLensIntensity"), TEXT("Effects"), TEXT("Glow"));
		CheckField(TEXT("GlowCanopyIntensity"), TEXT("Effects"), TEXT("Glow"));
		CheckField(TEXT("GlowFeedBallIntensity"), TEXT("Effects"), TEXT("Glow"));

		// The exhaust flame's rows go into Effects' Exhaust subgroup, after Glow.
		CheckField(TEXT("ExhaustLengthFull"), TEXT("Effects"), TEXT("Exhaust"));
		CheckField(TEXT("ExhaustLowCoreColour"), TEXT("Effects"), TEXT("Exhaust"));
		CheckField(TEXT("bExhaustBurnerSparkles"), TEXT("Effects"), TEXT("Exhaust"));

		// The drift boost's tint rows go into Effects' Drift Boost subgroup, after Exhaust.
		CheckField(TEXT("DriftBoostBlueBodyColour"), TEXT("Effects"), TEXT("DriftBoost"));
		CheckField(TEXT("DriftBoostFlashStrength"), TEXT("Effects"), TEXT("DriftBoost"));

		// The drift charge's rows go into Effects' Drift Charge subgroup, after Drift Boost.
		CheckField(TEXT("DriftChargeBlueColour"), TEXT("Effects"), TEXT("DriftCharge"));
		CheckField(TEXT("DriftChargeAirflowOpacity"), TEXT("Effects"), TEXT("DriftCharge"));
	});

	It("keeps the Combo category when a field's original Category is Combo", [this]()
	{
		USKKBTuningLayoutScoreCollisionTuning* Tuning =
			NewObject<USKKBTuningLayoutScoreCollisionTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the score collision test tuning"), Tuning))
		{
			return;
		}

		FSKKBGeneratedRows Rows;
		if (!BuildSKKBGeneratedRows(*this, Tuning, USKKBScoreTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBScoreTuningCustomization::MakeInstance), Rows))
		{
			return;
		}

		TestTrue(TEXT("the Combo category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("Combo"))));
		TestEqual(TEXT("ComboWindowSeconds is generated exactly once"), Rows.Count(FName(TEXT("ComboWindowSeconds"))), 1);
		TestEqual(TEXT("the colliding field is generated exactly once"), Rows.Count(FName(TEXT("CollidingComboValue"))), 1);
		TestTrue(TEXT("the Energy category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("Energy"))));
	});

	It("keeps the default layout when the score handle is invalid", [this]()
	{
		// The customization must not hide anything before it knows the Score handle is usable: with an invalid
		// handle the default (ungrouped) layout is all the planner has, and hiding it would show an empty panel.
		AddExpectedErrorPlain(
			TEXT("Score tuning layout: no handle for USKKBScoreTuning.Score; the score rows are missing."),
			EAutomationExpectedErrorFlags::Contains, 1);

		USKKBTuningLayoutNoScoreTuning* Tuning =
			NewObject<USKKBTuningLayoutNoScoreTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the missing-Score test tuning"), Tuning))
		{
			return;
		}

		FSKKBGeneratedRows Rows;
		// A missing layout is the defect: the assertions below then fail with the expected counts.
		BuildSKKBGeneratedRows(*this, Tuning, USKKBTuningLayoutNoScoreTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBScoreTuningCustomization::MakeInstance), Rows);

		TestTrue(TEXT("the default category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("TestDefault"))));
		TestEqual(TEXT("the default field is generated exactly once"), Rows.Count(FName(TEXT("DefaultValue"))), 1);
		for (const FName& Group : SKKBTuningLayout::GetScoreGroups())
		{
			TestFalse(*FString::Printf(TEXT("the %s group is not created"), *Group.ToString()),
				Rows.CategoryNames.Contains(Group));
		}
	});

	It("keeps the default layout when the ship handles are invalid", [this]()
	{
		// Control and Body are both required: the customization re-adds every nested row through their handles,
		// so with either invalid the default (ungrouped) layout must stay, not a panel with whole groups missing.
		AddExpectedErrorPlain(
			TEXT("Ship tuning layout: no handle for UFlightControlTuning.Control; the Flight and Camera rows are missing."),
			EAutomationExpectedErrorFlags::Contains, 1);
		AddExpectedErrorPlain(
			TEXT("Ship tuning layout: no handle for UFlightControlTuning.Body; the Body rows are missing."),
			EAutomationExpectedErrorFlags::Contains, 1);

		USKKBTuningLayoutNoStructsTuning* Tuning =
			NewObject<USKKBTuningLayoutNoStructsTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the missing-structs test tuning"), Tuning))
		{
			return;
		}

		FSKKBGeneratedRows Rows;
		// A missing layout is the defect: the assertions below then fail with the expected counts.
		BuildSKKBGeneratedRows(*this, Tuning, USKKBTuningLayoutNoStructsTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBShipTuningCustomization::MakeInstance), Rows);

		TestTrue(TEXT("the default category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("TestDefault"))));
		TestEqual(TEXT("the default field is generated exactly once"), Rows.Count(FName(TEXT("DefaultValue"))), 1);
		for (const FName& Category : SKKBTuningLayout::GetShipCategories())
		{
			TestFalse(*FString::Printf(TEXT("the %s category is not created"), *Category.ToString()),
				Rows.CategoryNames.Contains(Category));
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
