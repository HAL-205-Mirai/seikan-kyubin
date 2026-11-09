#include "Misc/AutomationTest.h"

#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "Ship/SeikanShipTuning.h"
#include "Ship/Tests/SeikanShipTuningDefaultsTestTypes.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** One number of the class defaults: a float or int field's path and the value an unedited asset follows. */
	struct FSeikanShipTunableNumberDefault
	{
		const TCHAR* Path;
		double Value;
	};

	/** One bool of the class defaults, exact. */
	struct FSeikanShipTunableBoolDefault
	{
		const TCHAR* Path;
		bool bValue;
	};

	/**
	 * Every tunable field's C++ default. The values are the numbers the ship flies at upstream master 26de80e (the PIE
	 * listing in verify/baseline-26de80e/tune-listing.json; before #40 they were the same as the 0ae3e64 baseline): a
	 * USeikanShipTuning asset stores only the fields that differ from these, so changing one here changes every asset
	 * that leaves that field unedited. Body.GroundClearance is missing from that listing (seikan.Tune hid the derived
	 * value); its default is the collision radius, 1 m.
	 */
	const FSeikanShipTunableNumberDefault GSeikanShipTunableNumberDefaults[] =
	{
		{ TEXT("ModelRadiusM"), 2.6 },
		{ TEXT("ModelYawDeg"), -90.0 },
		{ TEXT("CollisionRadiusM"), 1.0 },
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
		{ TEXT("Control.DriftTurnMultiplier"), 1.5 },
		{ TEXT("Control.DriftSteerRate"), 40.0 },
		{ TEXT("Control.DriftAlignGain"), 0.0 },
		{ TEXT("Control.DriftChargeRate"), 1.0 },
		{ TEXT("Control.DriftMinSpeed"), 8.0 },
		{ TEXT("Control.DriftMaxSpeed"), 40.0 },
		{ TEXT("Control.DriftMinSlip"), 10.0 },
		{ TEXT("Control.DriftBoostMinCharge"), 0.15 },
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
		{ TEXT("Control.ArmLength"), 14.0 },
		{ TEXT("Control.CameraHeight"), 2.5 },
		// The chase camera's inertia (#40), the prototype's shake, and the rest of the camera.
		{ TEXT("Control.CameraPositionDamping"), 0.6 },
		{ TEXT("Control.CameraLookLagSpeed"), 12.0 },
		{ TEXT("Control.CameraLookDamping"), 0.6 },
		{ TEXT("Control.CameraLookMaxOffsetDeg"), 8.0 },
		{ TEXT("Control.CameraShakeAmplitude"), 0.03 },
		{ TEXT("Control.CameraBurnShakeAmplitude"), 0.05 },
		{ TEXT("Control.CameraLagSpeed"), 10.0 },
		{ TEXT("Control.CameraRotationLagSpeed"), 12.0 },
		{ TEXT("Control.CameraSpeedTiltDeg"), 2.0 },
		{ TEXT("Control.CameraTiltInterpSpeed"), 6.0 },
		{ TEXT("Control.BaseFOV"), 121.28 },
		{ TEXT("Control.AfterburnerFOVBonus"), 11.27 },
		{ TEXT("Control.FOVInterpSpeed"), 4.0 },
		{ TEXT("Control.FreeLookSensitivity"), 6.6 },
		{ TEXT("Control.FreeLookStickRate"), 140.0 },
		{ TEXT("Control.FreeLookReturnSpeed"), 8.0 },
		{ TEXT("Control.FreeLookYawLimit"), 170.0 },
		{ TEXT("Control.FreeLookPitchLimit"), 80.0 },
		{ TEXT("Control.StickLookEngageThreshold"), 0.05 },
		{ TEXT("Control.CameraRollMax"), 15.0 },
		{ TEXT("Control.CameraRollDeadzone"), 0.1 },
		{ TEXT("Control.CameraRollInterpSpeed"), 3.0 },
	};

	const FSeikanShipTunableBoolDefault GSeikanShipTunableBoolDefaults[] =
	{
		{ TEXT("Control.bInvertPitch"), false },
		{ TEXT("Control.bChaseCamera"), true },
		{ TEXT("Control.bCameraLookLeads"), true },
		{ TEXT("Control.bCameraCollisionTest"), false },
		{ TEXT("Control.bInvertFreeLookPitch"), false },
	};

	/** A tunable field of the class defaults: where it lives and the object whose value it is. */
	struct FSeikanShipTunableField
	{
		FString Path;
		FProperty* Property = nullptr;
		const void* Container = nullptr;
	};

	/** The property types seikan.Tune lists, and the ones an asset's unedited fields follow: float, double, int, bool. */
	bool IsSeikanShipTunableType(const FProperty& Property)
	{
		return Property.IsA<FFloatProperty>() || Property.IsA<FDoubleProperty>()
			|| Property.IsA<FIntProperty>() || Property.IsA<FBoolProperty>();
	}

	/**
	 * Whether the details view makes a row for Property (the same rule as SeikanTuningLayout::IsDetailsRow, which the
	 * game module cannot include): editable, not deprecated, not hidden on an instance and not an inline edit condition.
	 * A field without a row is not one a designer tunes, so the tripwire does not pin it.
	 */
	bool IsSeikanShipDetailsRow(const FProperty& Property)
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
	const TCHAR* const GSeikanShipNotTunableFields[] =
	{
		TEXT("Body"),
		TEXT("Control"),
	};

	/** Paths of the editable fields the tripwire cannot pin and that are not listed as not tunable. */
	TArray<FString> FindSeikanShipUnpinnedFields(UClass* TuningClass)
	{
		TSet<FString> NotTunable;
		for (const TCHAR* Path : GSeikanShipNotTunableFields)
		{
			NotTunable.Add(Path);
		}

		TArray<FString> Unpinned;
		const auto CheckField = [&Unpinned, &NotTunable](const FString& Path, const FProperty& Property)
		{
			if (IsSeikanShipDetailsRow(Property) && !IsSeikanShipTunableType(Property) && !NotTunable.Contains(Path))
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
	TArray<FSeikanShipTunableField> GetSeikanShipTunableFields(const USeikanShipTuning& ClassDefaults)
	{
		TArray<FSeikanShipTunableField> Fields;
		for (TFieldIterator<FProperty> It(USeikanShipTuning::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			if (IsSeikanShipDetailsRow(**It) && IsSeikanShipTunableType(**It))
			{
				Fields.Add(FSeikanShipTunableField{ It->GetName(), *It, &ClassDefaults });
			}
		}
		const auto AddStructFields = [&Fields, &ClassDefaults](const UStruct* Struct, const TCHAR* Prefix, const void* Container)
		{
			for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
			{
				if (IsSeikanShipDetailsRow(**It) && IsSeikanShipTunableType(**It))
				{
					Fields.Add(FSeikanShipTunableField{
						FString::Printf(TEXT("%s.%s"), Prefix, *It->GetName()), *It, Container });
				}
			}
		};
		AddStructFields(FFlightBodyParams::StaticStruct(), TEXT("Body"), &ClassDefaults.Body);
		AddStructFields(FFlightControlParams::StaticStruct(), TEXT("Control"), &ClassDefaults.Control);
		return Fields;
	}

	/** The field's value the way the failure message shows it: 2.6, 10000, true. */
	FString DescribeSeikanShipFieldValue(const FSeikanShipTunableField& Field)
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
		return TEXT("<not a tunable type>");
	}

	/** Floats within 1e-5 * max(1, |expected|); ints exactly. */
	bool DoesSeikanShipNumberMatch(const FSeikanShipTunableField& Field, const double Expected)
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
	bool DoesSeikanShipBoolMatch(const FSeikanShipTunableField& Field, const bool bExpected)
	{
		const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Field.Property);
		return BoolProperty && BoolProperty->GetPropertyValue_InContainer(Field.Container) == bExpected;
	}

	/** The message a changed default fails with. */
	FString DescribeSeikanShipDefaultChange(const FSeikanShipTunableField& Field, const FString& Expected)
	{
		return FString::Printf(TEXT("C++ default of %s changed (%s -> %s). Values left unedited in DA_SeikanShipTuning ")
			TEXT("follow it; if intended, update this table."), *Field.Path, *Expected, *DescribeSeikanShipFieldValue(Field));
	}
}

BEGIN_DEFINE_SPEC(FSeikanShipTuningDefaultsSpec, "SeikanKyubin.Ship.TuningDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSeikanShipTuningDefaultsSpec)

void FSeikanShipTuningDefaultsSpec::Define()
{
	It("keeps every C++ default the designers' asset falls back to", [this]()
	{
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("USeikanShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		TMap<FString, FSeikanShipTunableField> FieldsByPath;
		for (const FSeikanShipTunableField& Field : GetSeikanShipTunableFields(*ClassDefaults))
		{
			FieldsByPath.Add(Field.Path, Field);
		}

		for (const FSeikanShipTunableNumberDefault& Row : GSeikanShipTunableNumberDefaults)
		{
			const FSeikanShipTunableField* Field = FieldsByPath.Find(Row.Path);
			if (!Field)
			{
				continue; // The next test reports the missing row.
			}
			const FString Expected = FString::Printf(TEXT("%g"), Row.Value);
			TestTrue(*DescribeSeikanShipDefaultChange(*Field, Expected), DoesSeikanShipNumberMatch(*Field, Row.Value));
		}

		for (const FSeikanShipTunableBoolDefault& Row : GSeikanShipTunableBoolDefaults)
		{
			const FSeikanShipTunableField* Field = FieldsByPath.Find(Row.Path);
			if (!Field)
			{
				continue; // The next test reports the missing row.
			}
			const FString Expected = Row.bValue ? TEXT("true") : TEXT("false");
			TestTrue(*DescribeSeikanShipDefaultChange(*Field, Expected), DoesSeikanShipBoolMatch(*Field, Row.bValue));
		}
	});

	It("has a row for every tunable field and no other", [this]()
	{
		const USeikanShipTuning* ClassDefaults = GetDefault<USeikanShipTuning>();
		if (!TestNotNull(TEXT("USeikanShipTuning defaults"), ClassDefaults))
		{
			return;
		}

		TSet<FString> FieldPaths;
		for (const FSeikanShipTunableField& Field : GetSeikanShipTunableFields(*ClassDefaults))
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
		for (const FSeikanShipTunableNumberDefault& Row : GSeikanShipTunableNumberDefaults)
		{
			AddRow(Row.Path);
		}
		for (const FSeikanShipTunableBoolDefault& Row : GSeikanShipTunableBoolDefaults)
		{
			AddRow(Row.Path);
		}

		for (const FSeikanShipTunableField& Field : GetSeikanShipTunableFields(*ClassDefaults))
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
		for (const FString& Path : FindSeikanShipUnpinnedFields(USeikanShipTuning::StaticClass()))
		{
			AddError(FString::Printf(TEXT(
				"%s is editable but this tripwire has no default row for its type. Add a row type for it here, or list it in GSeikanShipNotTunableFields if it is not a tunable value."),
				*Path));
		}
	});

	It("reports an editable field of a type it cannot pin", [this]()
	{
		const TArray<FString> Unpinned =
			FindSeikanShipUnpinnedFields(USeikanShipTuningDefaultsTestTuning::StaticClass());
		TestEqual(TEXT("one unpinned field"), Unpinned.Num(), 1);
		TestEqualSensitive(TEXT("the unpinned field is named by its path"),
			Unpinned.Num() > 0 ? Unpinned[0] : FString(), FString(TEXT("TrailColor")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
