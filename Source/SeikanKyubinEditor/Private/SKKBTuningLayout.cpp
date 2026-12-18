#include "SKKBTuningLayout.h"

#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "SKKBTuningLayout"

namespace SKKBTuningLayout
{
	const FName SizeCategory(TEXT("Size"));
	const FName FlightAndCameraCategory(TEXT("FlightAndCamera"));
	const FName EffectsCategory(TEXT("Effects"));
	const FName ModelMotionCategory(TEXT("ModelMotion"));
	const FName SKKBBodyCategory(TEXT("SKKBBody"));

	const FName OtherSubgroup(TEXT("Other"));

	const FName BodyStructMember(TEXT("Body"));
	const FName ControlStructMember(TEXT("Control"));

	const FName ScoreComboGroup(TEXT("Combo"));
	const FName ScoreSpeedIncomeGroup(TEXT("SpeedIncome"));
	const FName ScoreNearMissGroup(TEXT("NearMiss"));
	const FName ScoreSharpTurnGroup(TEXT("SharpTurn"));
	const FName ScoreDriftGroup(TEXT("Drift"));
	const FName ScoreDeliveryGroup(TEXT("Delivery"));
	const FName ScoreEnergyGroup(TEXT("Energy"));
	const FName ScoreOtherGroup(TEXT("Other"));

	// The expressway tuning's UPROPERTY categories. The layout shows them in this order rather than the header's.
	// There is no Shape category: the shape lives on each ASKKBExpressway actor.
	const FName ExpresswayFlowCategory(TEXT("Flow"));
	const FName ExpresswayExitCategory(TEXT("Exit"));
	const FName ExpresswayPullCategory(TEXT("Pull"));

	// Subgroup names. Internal names; the titles below are what the panel shows.
	const FName SpeedSubgroup(TEXT("Speed"));
	const FName TurningSubgroup(TEXT("Turning"));
	const FName DriftSubgroup(TEXT("Drift"));
	const FName VisualTiltSubgroup(TEXT("VisualTilt"));
	const FName CameraSubgroup(TEXT("Camera"));
	const FName FrameSubgroup(TEXT("Frame"));
	const FName InputSubgroup(TEXT("Input"));
	const FName CameraProbeSubgroup(TEXT("CameraProbe"));
	const FName ContactSubgroup(TEXT("Contact"));
	const FName PlanetCollisionSubgroup(TEXT("PlanetCollision"));
	const FName TrailSubgroup(TEXT("Trail"));
	const FName SpeedLinesSubgroup(TEXT("SpeedLines"));
	const FName GlowSubgroup(TEXT("Glow"));
	const FName ExhaustSubgroup(TEXT("Exhaust"));
	const FName DriftBoostSubgroup(TEXT("DriftBoost"));
	const FName DriftChargeSubgroup(TEXT("DriftCharge"));
	const FName WingSwingSubgroup(TEXT("WingSwing"));
	const FName RadarSubgroup(TEXT("Radar"));

	const TCHAR* const PlanetCollisionFieldCategory = TEXT("Ship|Planet Collision");
	const TCHAR* const SpeedEffectsCategory = TEXT("Ship|Speed Effects");
	const TCHAR* const ModelMotionFieldCategory = TEXT("Ship|Model Motion");
	const TCHAR* const GlowFieldCategory = TEXT("Ship|Glow");
	const TCHAR* const ExhaustFieldCategory = TEXT("Ship|Exhaust");
	const TCHAR* const DriftBoostFieldCategory = TEXT("Ship|DriftBoost");
	const TCHAR* const DriftChargeFieldCategory = TEXT("Ship|DriftCharge");
	const TCHAR* const ShipCategory = TEXT("Ship");

	bool IsDetailsRow(const FProperty& Property)
	{
		// PropertyEditorHelpers::ShouldBeVisible: an editable field, without InlineEditConditionToggle, and not
		// DisableEditOnInstance on an instance (the asset is an instance, not a CDO). A deprecated field has no row.
		if (!Property.HasAnyPropertyFlags(CPF_Edit) || Property.HasAnyPropertyFlags(CPF_Deprecated)
			|| Property.HasAnyPropertyFlags(CPF_DisableEditOnInstance))
		{
			return false;
		}
		return !Property.HasMetaData(TEXT("InlineEditConditionToggle"));
	}

	FSKKBTuningSlot ClassifyShipField(const FProperty& Property, FName StructMember)
	{
		const FString Category = Property.GetMetaData(TEXT("Category"));

		if (StructMember == ControlStructMember)
		{
			FName Subgroup = OtherSubgroup;
			if (Category == TEXT("Speed"))
			{
				Subgroup = SpeedSubgroup;
			}
			else if (Category == TEXT("Turn"))
			{
				Subgroup = TurningSubgroup;
			}
			else if (Category == TEXT("Drift"))
			{
				Subgroup = DriftSubgroup;
			}
			else if (Category == TEXT("Model"))
			{
				Subgroup = VisualTiltSubgroup;
			}
			else if (Category == TEXT("Camera"))
			{
				Subgroup = CameraSubgroup;
			}
			return { FlightAndCameraCategory, Subgroup };
		}

		if (StructMember == BodyStructMember)
		{
			FName Subgroup = OtherSubgroup;
			if (Category == TEXT("Frame"))
			{
				Subgroup = FrameSubgroup;
			}
			else if (Category == TEXT("Input"))
			{
				Subgroup = InputSubgroup;
			}
			else if (Category == TEXT("Camera"))
			{
				Subgroup = CameraProbeSubgroup;
			}
			else if (Category == TEXT("Contact"))
			{
				Subgroup = ContactSubgroup;
			}
			return { SKKBBodyCategory, Subgroup };
		}

		// The ship class's own fields.
		if (Category == PlanetCollisionFieldCategory)
		{
			return { SKKBBodyCategory, PlanetCollisionSubgroup };
		}
		if (Category == SpeedEffectsCategory)
		{
			const FString PropertyName = Property.GetFName().ToString();
			FName Subgroup = OtherSubgroup;
			if (PropertyName.StartsWith(TEXT("Trail")))
			{
				Subgroup = TrailSubgroup;
			}
			else if (PropertyName.StartsWith(TEXT("Dust")))
			{
				Subgroup = SpeedLinesSubgroup;
			}
			return { EffectsCategory, Subgroup };
		}
		if (Category == ModelMotionFieldCategory)
		{
			const FString PropertyName = Property.GetFName().ToString();
			FName Subgroup = OtherSubgroup;
			if (PropertyName.StartsWith(TEXT("WingSwing")))
			{
				Subgroup = WingSwingSubgroup;
			}
			else if (PropertyName.StartsWith(TEXT("Dish")))
			{
				Subgroup = RadarSubgroup;
			}
			return { ModelMotionCategory, Subgroup };
		}
		if (Category == GlowFieldCategory)
		{
			return { EffectsCategory, GlowSubgroup };
		}
		if (Category == ExhaustFieldCategory)
		{
			return { EffectsCategory, ExhaustSubgroup };
		}
		if (Category == DriftBoostFieldCategory)
		{
			return { EffectsCategory, DriftBoostSubgroup };
		}
		if (Category == DriftChargeFieldCategory)
		{
			return { EffectsCategory, DriftChargeSubgroup };
		}
		if (Category == ShipCategory)
		{
			return { SizeCategory, NAME_None };
		}

		// A category the layout has not learned yet: the field still shows, in Other.
		return { SizeCategory, OtherSubgroup };
	}

	FSKKBTuningSlot ClassifyScoreField(const FProperty& Property)
	{
		const FString Name = Property.GetFName().ToString();

		// Combo's fields are not a name prefix like the rest, so list them.
		if (Name == TEXT("ComboWindowSeconds") || Name == TEXT("MultMax")
			|| Name == TEXT("InterruptPayoutRatio") || Name == TEXT("PlanetContactRearmSeconds"))
		{
			return { ScoreComboGroup, NAME_None };
		}
		if (Name.StartsWith(TEXT("Rate")) || Name.StartsWith(TEXT("Speed")))
		{
			return { ScoreSpeedIncomeGroup, NAME_None };
		}
		if (Name.StartsWith(TEXT("NearMiss")))
		{
			return { ScoreNearMissGroup, NAME_None };
		}
		if (Name.StartsWith(TEXT("SharpTurn")))
		{
			return { ScoreSharpTurnGroup, NAME_None };
		}
		if (Name == TEXT("Drift"))
		{
			return { ScoreDriftGroup, NAME_None };
		}
		if (Name.StartsWith(TEXT("Delivery")) || Name == TEXT("GateDeliveryScoreScale"))
		{
			return { ScoreDeliveryGroup, NAME_None };
		}
		if (Name == TEXT("EnergyMax") || Name == TEXT("AfterburnerEnergyCost"))
		{
			return { ScoreEnergyGroup, NAME_None };
		}

		// A field the layout has not learned yet: the field still shows, in Other.
		return { ScoreOtherGroup, NAME_None };
	}

	TArrayView<const FName> GetShipCategories()
	{
		static const FName ShipCategories[] = {
			SizeCategory, FlightAndCameraCategory, EffectsCategory, ModelMotionCategory, SKKBBodyCategory
		};
		return MakeArrayView(ShipCategories);
	}

	TArrayView<const FName> GetShipSubgroups(FName Group)
	{
		static const FName FlightSubgroups[] = {
			SpeedSubgroup, TurningSubgroup, DriftSubgroup, VisualTiltSubgroup, CameraSubgroup
		};
		static const FName BodySubgroups[] = {
			FrameSubgroup, InputSubgroup, CameraProbeSubgroup, ContactSubgroup, PlanetCollisionSubgroup
		};
		static const FName EffectsSubgroups[] = {
			TrailSubgroup, SpeedLinesSubgroup, GlowSubgroup, ExhaustSubgroup, DriftBoostSubgroup, DriftChargeSubgroup
		};
		static const FName ModelMotionSubgroups[] = {
			WingSwingSubgroup, RadarSubgroup
		};

		if (Group == FlightAndCameraCategory)
		{
			return MakeArrayView(FlightSubgroups);
		}
		if (Group == SKKBBodyCategory)
		{
			return MakeArrayView(BodySubgroups);
		}
		if (Group == EffectsCategory)
		{
			return MakeArrayView(EffectsSubgroups);
		}
		if (Group == ModelMotionCategory)
		{
			return MakeArrayView(ModelMotionSubgroups);
		}
		return TArrayView<const FName>();
	}

	TArrayView<const FName> GetScoreGroups()
	{
		static const FName ScoreGroups[] = {
			ScoreComboGroup, ScoreSpeedIncomeGroup, ScoreNearMissGroup, ScoreSharpTurnGroup,
			ScoreDriftGroup, ScoreDeliveryGroup, ScoreEnergyGroup, ScoreOtherGroup
		};
		return MakeArrayView(ScoreGroups);
	}

	TArrayView<const FName> GetExpresswayCategories()
	{
		static const FName ExpresswayCategories[] = {
			ExpresswayFlowCategory, ExpresswayExitCategory, ExpresswayPullCategory
		};
		return MakeArrayView(ExpresswayCategories);
	}

	FText GetShipCategoryTitle(FName Group)
	{
		if (Group == SizeCategory)
		{
			return LOCTEXT("Size", "Size");
		}
		if (Group == FlightAndCameraCategory)
		{
			return LOCTEXT("FlightAndCamera", "Flight and Camera");
		}
		if (Group == EffectsCategory)
		{
			return LOCTEXT("Effects", "Effects");
		}
		if (Group == ModelMotionCategory)
		{
			return LOCTEXT("ModelMotion", "Part Motion");
		}
		if (Group == SKKBBodyCategory)
		{
			return LOCTEXT("Body", "Body");
		}
		return FText::FromName(Group);
	}

	FText GetShipSubgroupTitle(FName Group, FName Subgroup)
	{
		if (Subgroup == OtherSubgroup)
		{
			return LOCTEXT("Other", "Other");
		}
		if (Group == FlightAndCameraCategory)
		{
			if (Subgroup == SpeedSubgroup)
			{
				return LOCTEXT("Speed", "Speed");
			}
			if (Subgroup == TurningSubgroup)
			{
				return LOCTEXT("Turning", "Turning");
			}
			if (Subgroup == DriftSubgroup)
			{
				return LOCTEXT("Drift", "Drift");
			}
			if (Subgroup == VisualTiltSubgroup)
			{
				return LOCTEXT("VisualTilt", "Visual Tilt");
			}
			if (Subgroup == CameraSubgroup)
			{
				return LOCTEXT("Camera", "Camera");
			}
		}
		if (Group == SKKBBodyCategory)
		{
			if (Subgroup == FrameSubgroup)
			{
				return LOCTEXT("Frame", "Frame");
			}
			if (Subgroup == InputSubgroup)
			{
				return LOCTEXT("Input", "Input");
			}
			if (Subgroup == CameraProbeSubgroup)
			{
				return LOCTEXT("CameraProbe", "Camera Probe");
			}
			if (Subgroup == ContactSubgroup)
			{
				return LOCTEXT("Contact", "Contact");
			}
			if (Subgroup == PlanetCollisionSubgroup)
			{
				return LOCTEXT("PlanetCollision", "Planet Collision");
			}
		}
		if (Group == EffectsCategory)
		{
			if (Subgroup == TrailSubgroup)
			{
				return LOCTEXT("Trail", "Trail");
			}
			if (Subgroup == SpeedLinesSubgroup)
			{
				return LOCTEXT("SpeedLines", "Speed Lines");
			}
			if (Subgroup == GlowSubgroup)
			{
				return LOCTEXT("Glow", "Glow");
			}
			if (Subgroup == ExhaustSubgroup)
			{
				return LOCTEXT("Exhaust", "Exhaust");
			}
			if (Subgroup == DriftBoostSubgroup)
			{
				return LOCTEXT("DriftBoost", "Drift Boost");
			}
			if (Subgroup == DriftChargeSubgroup)
			{
				return LOCTEXT("DriftCharge", "Drift Charge");
			}
		}
		if (Group == ModelMotionCategory)
		{
			if (Subgroup == WingSwingSubgroup)
			{
				return LOCTEXT("WingSwing", "Wings");
			}
			if (Subgroup == RadarSubgroup)
			{
				return LOCTEXT("Radar", "Radar");
			}
		}
		return FText::FromName(Subgroup);
	}

	FText GetScoreCategoryTitle(FName Group)
	{
		if (Group == ScoreComboGroup)
		{
			return LOCTEXT("Combo", "Combo");
		}
		if (Group == ScoreSpeedIncomeGroup)
		{
			return LOCTEXT("SpeedIncome", "Speed Income");
		}
		if (Group == ScoreNearMissGroup)
		{
			return LOCTEXT("NearMiss", "Near Miss");
		}
		if (Group == ScoreSharpTurnGroup)
		{
			return LOCTEXT("SharpTurn", "Sharp Turn");
		}
		if (Group == ScoreDriftGroup)
		{
			return LOCTEXT("ScoreDrift", "Drift");
		}
		if (Group == ScoreDeliveryGroup)
		{
			return LOCTEXT("Delivery", "Delivery");
		}
		if (Group == ScoreEnergyGroup)
		{
			return LOCTEXT("Energy", "Energy");
		}
		if (Group == ScoreOtherGroup)
		{
			return LOCTEXT("ScoreOther", "Other");
		}
		return FText::FromName(Group);
	}

	FText GetExpresswayCategoryTitle(FName Group)
	{
		if (Group == ExpresswayFlowCategory)
		{
			return LOCTEXT("ExpresswayFlow", "Flow");
		}
		if (Group == ExpresswayExitCategory)
		{
			return LOCTEXT("ExpresswayExit", "Exit");
		}
		if (Group == ExpresswayPullCategory)
		{
			return LOCTEXT("ExpresswayPull", "Pull");
		}
		return FText::FromName(Group);
	}

	FText GetShipFieldToolTipOverride(const FProperty* Property)
	{
		if (Property == nullptr)
		{
			return FText::GetEmpty();
		}

		const FName PropertyName = Property->GetFName();
		if (PropertyName == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance))
		{
			return LOCTEXT("GroundClearanceToolTip", "Follows Collision Radius: the collision sphere's centre is its radius above the hull's bottom.");
		}
		if (PropertyName == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Friction))
		{
			return LOCTEXT("FrictionToolTip", "Surface friction of the hull; applies when the ship next spawns.");
		}
		if (PropertyName == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, Restitution))
		{
			return LOCTEXT("RestitutionToolTip", "Bounciness of the hull's collisions, 0-1; applies when the ship next spawns.");
		}
		if (PropertyName == GET_MEMBER_NAME_CHECKED(FFlightControlParams, FreeLookYawLimit))
		{
			return LOCTEXT("FreeLookYawLimitToolTip", "Free look: how far the view may turn left or right from centre, deg. 180 = no limit; with both free look limits at 180 the view orbits freely, over the top too.");
		}
		if (PropertyName == GET_MEMBER_NAME_CHECKED(FFlightControlParams, FreeLookPitchLimit))
		{
			return LOCTEXT("FreeLookPitchLimitToolTip", "Free look: how far the view may tilt up or down from centre, deg. 180 = no limit; with both free look limits at 180 the view orbits freely, over the top too.");
		}
		if (PropertyName == GET_MEMBER_NAME_CHECKED(FFlightControlParams, bInvertFreeLookPitch))
		{
			return LOCTEXT("InvertFreeLookPitchToolTip", "Reverses the free-look pitch input: pushing forward looks up.");
		}
		return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE
