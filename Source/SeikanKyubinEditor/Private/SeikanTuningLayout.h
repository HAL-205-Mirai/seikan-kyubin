#pragma once

#include "CoreMinimal.h"

class FProperty;

/** Where one field's row goes in a tuning asset's details panel. */
struct FSeikanTuningSlot
{
	/** Top-level category internal name. */
	FName Group;

	/** Subgroup inside Group, or NAME_None for a row directly in the category. */
	FName Subgroup;
};

/**
 * The ship and score tuning assets' field-to-group rules.
 *
 * Every field a details view can show gets a slot, so a field a later change adds (the #40 camera and speed-effect
 * fields are the first) still shows up: on the ship an unknown Category lands in the Other subgroup of its struct's
 * group; on the score an unknown field lands in the final Other category. Classification is pure, so the layout test
 * pins it without building a details view.
 */
namespace SeikanTuningLayout
{
	/**
	 * Whether the details view makes a row for Property at all: editable (CPF_Edit), not deprecated, not hidden on an
	 * instance (CPF_DisableEditOnInstance, i.e. EditDefaultsOnly, which is hidden on the asset instance) and not an
	 * InlineEditConditionToggle (a checkbox that only drives another row's EditCondition). The layouts and their
	 * tripwires skip the rest: such a field is not one a designer can edit, and asking for its handle logs an error.
	 */
	bool IsDetailsRow(const FProperty& Property);

	/**
	 * Top-level category internal names. Body is SeikanBody, not Body: the plugin's struct property has the
	 * category Body, and HideCategory("Body") would hide a new category of that name too (S2).
	 */
	extern const FName SizeCategory;
	extern const FName FlightAndCameraCategory;
	extern const FName EffectsCategory;
	extern const FName SeikanBodyCategory;

	/** Subgroup for fields whose Category the layout does not know. */
	extern const FName OtherSubgroup;

	/** ClassifyShipField's StructMember: the field's declaring struct, or NAME_None for the ship's own fields. */
	extern const FName BodyStructMember;
	extern const FName ControlStructMember;

	/** The score groups, in display order. */
	extern const FName ScoreComboGroup;
	extern const FName ScoreSpeedIncomeGroup;
	extern const FName ScoreNearMissGroup;
	extern const FName ScoreSharpTurnGroup;
	extern const FName ScoreDriftGroup;
	extern const FName ScoreDeliveryGroup;
	extern const FName ScoreEnergyGroup;
	extern const FName ScoreOtherGroup;

	/** The ship layout's output categories, in display order. */
	TArrayView<const FName> GetShipCategories();

	/** The display order of Group's subgroups. OtherSubgroup is not in it; it always goes last. */
	TArrayView<const FName> GetShipSubgroups(FName Group);

	/** The score groups in display order, Other last. */
	TArrayView<const FName> GetScoreGroups();

	/**
	 * The slot of one ship tuning field. StructMember is NAME_None for a field the ship class declares itself, or
	 * BodyStructMember / ControlStructMember for a field of FFlightBodyParams / FFlightControlParams.
	 */
	FSeikanTuningSlot ClassifyShipField(const FProperty& Property, FName StructMember);

	/** The slot of one FSeikanScoreParams field. */
	FSeikanTuningSlot ClassifyScoreField(const FProperty& Property);

	/** Display titles, LOCTEXT in namespace SeikanTuningLayout so the editor text gather finds them. */
	FText GetShipCategoryTitle(FName Group);
	FText GetShipSubgroupTitle(FName Group, FName Subgroup);
	FText GetScoreCategoryTitle(FName Group);

	/**
	 * The tooltip the ship customization puts on Property's row, or an empty text when the row keeps the
	 * property's metadata tooltip. The customization and the localization test both read this, so the test
	 * checks the text the panel actually shows.
	 */
	FText GetShipFieldToolTipOverride(const FProperty* Property);
}
