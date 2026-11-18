#include "SKKBShipTuningCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightControlTuning.h"
#include "IDetailGroup.h"
#include "IDetailPropertyRow.h"
#include "PropertyHandle.h"
#include "SeikanKyubinEditor.h"
#include "SKKBTuningLayout.h"
#include "Ship/SKKBShipTuning.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "SKKBTuningLayout"

namespace
{
	/** The rows collected for one top-level category before the category is built. */
	struct FSKKBShipCategoryRows
	{
		TArray<TSharedPtr<IPropertyHandle>> DirectRows;
		TMap<FName, TArray<TSharedPtr<IPropertyHandle>>> SubgroupRows;
	};

	using FSKKBShipRowsByCategory = TMap<FName, FSKKBShipCategoryRows>;

	void AddSKKBShipField(FSKKBShipRowsByCategory& RowsByCategory, const FSKKBTuningSlot& Slot, const TSharedPtr<IPropertyHandle>& Handle)
	{
		FSKKBShipCategoryRows& Rows = RowsByCategory.FindOrAdd(Slot.Group);
		if (Slot.Subgroup == NAME_None)
		{
			Rows.DirectRows.Add(Handle);
		}
		else
		{
			Rows.SubgroupRows.FindOrAdd(Slot.Subgroup).Add(Handle);
		}
	}

	/** Collects every field of Struct through the struct's real handle: Body.* or Control.* stays the path. */
	void CollectSKKBShipNestedFields(
		FSKKBShipRowsByCategory& RowsByCategory,
		const TSharedRef<IPropertyHandle>& StructHandle,
		UStruct* Struct,
		FName StructMember)
	{
		for (TFieldIterator<FProperty> PropertyIt(Struct); PropertyIt; ++PropertyIt)
		{
			// A property the details view makes no row for (not editable, hidden on an instance, an inline edit
			// condition) has no handle to add; it is not one a designer can edit.
			if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSKKBTuningSlot Slot = SKKBTuningLayout::ClassifyShipField(**PropertyIt, StructMember);
			TSharedPtr<IPropertyHandle> ChildHandle = StructHandle->GetChildHandle(PropertyIt->GetFName());
			if (!ChildHandle.IsValid() || !ChildHandle->IsValidHandle())
			{
				UE_LOG(LogSeikanKyubinEditor, Error,
					TEXT("Ship tuning layout: %s.%s has no property handle; its row is missing."),
					*Struct->GetName(), *PropertyIt->GetName());
				continue;
			}
			AddSKKBShipField(RowsByCategory, Slot, ChildHandle);
		}
	}

	/** Collects the fields the ship class declares (ModelRadiusM and friends), including a subclass's. */
	void CollectSKKBShipOwnFields(
		FSKKBShipRowsByCategory& RowsByCategory,
		IDetailLayoutBuilder& DetailBuilder,
		UClass* ShipClass)
	{
		for (TFieldIterator<FProperty> PropertyIt(ShipClass); PropertyIt; ++PropertyIt)
		{
			// Control and Body are the plugin's structs; their fields come through their own handles. The
			// engine's own class fields are not tunables.
			UStruct* const OwnerStruct = PropertyIt->GetOwnerStruct();
			if (!OwnerStruct->IsChildOf(USKKBShipTuning::StaticClass()))
			{
				continue;
			}
			if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSKKBTuningSlot Slot = SKKBTuningLayout::ClassifyShipField(**PropertyIt, NAME_None);
			// Ask through the declaring struct: the property map is keyed by it, and the current customization
			// class may be a subclass (S2's finding for Control/Body applies to every inherited property).
			const TSharedRef<IPropertyHandle> Handle = DetailBuilder.GetProperty(PropertyIt->GetFName(), OwnerStruct);
			if (!Handle->IsValidHandle())
			{
				UE_LOG(LogSeikanKyubinEditor, Error,
					TEXT("Ship tuning layout: %s.%s has no property handle; its row is missing."),
					*OwnerStruct->GetName(), *PropertyIt->GetName());
				continue;
			}
			AddSKKBShipField(RowsByCategory, Slot, Handle);
		}
	}

	/** The descriptions the plugin leaves out, plus the derived field's own. */
	void ApplySKKBShipRowOverrides(IDetailPropertyRow& Row, const FProperty* Property)
	{
		if (Property == nullptr)
		{
			return;
		}

		if (Property->GetFName() == GET_MEMBER_NAME_CHECKED(FFlightBodyParams, GroundClearance))
		{
			Row.IsEnabled(TAttribute<bool>(false));
		}

		// The override lives in the layout so the localization test can read the same text the panel shows.
		const FText ToolTipOverride = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
		if (!ToolTipOverride.IsEmpty())
		{
			Row.ToolTip(ToolTipOverride);
		}
	}

	/** Builds one category: direct rows, then the known subgroups in order, then Other last. */
	void AddSKKBShipRowsToCategory(
		IDetailCategoryBuilder& Category,
		FName Group,
		const FSKKBShipCategoryRows* Rows)
	{
		if (Rows == nullptr)
		{
			return;
		}

		for (const TSharedPtr<IPropertyHandle>& Handle : Rows->DirectRows)
		{
			ApplySKKBShipRowOverrides(Category.AddProperty(Handle), Handle->GetProperty());
		}

		for (const FName& Subgroup : SKKBTuningLayout::GetShipSubgroups(Group))
		{
			const TArray<TSharedPtr<IPropertyHandle>>* SubgroupRows = Rows->SubgroupRows.Find(Subgroup);
			if (SubgroupRows == nullptr)
			{
				continue;
			}

			const bool bStartExpanded = Group == SKKBTuningLayout::EffectsCategory
				|| (Group == SKKBTuningLayout::FlightAndCameraCategory && Subgroup == FName(TEXT("Speed")));
			IDetailGroup& DetailGroup = Category.AddGroup(
				Subgroup, SKKBTuningLayout::GetShipSubgroupTitle(Group, Subgroup), false, bStartExpanded);
			for (const TSharedPtr<IPropertyHandle>& Handle : *SubgroupRows)
			{
				ApplySKKBShipRowOverrides(DetailGroup.AddPropertyRow(Handle.ToSharedRef()), Handle->GetProperty());
			}
		}

		const TArray<TSharedPtr<IPropertyHandle>>* OtherRows = Rows->SubgroupRows.Find(SKKBTuningLayout::OtherSubgroup);
		if (OtherRows != nullptr)
		{
			IDetailGroup& OtherGroup = Category.AddGroup(
				SKKBTuningLayout::OtherSubgroup,
				SKKBTuningLayout::GetShipSubgroupTitle(Group, SKKBTuningLayout::OtherSubgroup),
				false,
				false);
			for (const TSharedPtr<IPropertyHandle>& Handle : *OtherRows)
			{
				ApplySKKBShipRowOverrides(OtherGroup.AddPropertyRow(Handle.ToSharedRef()), Handle->GetProperty());
			}
		}
	}
}

TSharedRef<IDetailCustomization> FSKKBShipTuningCustomization::MakeInstance()
{
	return MakeShared<FSKKBShipTuningCustomization>();
}

void FSKKBShipTuningCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	// Control and Body are declared on the plugin's UFlightControlTuning, not on USKKBShipTuning: the
	// layout's property map is keyed by the declaring class, so ask for them through it. Without the class the
	// handle is invalid and every nested row silently disappears (S2). Fetch both handles first: while either is
	// invalid no row of that struct can be re-added, so the default (ungrouped) layout must stay rather than be
	// hidden into a panel with whole groups missing.
	const TSharedRef<IPropertyHandle> ControlHandle = DetailBuilder.GetProperty(
		GET_MEMBER_NAME_CHECKED(UFlightControlTuning, Control), UFlightControlTuning::StaticClass());
	const TSharedRef<IPropertyHandle> BodyHandle = DetailBuilder.GetProperty(
		GET_MEMBER_NAME_CHECKED(UFlightControlTuning, Body), UFlightControlTuning::StaticClass());

	const bool bControlHandleValid = ControlHandle->IsValidHandle();
	const bool bBodyHandleValid = BodyHandle->IsValidHandle();
	if (!bControlHandleValid)
	{
		UE_LOG(LogSeikanKyubinEditor, Error,
			TEXT("Ship tuning layout: no handle for UFlightControlTuning.Control; the Flight and Camera rows are missing."));
	}
	if (!bBodyHandleValid)
	{
		UE_LOG(LogSeikanKyubinEditor, Error,
			TEXT("Ship tuning layout: no handle for UFlightControlTuning.Body; the Body rows are missing."));
	}
	if (!bControlHandleValid || !bBodyHandleValid)
	{
		return;
	}

	// The plugin's ShowOnlyInnerProperties structs push their children into top-level categories of their own
	// (Speed, Turn, Drift, Model, Camera, Frame, Input, Contact) and the ship's three fields are in Ship. Every
	// row is re-added below, so hide whatever the default layout built. Never hide an output category name: a
	// future field whose original Category is Size (and so on) would put that name in the forced-hidden set and
	// the rebuilt category with it would disappear. Its default row is still suppressed because adding a row
	// marks the property hidden by customization; a field the layout does not re-add stays visible once.
	const TArrayView<const FName> OutputCategories = SKKBTuningLayout::GetShipCategories();
	TArray<FName> ExistingCategories;
	DetailBuilder.GetCategoryNames(ExistingCategories);
	for (const FName& CategoryName : ExistingCategories)
	{
		if (!OutputCategories.Contains(CategoryName))
		{
			DetailBuilder.HideCategory(CategoryName);
		}
	}

	// The fields the ship class declares are read from the object's own class, so a subclass's fields show too.
	UClass* ShipClass = USKKBShipTuning::StaticClass();
	TArray<TWeakObjectPtr<UObject>> ObjectsBeingCustomized;
	DetailBuilder.GetObjectsBeingCustomized(ObjectsBeingCustomized);
	for (const TWeakObjectPtr<UObject>& Object : ObjectsBeingCustomized)
	{
		if (Object.IsValid() && Object->IsA<USKKBShipTuning>())
		{
			ShipClass = Object->GetClass();
			break;
		}
	}

	FSKKBShipRowsByCategory RowsByCategory;
	CollectSKKBShipOwnFields(RowsByCategory, DetailBuilder, ShipClass);
	CollectSKKBShipNestedFields(
		RowsByCategory, ControlHandle, FFlightControlParams::StaticStruct(), SKKBTuningLayout::ControlStructMember);
	CollectSKKBShipNestedFields(
		RowsByCategory, BodyHandle, FFlightBodyParams::StaticStruct(), SKKBTuningLayout::BodyStructMember);

	// The priorities fix the required order Size, Flight and Camera, Effects, Model Motion, Body.
	// ECategoryPriority is the documented ordering mechanism; explicit SortCategories overrides dropped a
	// category in UE 5.7 (S2). Effects and Model Motion share Default and are created in that order, which the
	// details view keeps (same-priority categories follow the order they were added). Effects holds the ship's
	// Trail* and Dust* fields (#40) and the scout's Glow* fields (#51); Model Motion holds its WingSwing* and
	// Dish* fields; were either empty, the details view would hide it.
	IDetailCategoryBuilder& SizeCategory = DetailBuilder.EditCategory(
		SKKBTuningLayout::SizeCategory,
		SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::SizeCategory),
		ECategoryPriority::Important);
	IDetailCategoryBuilder& FlightCategory = DetailBuilder.EditCategory(
		SKKBTuningLayout::FlightAndCameraCategory,
		SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::FlightAndCameraCategory),
		ECategoryPriority::TypeSpecific);
	IDetailCategoryBuilder& EffectsCategory = DetailBuilder.EditCategory(
		SKKBTuningLayout::EffectsCategory,
		SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::EffectsCategory),
		ECategoryPriority::Default);
	IDetailCategoryBuilder& ModelMotionCategory = DetailBuilder.EditCategory(
		SKKBTuningLayout::ModelMotionCategory,
		SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::ModelMotionCategory),
		ECategoryPriority::Default);
	IDetailCategoryBuilder& BodyCategory = DetailBuilder.EditCategory(
		SKKBTuningLayout::SKKBBodyCategory,
		SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::SKKBBodyCategory),
		ECategoryPriority::Uncommon);

	AddSKKBShipRowsToCategory(
		SizeCategory, SKKBTuningLayout::SizeCategory, RowsByCategory.Find(SKKBTuningLayout::SizeCategory));
	AddSKKBShipRowsToCategory(
		FlightCategory, SKKBTuningLayout::FlightAndCameraCategory, RowsByCategory.Find(SKKBTuningLayout::FlightAndCameraCategory));
	AddSKKBShipRowsToCategory(
		EffectsCategory, SKKBTuningLayout::EffectsCategory, RowsByCategory.Find(SKKBTuningLayout::EffectsCategory));
	AddSKKBShipRowsToCategory(
		ModelMotionCategory, SKKBTuningLayout::ModelMotionCategory, RowsByCategory.Find(SKKBTuningLayout::ModelMotionCategory));
	AddSKKBShipRowsToCategory(
		BodyCategory, SKKBTuningLayout::SKKBBodyCategory, RowsByCategory.Find(SKKBTuningLayout::SKKBBodyCategory));
}

#undef LOCTEXT_NAMESPACE
