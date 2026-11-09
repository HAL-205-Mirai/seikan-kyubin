#include "SeikanShipTuningCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "FlightControlTuning.h"
#include "IDetailGroup.h"
#include "IDetailPropertyRow.h"
#include "PropertyHandle.h"
#include "SeikanKyubinEditor.h"
#include "SeikanTuningLayout.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "SeikanTuningLayout"

namespace
{
	/** The rows collected for one top-level category before the category is built. */
	struct FSeikanShipCategoryRows
	{
		TArray<TSharedPtr<IPropertyHandle>> DirectRows;
		TMap<FName, TArray<TSharedPtr<IPropertyHandle>>> SubgroupRows;
	};

	using FSeikanShipRowsByCategory = TMap<FName, FSeikanShipCategoryRows>;

	void AddSeikanShipField(FSeikanShipRowsByCategory& RowsByCategory, const FSeikanTuningSlot& Slot, const TSharedPtr<IPropertyHandle>& Handle)
	{
		FSeikanShipCategoryRows& Rows = RowsByCategory.FindOrAdd(Slot.Group);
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
	void CollectSeikanShipNestedFields(
		FSeikanShipRowsByCategory& RowsByCategory,
		const TSharedRef<IPropertyHandle>& StructHandle,
		UStruct* Struct,
		FName StructMember)
	{
		for (TFieldIterator<FProperty> PropertyIt(Struct); PropertyIt; ++PropertyIt)
		{
			// A property the details view makes no row for (not editable, hidden on an instance, an inline edit
			// condition) has no handle to add; it is not one a designer can edit.
			if (!SeikanTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSeikanTuningSlot Slot = SeikanTuningLayout::ClassifyShipField(**PropertyIt, StructMember);
			TSharedPtr<IPropertyHandle> ChildHandle = StructHandle->GetChildHandle(PropertyIt->GetFName());
			if (!ChildHandle.IsValid() || !ChildHandle->IsValidHandle())
			{
				UE_LOG(LogSeikanKyubinEditor, Error,
					TEXT("Ship tuning layout: %s.%s has no property handle; its row is missing."),
					*Struct->GetName(), *PropertyIt->GetName());
				continue;
			}
			AddSeikanShipField(RowsByCategory, Slot, ChildHandle);
		}
	}

	/** Collects the fields the ship class declares (ModelRadiusM and friends), including a subclass's. */
	void CollectSeikanShipOwnFields(
		FSeikanShipRowsByCategory& RowsByCategory,
		IDetailLayoutBuilder& DetailBuilder,
		UClass* ShipClass)
	{
		for (TFieldIterator<FProperty> PropertyIt(ShipClass); PropertyIt; ++PropertyIt)
		{
			// Control and Body are the plugin's structs; their fields come through their own handles. The
			// engine's own class fields are not tunables.
			UStruct* const OwnerStruct = PropertyIt->GetOwnerStruct();
			if (!OwnerStruct->IsChildOf(USeikanShipTuning::StaticClass()))
			{
				continue;
			}
			if (!SeikanTuningLayout::IsDetailsRow(**PropertyIt))
			{
				continue;
			}

			const FSeikanTuningSlot Slot = SeikanTuningLayout::ClassifyShipField(**PropertyIt, NAME_None);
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
			AddSeikanShipField(RowsByCategory, Slot, Handle);
		}
	}

	/** The descriptions the plugin leaves out, plus the derived field's own. */
	void ApplySeikanShipRowOverrides(IDetailPropertyRow& Row, const FProperty* Property)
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
		const FText ToolTipOverride = SeikanTuningLayout::GetShipFieldToolTipOverride(Property);
		if (!ToolTipOverride.IsEmpty())
		{
			Row.ToolTip(ToolTipOverride);
		}
	}

	/** Builds one category: direct rows, then the known subgroups in order, then Other last. */
	void AddSeikanShipRowsToCategory(
		IDetailCategoryBuilder& Category,
		FName Group,
		const FSeikanShipCategoryRows* Rows)
	{
		if (Rows == nullptr)
		{
			return;
		}

		for (const TSharedPtr<IPropertyHandle>& Handle : Rows->DirectRows)
		{
			ApplySeikanShipRowOverrides(Category.AddProperty(Handle), Handle->GetProperty());
		}

		for (const FName& Subgroup : SeikanTuningLayout::GetShipSubgroups(Group))
		{
			const TArray<TSharedPtr<IPropertyHandle>>* SubgroupRows = Rows->SubgroupRows.Find(Subgroup);
			if (SubgroupRows == nullptr)
			{
				continue;
			}

			const bool bStartExpanded = Group == SeikanTuningLayout::EffectsCategory
				|| (Group == SeikanTuningLayout::FlightAndCameraCategory && Subgroup == FName(TEXT("Speed")));
			IDetailGroup& DetailGroup = Category.AddGroup(
				Subgroup, SeikanTuningLayout::GetShipSubgroupTitle(Group, Subgroup), false, bStartExpanded);
			for (const TSharedPtr<IPropertyHandle>& Handle : *SubgroupRows)
			{
				ApplySeikanShipRowOverrides(DetailGroup.AddPropertyRow(Handle.ToSharedRef()), Handle->GetProperty());
			}
		}

		const TArray<TSharedPtr<IPropertyHandle>>* OtherRows = Rows->SubgroupRows.Find(SeikanTuningLayout::OtherSubgroup);
		if (OtherRows != nullptr)
		{
			IDetailGroup& OtherGroup = Category.AddGroup(
				SeikanTuningLayout::OtherSubgroup,
				SeikanTuningLayout::GetShipSubgroupTitle(Group, SeikanTuningLayout::OtherSubgroup),
				false,
				false);
			for (const TSharedPtr<IPropertyHandle>& Handle : *OtherRows)
			{
				ApplySeikanShipRowOverrides(OtherGroup.AddPropertyRow(Handle.ToSharedRef()), Handle->GetProperty());
			}
		}
	}
}

TSharedRef<IDetailCustomization> FSeikanShipTuningCustomization::MakeInstance()
{
	return MakeShared<FSeikanShipTuningCustomization>();
}

void FSeikanShipTuningCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	// Control and Body are declared on the plugin's UFlightControlTuning, not on USeikanShipTuning: the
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
	const TArrayView<const FName> OutputCategories = SeikanTuningLayout::GetShipCategories();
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
	UClass* ShipClass = USeikanShipTuning::StaticClass();
	TArray<TWeakObjectPtr<UObject>> ObjectsBeingCustomized;
	DetailBuilder.GetObjectsBeingCustomized(ObjectsBeingCustomized);
	for (const TWeakObjectPtr<UObject>& Object : ObjectsBeingCustomized)
	{
		if (Object.IsValid() && Object->IsA<USeikanShipTuning>())
		{
			ShipClass = Object->GetClass();
			break;
		}
	}

	FSeikanShipRowsByCategory RowsByCategory;
	CollectSeikanShipOwnFields(RowsByCategory, DetailBuilder, ShipClass);
	CollectSeikanShipNestedFields(
		RowsByCategory, ControlHandle, FFlightControlParams::StaticStruct(), SeikanTuningLayout::ControlStructMember);
	CollectSeikanShipNestedFields(
		RowsByCategory, BodyHandle, FFlightBodyParams::StaticStruct(), SeikanTuningLayout::BodyStructMember);

	// The priorities fix the required order Size, Flight and Camera, Effects, Body. ECategoryPriority is the
	// documented ordering mechanism; explicit SortCategories overrides dropped a category in UE 5.7 (S2).
	// Effects holds the ship's Trail* and Dust* fields (#40); were it empty, the details view would hide it.
	IDetailCategoryBuilder& SizeCategory = DetailBuilder.EditCategory(
		SeikanTuningLayout::SizeCategory,
		SeikanTuningLayout::GetShipCategoryTitle(SeikanTuningLayout::SizeCategory),
		ECategoryPriority::Important);
	IDetailCategoryBuilder& FlightCategory = DetailBuilder.EditCategory(
		SeikanTuningLayout::FlightAndCameraCategory,
		SeikanTuningLayout::GetShipCategoryTitle(SeikanTuningLayout::FlightAndCameraCategory),
		ECategoryPriority::TypeSpecific);
	IDetailCategoryBuilder& EffectsCategory = DetailBuilder.EditCategory(
		SeikanTuningLayout::EffectsCategory,
		SeikanTuningLayout::GetShipCategoryTitle(SeikanTuningLayout::EffectsCategory),
		ECategoryPriority::Default);
	IDetailCategoryBuilder& BodyCategory = DetailBuilder.EditCategory(
		SeikanTuningLayout::SeikanBodyCategory,
		SeikanTuningLayout::GetShipCategoryTitle(SeikanTuningLayout::SeikanBodyCategory),
		ECategoryPriority::Uncommon);

	AddSeikanShipRowsToCategory(
		SizeCategory, SeikanTuningLayout::SizeCategory, RowsByCategory.Find(SeikanTuningLayout::SizeCategory));
	AddSeikanShipRowsToCategory(
		FlightCategory, SeikanTuningLayout::FlightAndCameraCategory, RowsByCategory.Find(SeikanTuningLayout::FlightAndCameraCategory));
	AddSeikanShipRowsToCategory(
		EffectsCategory, SeikanTuningLayout::EffectsCategory, RowsByCategory.Find(SeikanTuningLayout::EffectsCategory));
	AddSeikanShipRowsToCategory(
		BodyCategory, SeikanTuningLayout::SeikanBodyCategory, RowsByCategory.Find(SeikanTuningLayout::SeikanBodyCategory));
}

#undef LOCTEXT_NAMESPACE
