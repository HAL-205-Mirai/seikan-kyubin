#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "IDetailTreeNode.h"
#include "IPropertyRowGenerator.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorDelegates.h"
#include "PropertyEditorModule.h"
#include "Score/ScoreComboParams.h"
#include "SeikanScoreTuningCustomization.h"
#include "SeikanShipTuningCustomization.h"
#include "SeikanTuningLayout.h"
#include "Ship/SeikanShipTuning.h"
#include "Tests/SeikanTuningLayoutTestTypes.h"
#include "UObject/UnrealType.h"

namespace
{
	/** One field's expected slot. Subgroup is null when the row sits directly in the category. */
	struct FSeikanExpectedSlot
	{
		const TCHAR* Name;
		const TCHAR* Group;
		const TCHAR* Subgroup;
	};

	/**
	 * Every field of USeikanShipTuning that the class declares itself. Fields added later fail the tests below
	 * until they have a row here (the tripwire from the plan's review focus 5).
	 */
	const FSeikanExpectedSlot GSeikanTuningLayoutShipOwnRows[] =
	{
		{ TEXT("ModelRadiusM"), TEXT("Size"), nullptr },
		{ TEXT("ModelYawDeg"), TEXT("Size"), nullptr },
		{ TEXT("CollisionRadiusM"), TEXT("Size"), nullptr },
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
	};

	/** Every field of FFlightControlParams, in the groups the layout puts it in. */
	const FSeikanExpectedSlot GSeikanTuningLayoutControlRows[] =
	{
		{ TEXT("Acceleration"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("Deceleration"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("TopSpeed"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("AfterburnerMultiplier"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("AlignGain"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("ContactGripLossSeconds"), TEXT("FlightAndCamera"), TEXT("Speed") },
		{ TEXT("DriftTurnMultiplier"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftSteerRate"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftAlignGain"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftChargeRate"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftMinSpeed"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftMaxSpeed"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftMinSlip"), TEXT("FlightAndCamera"), TEXT("Drift") },
		{ TEXT("DriftBoostMinCharge"), TEXT("FlightAndCamera"), TEXT("Drift") },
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
	const FSeikanExpectedSlot GSeikanTuningLayoutBodyRows[] =
	{
		{ TEXT("MeshYawOffsetDeg"), TEXT("SeikanBody"), TEXT("Frame") },
		{ TEXT("StickDeadzone"), TEXT("SeikanBody"), TEXT("Input") },
		{ TEXT("StickExponent"), TEXT("SeikanBody"), TEXT("Input") },
		{ TEXT("TriggerDeadzone"), TEXT("SeikanBody"), TEXT("Input") },
		{ TEXT("CameraProbeRadius"), TEXT("SeikanBody"), TEXT("CameraProbe") },
		{ TEXT("Friction"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("Restitution"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("ContactWindow"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("ContactAltitude"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("LandedMaxSpeed"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("LandedMaxAngularSpeed"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("LandedHoldTime"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("MinImpactSpeed"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("ImpactWarnSpeed"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("ImpactDangerSpeed"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("GroundClearance"), TEXT("SeikanBody"), TEXT("Contact") },
		{ TEXT("AltitudeTraceRange"), TEXT("SeikanBody"), TEXT("Contact") },
	};

	/** Every field of FSeikanScoreParams, in the named group it belongs to. */
	const FSeikanExpectedSlot GSeikanTuningLayoutScoreRows[] =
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
		{ TEXT("EnergyMax"), TEXT("Energy"), nullptr },
		{ TEXT("AfterburnerEnergyCost"), TEXT("Energy"), nullptr },
	};

	FString DescribeSeikanSlotSubgroup(const FSeikanTuningSlot& Slot)
	{
		return Slot.Subgroup.IsNone() ? FString(TEXT("None")) : Slot.Subgroup.ToString();
	}

	const FSeikanExpectedSlot* FindSeikanExpectedSlot(
		const FSeikanExpectedSlot* Rows, int32 RowCount, FName FieldName)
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
	bool DoesSeikanRowMatchStruct(UStruct& Struct, const TCHAR* Name, bool bOwnFieldsOnly)
	{
		const FProperty* Found = Struct.FindPropertyByName(FName(Name));
		return Found != nullptr && (!bOwnFieldsOnly || Found->GetOwnerStruct() == &Struct);
	}

	/** Checks one ship struct's every field against its table, and the table against the struct. */
	void CheckSeikanShipFields(
		FAutomationTestBase& Test,
		UStruct* Struct,
		FName StructMember,
		const FSeikanExpectedSlot* Rows,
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
			if (!SeikanTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSeikanExpectedSlot* Row = FindSeikanExpectedSlot(Rows, RowCount, PropertyIt->GetFName());
			if (Row == nullptr)
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s has no row in this test's table; add it to SeikanTuningLayout and to this test."),
					*Struct->GetName(), *PropertyIt->GetName()));
				continue;
			}

			const FSeikanTuningSlot Slot = SeikanTuningLayout::ClassifyShipField(**PropertyIt, StructMember);
			const FString Label = FString::Printf(TEXT("%s.%s"), *Struct->GetName(), *PropertyIt->GetName());
			Test.TestEqualSensitive(*FString::Printf(TEXT("%s group"), *Label),
				Slot.Group.ToString(), FString(Row->Group));
			Test.TestEqualSensitive(*FString::Printf(TEXT("%s subgroup"), *Label),
				DescribeSeikanSlotSubgroup(Slot),
				Row->Subgroup == nullptr ? FString(TEXT("None")) : FString(Row->Subgroup));
		}

		for (int32 RowIndex = 0; RowIndex < RowCount; ++RowIndex)
		{
			if (!DoesSeikanRowMatchStruct(*Struct, Rows[RowIndex].Name, bOwnFieldsOnly))
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s is in this test's table but not in the struct; remove its row."),
					*Struct->GetName(), Rows[RowIndex].Name));
			}
		}
	}

	/** Checks every FSeikanScoreParams field against its table; every field must have a named group. */
	void CheckSeikanScoreFields(
		FAutomationTestBase& Test,
		const FSeikanExpectedSlot* Rows,
		int32 RowCount)
	{
		UStruct* Struct = FSeikanScoreParams::StaticStruct();
		for (TFieldIterator<FProperty> PropertyIt(Struct); PropertyIt; ++PropertyIt)
		{
			// A field the details view makes no row for is not part of the layout; it needs no table row.
			if (!SeikanTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSeikanExpectedSlot* Row = FindSeikanExpectedSlot(Rows, RowCount, PropertyIt->GetFName());
			if (Row == nullptr)
			{
				Test.AddError(FString::Printf(
					TEXT("%s.%s has no row in this test's table; add it to SeikanTuningLayout and to this test."),
					*Struct->GetName(), *PropertyIt->GetName()));
				continue;
			}

			const FSeikanTuningSlot Slot = SeikanTuningLayout::ClassifyScoreField(**PropertyIt);
			const FString Label = FString::Printf(TEXT("%s.%s"), *Struct->GetName(), *PropertyIt->GetName());
			Test.TestEqualSensitive(*FString::Printf(TEXT("%s group"), *Label),
				Slot.Group.ToString(), FString(Row->Group));
			Test.TestTrue(*FString::Printf(TEXT("%s must not fall into Other"), *Label),
				Slot.Group != SeikanTuningLayout::ScoreOtherGroup && !Slot.Group.IsNone());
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
	struct FSeikanGeneratedRows
	{
		TMap<FName, int32> CountByProperty;
		TMap<FName, FName> GroupByProperty;
		TSet<FName> CategoryNames;

		int32 Count(FName PropertyName) const
		{
			const int32* Found = CountByProperty.Find(PropertyName);
			return Found ? *Found : 0;
		}
	};

	void CollectSeikanGeneratedRows(
		const TSharedRef<IDetailTreeNode>& Node, FName Category, FName Group, FSeikanGeneratedRows& OutRows)
	{
		const EDetailNodeType NodeType = Node->GetNodeType();
		const FName NodeName = Node->GetNodeName();
		if (NodeType == EDetailNodeType::Category && !NodeName.IsNone())
		{
			if (Category.IsNone())
			{
				Category = NodeName;
				OutRows.CategoryNames.Add(NodeName);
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
			CollectSeikanGeneratedRows(Child, Category, Group, OutRows);
		}
	}

	/**
	 * Generates the real details layout for Object through the property row generator the details panel uses,
	 * with Customization registered for CustomizedClass. Unlike the classifier tests, this catches a category
	 * the customization loses after classification.
	 */
	bool BuildSeikanGeneratedRows(
		FAutomationTestBase& Test,
		UObject* Object,
		UStruct* CustomizedClass,
		const FOnGetDetailCustomizationInstance& Customization,
		FSeikanGeneratedRows& OutRows)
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
			CollectSeikanGeneratedRows(Root, NAME_None, NAME_None, OutRows);
		}
		return true;
	}
}

BEGIN_DEFINE_SPEC(FSeikanTuningLayoutSpec, "SeikanKyubin.Editor.TuningLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSeikanTuningLayoutSpec)

void FSeikanTuningLayoutSpec::Define()
{
	It("classifies every field the ship class declares", [this]()
	{
		CheckSeikanShipFields(*this, USeikanShipTuning::StaticClass(), NAME_None,
			GSeikanTuningLayoutShipOwnRows, UE_ARRAY_COUNT(GSeikanTuningLayoutShipOwnRows), true);
	});

	It("treats only fields a details view can show as layout rows", [this]()
	{
		UClass* TuningClass = USeikanTuningLayoutSizeCollisionTuning::StaticClass();
		const auto Check = [this, TuningClass](const TCHAR* FieldName, bool bExpectedRow)
		{
			const FProperty* Property = FindFProperty<FProperty>(TuningClass, FName(FieldName));
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property))
			{
				return;
			}
			TestEqual(*FString::Printf(TEXT("%s is %sa details row"), FieldName, bExpectedRow ? TEXT("") : TEXT("not ")),
				SeikanTuningLayout::IsDetailsRow(*Property), bExpectedRow);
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
		UStruct* Struct = USeikanShipTuning::StaticClass();
		// Control is inherited from UFlightControlTuning: FindPropertyByName finds it, so without the owner check an
		// own-fields row for it would pass the table check while the classification loop skipped it.
		TestTrue(TEXT("Control is in the class's chain"), Struct->FindPropertyByName(FName(TEXT("Control"))) != nullptr);
		TestFalse(TEXT("Control is not an own field"),
			DoesSeikanRowMatchStruct(*Struct, TEXT("Control"), true));
		TestTrue(TEXT("Control is a field of the chain"),
			DoesSeikanRowMatchStruct(*Struct, TEXT("Control"), false));
		TestTrue(TEXT("ModelRadiusM is an own field"),
			DoesSeikanRowMatchStruct(*Struct, TEXT("ModelRadiusM"), true));
	});

	It("classifies every Control field", [this]()
	{
		CheckSeikanShipFields(*this, FFlightControlParams::StaticStruct(), SeikanTuningLayout::ControlStructMember,
			GSeikanTuningLayoutControlRows, UE_ARRAY_COUNT(GSeikanTuningLayoutControlRows), false);
	});

	It("classifies every Body field", [this]()
	{
		CheckSeikanShipFields(*this, FFlightBodyParams::StaticStruct(), SeikanTuningLayout::BodyStructMember,
			GSeikanTuningLayoutBodyRows, UE_ARRAY_COUNT(GSeikanTuningLayoutBodyRows), false);
	});

	It("classifies the Speed Effects and unknown categories", [this]()
	{
		UStruct* TestStruct = FSeikanTuningLayoutTestParams::StaticStruct();
		const auto Check = [this, TestStruct](const TCHAR* FieldName, FName StructMember, const TCHAR* ExpectedGroup, const TCHAR* ExpectedSubgroup)
		{
			const FProperty* Property = TestStruct->FindPropertyByName(FName(FieldName));
			if (Property == nullptr)
			{
				AddError(FString::Printf(TEXT("FSeikanTuningLayoutTestParams.%s is missing"), FieldName));
				return;
			}

			const FSeikanTuningSlot Slot = SeikanTuningLayout::ClassifyShipField(*Property, StructMember);
			TestEqualSensitive(*FString::Printf(TEXT("%s group"), FieldName),
				Slot.Group.ToString(), FString(ExpectedGroup));
			TestEqualSensitive(*FString::Printf(TEXT("%s subgroup"), FieldName),
				DescribeSeikanSlotSubgroup(Slot), FString(ExpectedSubgroup));
		};

		Check(TEXT("TrailWidthM"), NAME_None, TEXT("Effects"), TEXT("Trail"));
		Check(TEXT("DustWidthM"), NAME_None, TEXT("Effects"), TEXT("SpeedLines"));
		Check(TEXT("SparkleValue"), NAME_None, TEXT("Effects"), TEXT("Other"));
		Check(TEXT("UnlistedValue"), NAME_None, TEXT("Size"), TEXT("Other"));
		Check(TEXT("UnlistedValue"), SeikanTuningLayout::ControlStructMember, TEXT("FlightAndCamera"), TEXT("Other"));
		Check(TEXT("UnlistedValue"), SeikanTuningLayout::BodyStructMember, TEXT("SeikanBody"), TEXT("Other"));
	});

	It("classifies every score field into a named group", [this]()
	{
		CheckSeikanScoreFields(*this, GSeikanTuningLayoutScoreRows, UE_ARRAY_COUNT(GSeikanTuningLayoutScoreRows));
	});

	It("keeps the Size category when a field's original Category is Size", [this]()
	{
		USeikanTuningLayoutSizeCollisionTuning* Tuning =
			NewObject<USeikanTuningLayoutSizeCollisionTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the collision test tuning"), Tuning))
		{
			return;
		}

		FSeikanGeneratedRows Rows;
		if (!BuildSeikanGeneratedRows(*this, Tuning, USeikanShipTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSeikanShipTuningCustomization::MakeInstance), Rows))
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

	It("keeps the Combo category when a field's original Category is Combo", [this]()
	{
		USeikanTuningLayoutScoreCollisionTuning* Tuning =
			NewObject<USeikanTuningLayoutScoreCollisionTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the score collision test tuning"), Tuning))
		{
			return;
		}

		FSeikanGeneratedRows Rows;
		if (!BuildSeikanGeneratedRows(*this, Tuning, USeikanScoreTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSeikanScoreTuningCustomization::MakeInstance), Rows))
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
			TEXT("Score tuning layout: no handle for USeikanScoreTuning.Score; the score rows are missing."),
			EAutomationExpectedErrorFlags::Contains, 1);

		USeikanTuningLayoutNoScoreTuning* Tuning =
			NewObject<USeikanTuningLayoutNoScoreTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the missing-Score test tuning"), Tuning))
		{
			return;
		}

		FSeikanGeneratedRows Rows;
		// A missing layout is the defect: the assertions below then fail with the expected counts.
		BuildSeikanGeneratedRows(*this, Tuning, USeikanTuningLayoutNoScoreTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSeikanScoreTuningCustomization::MakeInstance), Rows);

		TestTrue(TEXT("the default category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("TestDefault"))));
		TestEqual(TEXT("the default field is generated exactly once"), Rows.Count(FName(TEXT("DefaultValue"))), 1);
		for (const FName& Group : SeikanTuningLayout::GetScoreGroups())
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

		USeikanTuningLayoutNoStructsTuning* Tuning =
			NewObject<USeikanTuningLayoutNoStructsTuning>(GetTransientPackage());
		if (!TestNotNull(TEXT("the missing-structs test tuning"), Tuning))
		{
			return;
		}

		FSeikanGeneratedRows Rows;
		// A missing layout is the defect: the assertions below then fail with the expected counts.
		BuildSeikanGeneratedRows(*this, Tuning, USeikanTuningLayoutNoStructsTuning::StaticClass(),
			FOnGetDetailCustomizationInstance::CreateStatic(&FSeikanShipTuningCustomization::MakeInstance), Rows);

		TestTrue(TEXT("the default category is still generated"),
			Rows.CategoryNames.Contains(FName(TEXT("TestDefault"))));
		TestEqual(TEXT("the default field is generated exactly once"), Rows.Count(FName(TEXT("DefaultValue"))), 1);
		for (const FName& Category : SeikanTuningLayout::GetShipCategories())
		{
			TestFalse(*FString::Printf(TEXT("the %s category is not created"), *Category.ToString()),
				Rows.CategoryNames.Contains(Category));
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
