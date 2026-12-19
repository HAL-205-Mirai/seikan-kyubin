#include "Misc/AutomationTest.h"

#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestTuning.h"
#include "Ship/SKKBShipTuning.h"
#include "World/PlanetContactMath.h"
#include "Ship/Tests/SKKBShipTuningDefaultsTestTypes.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** One number of the class defaults: a float or int field's path and the value an unedited asset follows. */
	struct FSKKBShipTunableNumberDefault
	{
		const TCHAR* Path;
		double Value;
	};

	/** One bool of the class defaults, exact. */
	struct FSKKBShipTunableBoolDefault
	{
		const TCHAR* Path;
		bool bValue;
	};

	/**
	 * One colour of the class defaults, as the sRGB bytes alpha 255 it is built from. The exhaust's colour families
	 * live in tuning as FLinearColor, built with FLinearColor(FColor(R, G, B, 255)); the bytes match the golden
	 * headers, so the pin reads as the prototype's params.js values.
	 */
	struct FSKKBShipTunableColourDefault
	{
		const TCHAR* Path;
		uint8 R, G, B;
	};

	/**
	 * Every tunable field's C++ default. The values are the numbers the ship flies at upstream master 26de80e (the PIE
	 * listing in verify/baseline-26de80e/tune-listing.json; before #40 they were the same as the 0ae3e64 baseline): a
	 * USKKBShipTuning asset stores only the fields that differ from these, so changing one here changes every asset
	 * that leaves that field unedited. Body.GroundClearance is missing from that listing (skkb.Tune hid the derived
	 * value); its default is the collision radius, 1 m.
	 */
	const FSKKBShipTunableNumberDefault GSKKBShipTunableNumberDefaults[] =
	{
		{ TEXT("ModelRadiusM"), 2.6 },
		{ TEXT("ModelYawDeg"), -90.0 },
		{ TEXT("CollisionRadiusM"), 1.0 },
		{ TEXT("PlanetBounce"), 0.55 },
		{ TEXT("PlanetSlideKeep"), 0.92 },
		{ TEXT("PlanetMinBounceSpeedMs"), 2.0 },
		{ TEXT("PlanetMaxBounceSpeedMs"), 10.0 },
		{ TEXT("PlanetBounceCooldownSeconds"), 1.5 },
		// The speed effects (#40): the wing tip trails, then the speed lines, in declaration order.
		{ TEXT("TrailMinSpeedMs"), 20.0 },
		{ TEXT("TrailFullSpeedMs"), 60.0 },
		{ TEXT("TrailFollowRate"), 10.0 },
		{ TEXT("TrailLifetimeS"), 0.8 },
		{ TEXT("TrailMaxLengthM"), 20.0 },
		{ TEXT("TrailJumpResetM"), 40.0 },
		{ TEXT("TrailStartWidthM"), 0.06 },
		{ TEXT("TrailEndWidthM"), 0.45 },
		{ TEXT("TrailAlpha"), 0.3 },
		{ TEXT("DustMinSpeedMs"), 40.0 },
		{ TEXT("DustMaxFlowMs"), 180.0 },
		{ TEXT("DustFollowRate"), 6.0 },
		{ TEXT("DustMaxPerSecond"), 2000.0 },
		{ TEXT("DustLifetimeS"), 0.6 },
		{ TEXT("DustNearM"), 4.0 },
		{ TEXT("DustFarM"), 55.0 },
		{ TEXT("DustStreakS"), 0.045 },
		{ TEXT("DustLineWidthM"), 0.15 },
		{ TEXT("DustAlpha"), 0.5 },
		{ TEXT("DustWhiteness"), 1.0 },
		// The scout model's motion and glow (#51).
		{ TEXT("WingSwingMaxDeg"), 8.0 },
		{ TEXT("WingSwingGainDegPerMs2"), 0.12 },
		{ TEXT("WingSwingFrequencyHz"), 2.0 },
		{ TEXT("WingSwingDampingRatio"), 0.4 },
		{ TEXT("DishYawSpeedDegS"), 45.0 },
		{ TEXT("GlowThrusterIntensity"), 2.0 },
		{ TEXT("GlowNoseLensIntensity"), 2.0 },
		{ TEXT("GlowCanopyIntensity"), 1.0 },
		{ TEXT("GlowFeedBallIntensity"), 2.0 },
		// The exhaust flame (#74), in declaration order: the ramps, the warp's timing and speed, the roll rate, the
		// shape, the colour state's thresholds, then the nozzle glow, the thruster and the light. The nine colour
		// families are pinned in GSKKBShipTunableColourDefaults below.
		{ TEXT("ExhaustThrottleRiseRate"), 2.2 },
		{ TEXT("ExhaustThrottleFallRate"), 1.8 },
		{ TEXT("ExhaustBurnerRampS"), 0.3 },
		{ TEXT("ExhaustWarpFadeS"), 0.5 },
		{ TEXT("ExhaustWarpCycleS"), 1.5 },
		{ TEXT("ExhaustWarpMinSpeedMs"), 200.0 },
		{ TEXT("ExhaustRerollHz"), 30.0 },
		{ TEXT("ExhaustLengthFull"), 4.72 },
		{ TEXT("ExhaustCentralLenMult"), 1.32 },
		{ TEXT("ExhaustBurnerLenMult"), 1.40 },
		{ TEXT("ExhaustBurnerFlareMult"), 1.16 },
		{ TEXT("ExhaustFlareSlope"), 0.31 },
		{ TEXT("ExhaustNormalFlareMult"), 0.75 },
		{ TEXT("ExhaustRootThick"), 0.50 },
		{ TEXT("ExhaustMinTipThick"), 0.058 },
		{ TEXT("ExhaustShortFrac"), 0.40 },
		{ TEXT("ExhaustMidFrac"), 0.62 },
		{ TEXT("ExhaustSpikeBoost"), 1.28 },
		{ TEXT("ExhaustThickWhiteThresh"), 0.37 },
		{ TEXT("ExhaustTeethAmp"), 0.27 },
		{ TEXT("ExhaustEdgeSoftness"), 0.20 },
		{ TEXT("ExhaustTailOpacity"), 0.95 },
		{ TEXT("ExhaustIntensity"), 1.15 },
		{ TEXT("ExhaustRootGlow"), 0.80 },
		{ TEXT("ExhaustLowEndThrottle"), 0.70 },
		{ TEXT("ExhaustFullThrottle"), 1.00 },
		{ TEXT("ExhaustWarpBandFreq"), 0.85 },
		{ TEXT("ExhaustWarpSaturation"), 0.60 },
		{ TEXT("ExhaustNozzleGlowStrength"), 0.21 },
		{ TEXT("ExhaustNozzleGlowRadius"), 1.3 },
		{ TEXT("ExhaustThrusterIdleIntensity"), 0.2 },
		{ TEXT("ExhaustThrusterBurnerIntensity"), 2.5 },
		{ TEXT("ExhaustThrusterPreheatIntensityMin"), 0.2 },
		{ TEXT("ExhaustThrusterPreheatIntensityMax"), 0.6 },
		{ TEXT("ExhaustThrusterPreheatPeriodS"), 2.0 },
		{ TEXT("ExhaustLightIntensity"), 0.4 },
		{ TEXT("ExhaustLightRadius"), 9.5 },

		{ TEXT("ExhaustTurnBendMaxDeg"), 20.0 },
		{ TEXT("ExhaustTurnBendFullRateDegS"), 90.0 },
		{ TEXT("ExhaustTurnBendLagS"), 0.15 },

		// The drift boost's flame tint (#74): the colours are pinned in GSKKBShipTunableColourDefaults.
		{ TEXT("DriftBoostFlashStrength"), 1.0 },
		{ TEXT("DriftBoostBurstScale"), 0.6667 },
		{ TEXT("DriftBoostBurstPeakS"), 0.1667 },
		{ TEXT("DriftBoostBurstDecayS"), 0.1167 },
		{ TEXT("DriftBoostCameraPullbackM"), 0.40 },
		{ TEXT("DriftBoostRefractionPx"), 2.4 },
		// The drift charge's sphere (#74): the colours are pinned in GSKKBShipTunableColourDefaults.
		{ TEXT("DriftChargeShellDiameter"), 1.15 },
		{ TEXT("DriftChargeAirflowOpacity"), 0.22 },
		{ TEXT("DriftChargeExplosionStrength"), 1.50 },
		{ TEXT("DriftChargeIntakeOpacity"), 0.45 },
		{ TEXT("DriftChargeHullFlashStrength"), 0.55 },
		{ TEXT("DriftChargeHullFlashPeriodS"), 0.10 },
		// FFlightBodyParams, in declaration order.
		{ TEXT("Body.MeshYawOffsetDeg"), 0.0 },
		{ TEXT("Body.StickDeadzone"), 0.15 },
		{ TEXT("Body.StickExponent"), 1.5 },
		{ TEXT("Body.TriggerDeadzone"), 0.05 },
		{ TEXT("Body.CameraProbeRadius"), 0.12 },
		{ TEXT("Body.Friction"), 0.8 },
		{ TEXT("Body.Restitution"), 0.2 },
		{ TEXT("Body.ContactWindow"), 0.25 },
		{ TEXT("Body.ContactAltitude"), 0.25 },
		{ TEXT("Body.LandedMaxSpeed"), 0.5 },
		{ TEXT("Body.LandedMaxAngularSpeed"), 5.0 },
		{ TEXT("Body.LandedHoldTime"), 0.5 },
		{ TEXT("Body.MinImpactSpeed"), 0.3 },
		{ TEXT("Body.ImpactWarnSpeed"), 3.0 },
		{ TEXT("Body.ImpactDangerSpeed"), 8.0 },
		// Derived: always the collision radius, so this row moves with CollisionRadiusM.
		{ TEXT("Body.GroundClearance"), 1.0 },
		{ TEXT("Body.AltitudeTraceRange"), 10000.0 },
		// FFlightControlParams, in declaration order; 100 / 60 keeps the constructor's expression.
		{ TEXT("Control.Acceleration"), 20.0 },
		{ TEXT("Control.Deceleration"), 20.0 },
		{ TEXT("Control.TopSpeed"), 60.0 },
		{ TEXT("Control.AfterburnerMultiplier"), 100.0 / 60.0 },
		{ TEXT("Control.AlignGain"), 8.0 },
		{ TEXT("Control.ContactGripLossSeconds"), 0.35 },
		{ TEXT("Control.DriftSecondsPerLevel"), 1.0 },
		{ TEXT("Control.DriftMinSpeed"), 8.0 },
		{ TEXT("Control.DriftHoldSpeed"), 30.0 },
		{ TEXT("Control.DriftMaxSpeed"), 40.0 },
		{ TEXT("Control.DriftAngleDeg"), 35.0 },
		{ TEXT("Control.DriftArcRateNeutral"), 35.0 },
		{ TEXT("Control.DriftArcRateTight"), 60.0 },
		{ TEXT("Control.DriftArcRateWide"), 15.0 },
		{ TEXT("Control.DriftSwitchSeconds"), 0.7 },
		{ TEXT("Control.DriftBoostSeconds"), 0.6 },
		{ TEXT("Control.DriftBoostAccel"), 180.0 },
		{ TEXT("Control.DriftBoostSpeed"), 120.0 },
		{ TEXT("Control.TurnRate"), 60.0 },
		{ TEXT("Control.PitchRate"), 65.0 },
		{ TEXT("Control.ControlInterpSpeed"), 5.0 },
		{ TEXT("Control.MaxAngularAccel"), 720.0 },
		{ TEXT("Control.AutoLevelGain"), 2.5 },
		{ TEXT("Control.MaxPitch"), 70.0 },
		{ TEXT("Control.PitchLimitGain"), 2.5 },
		{ TEXT("Control.MaxVisualRoll"), 60.0 },
		{ TEXT("Control.MaxVisualPitch"), 20.0 },
		{ TEXT("Control.VisualTiltSpeed"), 8.0 },
		{ TEXT("Control.ArmLength"), 11.0 },
		{ TEXT("Control.CameraHeight"), 2.75 },
		{ TEXT("Control.ArmLengthCruise"), 12.0 },
		{ TEXT("Control.FOVCruise"), 110.0 },
		{ TEXT("Control.ArmLengthBurn"), 13.0 },
		{ TEXT("Control.FOVBurn"), 120.0 },
		{ TEXT("Control.ArmLengthGate"), 14.0 },
		{ TEXT("Control.FOVGate"), 140.0 },
		{ TEXT("Control.CameraFramingGateSpeedMs"), 432.0 },
		{ TEXT("Control.CameraBaseTiltDeg"), 12.6 },
		{ TEXT("Control.CameraLookAheadSec"), 0.10 },
		{ TEXT("Control.CameraLookAheadBuildRate"), 6.0 },
		{ TEXT("Control.CameraLookAheadReleaseRate"), 12.0 },
		// The chase camera's inertia (#40), the shake, and the rest of the camera.
		{ TEXT("Control.CameraPositionDamping"), 1.0 },
		{ TEXT("Control.CameraLookLagSpeed"), 10.0 },
		{ TEXT("Control.CameraLookDamping"), 1.0 },
		{ TEXT("Control.CameraLookMaxOffsetDeg"), 12.0 },
		{ TEXT("Control.CameraDriftSlideLagSec"), 0.03 },
		{ TEXT("Control.CameraShakeAmplitude"), 0.0125 },
		{ TEXT("Control.CameraBurnShakeAmplitude"), 0.021 },
		{ TEXT("Control.CameraLagSpeed"), 10.0 },
		{ TEXT("Control.CameraRotationLagSpeed"), 12.0 },
		{ TEXT("Control.CameraSpeedTiltDeg"), 2.2 },
		{ TEXT("Control.CameraTiltInterpSpeed"), 6.0 },
		{ TEXT("Control.BaseFOV"), 100.0 },
		{ TEXT("Control.AfterburnerFOVBonus"), 11.27 },
		{ TEXT("Control.FOVInterpSpeed"), 4.0 },
		{ TEXT("Control.FreeLookSensitivity"), 6.6 },
		{ TEXT("Control.FreeLookStickRate"), 140.0 },
		{ TEXT("Control.FreeLookReturnSpeed"), 8.0 },
		{ TEXT("Control.FreeLookYawLimit"), 180.0 },
		{ TEXT("Control.FreeLookPitchLimit"), 180.0 },
		{ TEXT("Control.StickLookEngageThreshold"), 0.05 },
		{ TEXT("Control.CameraRollMax"), 15.0 },
		{ TEXT("Control.CameraRollDeadzone"), 0.1 },
		{ TEXT("Control.CameraRollInterpSpeed"), 3.0 },
	};

	const FSKKBShipTunableBoolDefault GSKKBShipTunableBoolDefaults[] =
	{
		{ TEXT("Control.bInvertPitch"), false },
		{ TEXT("Control.bChaseCamera"), true },
		{ TEXT("Control.bCameraLookLeads"), true },
		{ TEXT("Control.bCameraFramingCurve"), true },
		{ TEXT("Control.bCameraFollowInShipFrame"), true },
		{ TEXT("Control.bCameraLookAheadFromVelocity"), false },
		{ TEXT("Control.bCameraLookAheadSlowerHeading"), true },
		{ TEXT("Control.bCameraCollisionTest"), false },
		{ TEXT("Control.bInvertFreeLookPitch"), false },
		// The exhaust flame's burner sparkle switch (#74), in declaration order with the fields above it.
		{ TEXT("bExhaustBurnerSparkles"), true },
	};

	/**
	 * The exhaust's colours, in declaration order: the three families the flame blends between (low throttle, full
	 * throttle, afterburner; core, teeth and deep per family), then the thruster plate's rest colour. Built as
	 * FLinearColor(FColor(R, G, B, 255)), never FColor(uint32); the bytes are the prototype's params.js sRGB values.
	 */
	const FSKKBShipTunableColourDefault GSKKBShipTunableColourDefaults[] =
	{
		{ TEXT("ExhaustLowCoreColour"), 0xB8, 0xEC, 0xFF },
		{ TEXT("ExhaustLowTeethColour"), 0x73, 0xF3, 0xFF },
		{ TEXT("ExhaustLowDeepColour"), 0x66, 0xE0, 0xFF },
		{ TEXT("ExhaustFullCoreColour"), 0xFF, 0xFF, 0xFF },
		{ TEXT("ExhaustFullTeethColour"), 0x26, 0x84, 0xFF },
		{ TEXT("ExhaustFullDeepColour"), 0x63, 0xE7, 0xFF },
		{ TEXT("ExhaustBurnerCoreColour"), 0xFF, 0xFF, 0xFF },
		{ TEXT("ExhaustBurnerTeethColour"), 0xFF, 0xD5, 0x2E },
		{ TEXT("ExhaustBurnerDeepColour"), 0xFF, 0x34, 0x3C },
		{ TEXT("ExhaustThrusterIdleColour"), 0x22, 0x60, 0x78 },
		{ TEXT("ExhaustThrusterPreheatColour"), 0xFF, 0xB6, 0x50 },
		{ TEXT("DriftBoostBlueBodyColour"), 0x26, 0x84, 0xFF },
		{ TEXT("DriftBoostBlueEdgeColour"), 0x63, 0xE7, 0xFF },
		{ TEXT("DriftBoostYellowBodyColour"), 0xFF, 0xD5, 0x2E },
		{ TEXT("DriftBoostYellowEdgeColour"), 0xFF, 0x95, 0x1F },
		{ TEXT("DriftBoostRedBodyColour"), 0xFF, 0x34, 0x3C },
		{ TEXT("DriftBoostRedEdgeColour"), 0xD9, 0x09, 0x42 },
		{ TEXT("DriftChargeBlueColour"), 0x25, 0x8A, 0xFF },
		{ TEXT("DriftChargeYellowColour"), 0xFF, 0xCE, 0x13 },
		{ TEXT("DriftChargeRedColour"), 0xFF, 0x23, 0x3C },
	};

	/** A tunable field of the class defaults: where it lives and the object whose value it is. */
	struct FSKKBShipTunableField
	{
		FString Path;
		FProperty* Property = nullptr;
		const void* Container = nullptr;
	};

	/**
	 * The property types the class-default tripwire pins, and the ones an asset's unedited fields follow: float,
	 * double, int, bool and FLinearColor. The exhaust's colour families are FLinearColor tuning values, so the
	 * tripwire pins them too. skkb.Tune still lists numbers and bools only: a colour is not a value it can print or
	 * set, so SKKBShipTuneCommands.cpp leaves FLinearColor out of its own IsTunableType.
	 */
	bool IsSKKBShipTunableType(const FProperty& Property)
	{
		if (Property.IsA<FFloatProperty>() || Property.IsA<FDoubleProperty>()
			|| Property.IsA<FIntProperty>() || Property.IsA<FBoolProperty>())
		{
			return true;
		}
		if (const FStructProperty* StructProperty = CastField<FStructProperty>(&Property))
		{
			return StructProperty->Struct == TBaseStructure<FLinearColor>::Get();
		}
		return false;
	}

	/**
	 * Whether the details view makes a row for Property (the same rule as SKKBTuningLayout::IsDetailsRow, which the
	 * game module cannot include): editable, not deprecated, not hidden on an instance and not an inline edit condition.
	 * A field without a row is not one a designer tunes, so the tripwire does not pin it.
	 */
	bool IsSKKBShipDetailsRow(const FProperty& Property)
	{
		if (!Property.HasAnyPropertyFlags(CPF_Edit) || Property.HasAnyPropertyFlags(CPF_Deprecated)
			|| Property.HasAnyPropertyFlags(CPF_DisableEditOnInstance))
		{
			return false;
		}
#if WITH_METADATA
		return !Property.HasMetaData(TEXT("InlineEditConditionToggle"));
#else
		return true;
#endif
	}

	/**
	 * Editable fields the tripwire deliberately does not pin: the plugin's two parameter structs, whose fields are
	 * pinned through FFlightBodyParams and FFlightControlParams themselves. Any other field of a type the tripwire
	 * cannot pin (anything but float/double/int/bool) fails the tripwire below with its path until someone adds a
	 * row type for it or lists it here as not tunable.
	 */
	const TCHAR* const GSKKBShipNotTunableFields[] =
	{
		TEXT("Body"),
		TEXT("Control"),
	};

	/** Paths of the editable fields the tripwire cannot pin and that are not listed as not tunable. */
	TArray<FString> FindSKKBShipUnpinnedFields(UClass* TuningClass)
	{
		TSet<FString> NotTunable;
		for (const TCHAR* Path : GSKKBShipNotTunableFields)
		{
			NotTunable.Add(Path);
		}

		TArray<FString> Unpinned;
		const auto CheckField = [&Unpinned, &NotTunable](const FString& Path, const FProperty& Property)
		{
			if (IsSKKBShipDetailsRow(Property) && !IsSKKBShipTunableType(Property) && !NotTunable.Contains(Path))
			{
				Unpinned.Add(Path);
			}
		};
		const auto CheckStruct = [&CheckField](const UStruct* Struct, const TCHAR* Prefix)
		{
			for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
			{
				CheckField(Prefix ? FString::Printf(TEXT("%s.%s"), Prefix, *It->GetName()) : It->GetName(), **It);
			}
		};

		// Include super: the inherited Body and Control are the two containers the not-tunable list names.
		for (TFieldIterator<FProperty> It(TuningClass); It; ++It)
		{
			CheckField(It->GetName(), **It);
		}
		CheckStruct(FFlightBodyParams::StaticStruct(), TEXT("Body"));
		CheckStruct(FFlightControlParams::StaticStruct(), TEXT("Control"));
		return Unpinned;
	}

	/** Every tunable field: the tuning's own, then Body's, then Control's, in declaration order. */
	TArray<FSKKBShipTunableField> GetSKKBShipTunableFields(const USKKBShipTuning& ClassDefaults)
	{
		TArray<FSKKBShipTunableField> Fields;
		for (TFieldIterator<FProperty> It(USKKBShipTuning::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			if (IsSKKBShipDetailsRow(**It) && IsSKKBShipTunableType(**It))
			{
				Fields.Add(FSKKBShipTunableField{ It->GetName(), *It, &ClassDefaults });
			}
		}
		const auto AddStructFields = [&Fields, &ClassDefaults](const UStruct* Struct, const TCHAR* Prefix, const void* Container)
		{
			for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
			{
				if (IsSKKBShipDetailsRow(**It) && IsSKKBShipTunableType(**It))
				{
					Fields.Add(FSKKBShipTunableField{
						FString::Printf(TEXT("%s.%s"), Prefix, *It->GetName()), *It, Container });
				}
			}
		};
		AddStructFields(FFlightBodyParams::StaticStruct(), TEXT("Body"), &ClassDefaults.Body);
		AddStructFields(FFlightControlParams::StaticStruct(), TEXT("Control"), &ClassDefaults.Control);
		return Fields;
	}

	/** The field's value the way the failure message shows it: 2.6, 10000, true. */
	FString DescribeSKKBShipFieldValue(const FSKKBShipTunableField& Field)
	{
		const void* Container = Field.Container;
		if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Field.Property))
		{
			return BoolProperty->GetPropertyValue_InContainer(Container) ? TEXT("true") : TEXT("false");
		}
		if (const FIntProperty* IntProperty = CastField<FIntProperty>(Field.Property))
		{
			return FString::FromInt(IntProperty->GetPropertyValue_InContainer(Container));
		}
		if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(Field.Property))
		{
			return FString::Printf(TEXT("%g"), static_cast<double>(FloatProperty->GetPropertyValue_InContainer(Container)));
		}
		if (const FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Field.Property))
		{
			return FString::Printf(TEXT("%g"), DoubleProperty->GetPropertyValue_InContainer(Container));
		}
		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Field.Property))
		{
			if (StructProperty->Struct == TBaseStructure<FLinearColor>::Get())
			{
				const FLinearColor& Value = *StructProperty->ContainerPtrToValuePtr<FLinearColor>(Container);
				return FString::Printf(TEXT("(R=%g, G=%g, B=%g, A=%g)"), Value.R, Value.G, Value.B, Value.A);
			}
		}
		return TEXT("<not a tunable type>");
	}

	/** Floats within 1e-5 * max(1, |expected|); ints exactly. */
	bool DoesSKKBShipNumberMatch(const FSKKBShipTunableField& Field, const double Expected)
	{
		const void* Container = Field.Container;
		const double Tolerance = 1.0e-5 * FMath::Max(1.0, FMath::Abs(Expected));
		if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(Field.Property))
		{
			return FMath::IsNearlyEqual(static_cast<double>(FloatProperty->GetPropertyValue_InContainer(Container)),
				Expected, Tolerance);
		}
		if (const FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Field.Property))
		{
			return FMath::IsNearlyEqual(DoubleProperty->GetPropertyValue_InContainer(Container), Expected, Tolerance);
		}
		if (const FIntProperty* IntProperty = CastField<FIntProperty>(Field.Property))
		{
			return static_cast<double>(IntProperty->GetPropertyValue_InContainer(Container)) == Expected;
		}
		return false;
	}

	/** Bools exactly. */
	bool DoesSKKBShipBoolMatch(const FSKKBShipTunableField& Field, const bool bExpected)
	{
		const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Field.Property);
		return BoolProperty && BoolProperty->GetPropertyValue_InContainer(Field.Container) == bExpected;
	}

	/**
	 * Colours as their sRGB bytes with alpha 255: the field must be an FLinearColor and equal the bytes' linear value
	 * within 1e-6 per channel. The default is authored as FLinearColor(FColor(R, G, B, 255)), so it converts through
	 * the same sRGB table and matches exactly.
	 */
	bool DoesSKKBShipColourMatch(const FSKKBShipTunableField& Field, const FSKKBShipTunableColourDefault& Row)
	{
		const FStructProperty* StructProperty = CastField<FStructProperty>(Field.Property);
		if (!StructProperty || StructProperty->Struct != TBaseStructure<FLinearColor>::Get())
		{
			return false;
		}
		const FLinearColor& Value = *StructProperty->ContainerPtrToValuePtr<FLinearColor>(Field.Container);
		return FLinearColor(FColor(Row.R, Row.G, Row.B, 255)).Equals(Value, 1.0e-6f);
	}

	/** The message a changed default fails with. */
	FString DescribeSKKBShipDefaultChange(const FSKKBShipTunableField& Field, const FString& Expected)
	{
		return FString::Printf(TEXT("C++ default of %s changed (%s -> %s). Values left unedited in DA_SKKBShipTuning ")
			TEXT("follow it; if intended, update this table."), *Field.Path, *Expected, *DescribeSKKBShipFieldValue(Field));
	}
}

BEGIN_DEFINE_SPEC(FSKKBShipTuningDefaultsSpec, "SKKB.Ship.TuningDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBShipTuningDefaultsSpec)

void FSKKBShipTuningDefaultsSpec::Define()
{
	It("converts the planet collision numbers to cm/s", [this]()
	{
		USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
		Tuning->PlanetBounce = 0.5f;
		Tuning->PlanetSlideKeep = 0.75f;
		Tuning->PlanetMinBounceSpeedMs = 3.f;
		Tuning->PlanetMaxBounceSpeedMs = 12.f;
		Tuning->PlanetBounceCooldownSeconds = 2.f;
		const PlanetContactMath::FParams Params = Tuning->GetPlanetContactParams();
		TestEqual(TEXT("bounce"), Params.Bounce, 0.5);
		TestEqual(TEXT("slide keep"), Params.SlideKeep, 0.75);
		TestEqual(TEXT("minimum speed in cm/s"), Params.MinBounceSpeedCmS, 300.0);
		TestEqual(TEXT("maximum speed in cm/s"), Params.MaxBounceSpeedCmS, 1200.0);
		TestEqual(TEXT("cooldown"), Params.BounceCooldownS, 2.0);
	});

	It("keeps every C++ default the designers' asset falls back to", [this]()
	{
		const USKKBShipTuning* ClassDefaults = GetDefault<USKKBShipTuning>();
		if (!TestNotNull(TEXT("USKKBShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		TMap<FString, FSKKBShipTunableField> FieldsByPath;
		for (const FSKKBShipTunableField& Field : GetSKKBShipTunableFields(*ClassDefaults))
		{
			FieldsByPath.Add(Field.Path, Field);
		}

		for (const FSKKBShipTunableNumberDefault& Row : GSKKBShipTunableNumberDefaults)
		{
			const FSKKBShipTunableField* Field = FieldsByPath.Find(Row.Path);
			if (!Field)
			{
				continue; // The next test reports the missing row.
			}
			const FString Expected = FString::Printf(TEXT("%g"), Row.Value);
			TestTrue(*DescribeSKKBShipDefaultChange(*Field, Expected), DoesSKKBShipNumberMatch(*Field, Row.Value));
		}

		for (const FSKKBShipTunableBoolDefault& Row : GSKKBShipTunableBoolDefaults)
		{
			const FSKKBShipTunableField* Field = FieldsByPath.Find(Row.Path);
			if (!Field)
			{
				continue; // The next test reports the missing row.
			}
			const FString Expected = Row.bValue ? TEXT("true") : TEXT("false");
			TestTrue(*DescribeSKKBShipDefaultChange(*Field, Expected), DoesSKKBShipBoolMatch(*Field, Row.bValue));
		}

		for (const FSKKBShipTunableColourDefault& Row : GSKKBShipTunableColourDefaults)
		{
			const FSKKBShipTunableField* Field = FieldsByPath.Find(Row.Path);
			if (!Field)
			{
				continue; // The next test reports the missing row.
			}
			const FString Expected = FString::Printf(TEXT("#%02X%02X%02X"), Row.R, Row.G, Row.B);
			TestTrue(*DescribeSKKBShipDefaultChange(*Field, Expected), DoesSKKBShipColourMatch(*Field, Row));
		}
	});

	It("has a row for every tunable field and no other", [this]()
	{
		const USKKBShipTuning* ClassDefaults = GetDefault<USKKBShipTuning>();
		if (!TestNotNull(TEXT("USKKBShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		TSet<FString> FieldPaths;
		for (const FSKKBShipTunableField& Field : GetSKKBShipTunableFields(*ClassDefaults))
		{
			FieldPaths.Add(Field.Path);
		}

		TSet<FString> RowPaths;
		const auto AddRow = [this, &RowPaths](const TCHAR* Path)
		{
			bool bAlreadyThere = false;
			RowPaths.Add(Path, &bAlreadyThere);
			TestFalse(*FString::Printf(TEXT("%s has more than one row"), Path), bAlreadyThere);
		};
		for (const FSKKBShipTunableNumberDefault& Row : GSKKBShipTunableNumberDefaults)
		{
			AddRow(Row.Path);
		}
		for (const FSKKBShipTunableBoolDefault& Row : GSKKBShipTunableBoolDefaults)
		{
			AddRow(Row.Path);
		}
		for (const FSKKBShipTunableColourDefault& Row : GSKKBShipTunableColourDefaults)
		{
			AddRow(Row.Path);
		}

		for (const FSKKBShipTunableField& Field : GetSKKBShipTunableFields(*ClassDefaults))
		{
			TestTrue(*FString::Printf(TEXT("%s has no row: add its default here"), *Field.Path),
				RowPaths.Contains(Field.Path));
		}
		for (const FString& RowPath : RowPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is not a tunable field: remove its row"), *RowPath),
				FieldPaths.Contains(RowPath));
		}
	});

	It("fails on an editable field whose type it cannot pin", [this]()
	{
		// Delta serialization makes every unedited field follow C++, whatever its type. A field of a type this table
		// cannot pin would silently change every asset that leaves it unedited, so it has to be named.
		for (const FString& Path : FindSKKBShipUnpinnedFields(USKKBShipTuning::StaticClass()))
		{
			AddError(FString::Printf(TEXT(
				"%s is editable but this tripwire has no default row for its type. Add a row type for it here, or list it in GSKKBShipNotTunableFields if it is not a tunable value."),
				*Path));
		}
	});

	It("reports an editable field of a type it cannot pin", [this]()
	{
		const TArray<FString> Unpinned =
			FindSKKBShipUnpinnedFields(USKKBShipTuningDefaultsTestTuning::StaticClass());
		TestEqual(TEXT("one unpinned field"), Unpinned.Num(), 1);
		TestEqualSensitive(TEXT("the unpinned field is named by its path"),
			Unpinned.Num() > 0 ? Unpinned[0] : FString(), FString(TEXT("TrailSize")));
	});

	It("builds the exhaust prototype tuning from the golden values", [this]()
	{
		// MakeSKKBExhaustProtoTuning is how the exhaust's other specs read the prototype's numbers, so its mapping is
		// checked here: every golden-mapped field is compared with the golden header. Today every golden value equals
		// the class default, so this pins the mapping (a cross-wired field such as ShortFrac <- MidFrac fails) and the
		// compile of the helper and the golden header, not the assignment itself; once a golden value moves away from
		// its default, the same checks pin the assignment too.
		USKKBShipTuning* Proto = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("the prototype tuning"), Proto))
		{
			return;
		}
		const USKKBShipTuning* ClassDefaults = GetDefault<USKKBShipTuning>();
		if (!TestNotNull(TEXT("USKKBShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		const auto CheckFloat = [this](const TCHAR* FieldName, const float Value, const double Golden)
		{
			TestEqual(*FString::Printf(TEXT("%s is the golden value"), FieldName), Value,
				static_cast<float>(Golden), 1.0e-6f);
		};
		const auto CheckColour = [this](const TCHAR* FieldName, const FLinearColor& Value,
			const SKKBExhaustGolden::FSrgb& Golden)
		{
			TestTrue(*FString::Printf(TEXT("%s is the golden sRGB bytes with alpha 255"), FieldName),
				Value.Equals(FLinearColor(FColor(Golden.R, Golden.G, Golden.B, 255)), 1.0e-6f));
		};

		// The ramps and the roll rate.
		CheckFloat(TEXT("ExhaustThrottleRiseRate"), Proto->ExhaustThrottleRiseRate, SKKBExhaustGolden::RiseRate);
		CheckFloat(TEXT("ExhaustThrottleFallRate"), Proto->ExhaustThrottleFallRate, SKKBExhaustGolden::FallRate);
		CheckFloat(TEXT("ExhaustBurnerRampS"), Proto->ExhaustBurnerRampS, SKKBExhaustGolden::BurnerRampSec);
		CheckFloat(TEXT("ExhaustWarpFadeS"), Proto->ExhaustWarpFadeS, SKKBExhaustGolden::WarpFadeSec);
		CheckFloat(TEXT("ExhaustWarpCycleS"), Proto->ExhaustWarpCycleS, SKKBExhaustGolden::WarpCycleSec);
		CheckFloat(TEXT("ExhaustRerollHz"), Proto->ExhaustRerollHz, SKKBExhaustGolden::RerollHz);

		// The shape, the colour state's thresholds and the nozzle glow.
		CheckFloat(TEXT("ExhaustLengthFull"), Proto->ExhaustLengthFull, SKKBExhaustGolden::LengthFull);
		CheckFloat(TEXT("ExhaustCentralLenMult"), Proto->ExhaustCentralLenMult, SKKBExhaustGolden::CentralLenMult);
		CheckFloat(TEXT("ExhaustBurnerLenMult"), Proto->ExhaustBurnerLenMult, SKKBExhaustGolden::BurnerLenMult);
		CheckFloat(TEXT("ExhaustBurnerFlareMult"), Proto->ExhaustBurnerFlareMult, SKKBExhaustGolden::BurnerFlareMult);
		CheckFloat(TEXT("ExhaustFlareSlope"), Proto->ExhaustFlareSlope, SKKBExhaustGolden::FlareSlope);
		CheckFloat(TEXT("ExhaustRootThick"), Proto->ExhaustRootThick, SKKBExhaustGolden::RootThick);
		CheckFloat(TEXT("ExhaustMinTipThick"), Proto->ExhaustMinTipThick, SKKBExhaustGolden::MinTipThick);
		CheckFloat(TEXT("ExhaustShortFrac"), Proto->ExhaustShortFrac, SKKBExhaustGolden::ShortFrac);
		CheckFloat(TEXT("ExhaustMidFrac"), Proto->ExhaustMidFrac, SKKBExhaustGolden::MidFrac);
		CheckFloat(TEXT("ExhaustSpikeBoost"), Proto->ExhaustSpikeBoost, SKKBExhaustGolden::SpikeBoost);
		CheckFloat(TEXT("ExhaustThickWhiteThresh"), Proto->ExhaustThickWhiteThresh, SKKBExhaustGolden::ThickWhiteThresh);
		CheckFloat(TEXT("ExhaustTeethAmp"), Proto->ExhaustTeethAmp, SKKBExhaustGolden::TeethAmp);
		CheckFloat(TEXT("ExhaustEdgeSoftness"), Proto->ExhaustEdgeSoftness, SKKBExhaustGolden::EdgeSoftness);
		CheckFloat(TEXT("ExhaustTailOpacity"), Proto->ExhaustTailOpacity, SKKBExhaustGolden::TailOpacity);
		CheckFloat(TEXT("ExhaustIntensity"), Proto->ExhaustIntensity, SKKBExhaustGolden::Intensity);
		CheckFloat(TEXT("ExhaustRootGlow"), Proto->ExhaustRootGlow, SKKBExhaustGolden::RootGlow);
		CheckFloat(TEXT("ExhaustLowEndThrottle"), Proto->ExhaustLowEndThrottle, SKKBExhaustGolden::LowEndThrottle);
		CheckFloat(TEXT("ExhaustFullThrottle"), Proto->ExhaustFullThrottle, SKKBExhaustGolden::FullThrottle);
		CheckFloat(TEXT("ExhaustWarpBandFreq"), Proto->ExhaustWarpBandFreq, SKKBExhaustGolden::WarpBandFreq);
		CheckFloat(TEXT("ExhaustWarpSaturation"), Proto->ExhaustWarpSaturation, SKKBExhaustGolden::WarpUiSat);
		CheckFloat(TEXT("ExhaustNozzleGlowStrength"), Proto->ExhaustNozzleGlowStrength, SKKBExhaustGolden::WashStrength);
		CheckFloat(TEXT("ExhaustNozzleGlowRadius"), Proto->ExhaustNozzleGlowRadius, SKKBExhaustGolden::NozzleGlowRadius);

		// The burner sparkle switch, then the three colour families and the thruster's rest colour.
		TestEqual(TEXT("bExhaustBurnerSparkles is the golden switch"), Proto->bExhaustBurnerSparkles,
			SKKBExhaustGolden::BurnerSparkles);
		CheckColour(TEXT("ExhaustLowCoreColour"), Proto->ExhaustLowCoreColour, SKKBExhaustGolden::LowCore);
		CheckColour(TEXT("ExhaustLowTeethColour"), Proto->ExhaustLowTeethColour, SKKBExhaustGolden::LowTeeth);
		CheckColour(TEXT("ExhaustLowDeepColour"), Proto->ExhaustLowDeepColour, SKKBExhaustGolden::LowDeep);
		CheckColour(TEXT("ExhaustFullCoreColour"), Proto->ExhaustFullCoreColour, SKKBExhaustGolden::FullCore);
		CheckColour(TEXT("ExhaustFullTeethColour"), Proto->ExhaustFullTeethColour, SKKBExhaustGolden::FullTeeth);
		CheckColour(TEXT("ExhaustFullDeepColour"), Proto->ExhaustFullDeepColour, SKKBExhaustGolden::FullDeep);
		CheckColour(TEXT("ExhaustBurnerCoreColour"), Proto->ExhaustBurnerCoreColour, SKKBExhaustGolden::BurnCore);
		CheckColour(TEXT("ExhaustBurnerTeethColour"), Proto->ExhaustBurnerTeethColour, SKKBExhaustGolden::BurnTeeth);
		CheckColour(TEXT("ExhaustBurnerDeepColour"), Proto->ExhaustBurnerDeepColour, SKKBExhaustGolden::BurnDeep);
		CheckColour(TEXT("ExhaustThrusterIdleColour"), Proto->ExhaustThrusterIdleColour, SKKBExhaustGolden::ThrusterIdle);

		// The fields without a golden counterpart, and every other tuning field, keep the class defaults.
		TestEqual(TEXT("a field with no golden counterpart keeps the class default"),
			Proto->ExhaustWarpMinSpeedMs, ClassDefaults->ExhaustWarpMinSpeedMs, 1.0e-6f);
		TestEqual(TEXT("a non-exhaust field keeps the class default"),
			Proto->ModelRadiusM, ClassDefaults->ModelRadiusM, 1.0e-6f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
