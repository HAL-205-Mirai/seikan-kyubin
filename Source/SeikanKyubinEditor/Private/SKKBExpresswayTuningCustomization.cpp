#include "SKKBExpresswayTuningCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "PropertyHandle.h"
#include "SeikanKyubinEditor.h"
#include "SKKBTuningLayout.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Adds one expressway tuning row to its category through the field's real handle, so its path stays the name. */
	void AddSKKBExpresswayFieldRow(IDetailCategoryBuilder& Category, const TSharedPtr<IPropertyHandle>& Handle)
	{
		Category.AddProperty(Handle);
	}
}

TSharedRef<IDetailCustomization> FSKKBExpresswayTuningCustomization::MakeInstance()
{
	return MakeShared<FSKKBExpresswayTuningCustomization>();
}

void FSKKBExpresswayTuningCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	// The fields are read from the object's own class, so a subclass's fields show too (the ship layout does the same).
	UClass* TuningClass = USKKBExpresswayTuning::StaticClass();
	TArray<TWeakObjectPtr<UObject>> ObjectsBeingCustomized;
	DetailBuilder.GetObjectsBeingCustomized(ObjectsBeingCustomized);
	for (const TWeakObjectPtr<UObject>& Object : ObjectsBeingCustomized)
	{
		if (Object.IsValid() && Object->IsA<USKKBExpresswayTuning>())
		{
			TuningClass = Object->GetClass();
			break;
		}
	}

	// Every row is re-added below through a real handle, so hide the default categories. Never hide an output
	// category name: a field whose Category is Shape (and so on) must not hide the rebuilt category with it. A
	// field the layout does not re-add (an unknown Category) keeps its default row, visible once.
	const TArrayView<const FName> OutputCategories = SKKBTuningLayout::GetExpresswayCategories();
	TArray<FName> ExistingCategories;
	DetailBuilder.GetCategoryNames(ExistingCategories);
	for (const FName& CategoryName : ExistingCategories)
	{
		if (!OutputCategories.Contains(CategoryName))
		{
			DetailBuilder.HideCategory(CategoryName);
		}
	}

	// The categories are created in display order at one priority: the details view keeps categories of the same
	// priority in the order they were added (DetailLayoutBuilderImpl.cpp), and explicit SortCategories overrides
	// dropped a category in UE 5.7 (S2).
	TMap<FName, IDetailCategoryBuilder*> CategoriesByGroup;
	for (const FName& Group : OutputCategories)
	{
		IDetailCategoryBuilder& Category = DetailBuilder.EditCategory(
			Group, SKKBTuningLayout::GetExpresswayCategoryTitle(Group), ECategoryPriority::Default);
		CategoriesByGroup.Add(Group, &Category);
	}

	for (TFieldIterator<FProperty> PropertyIt(TuningClass); PropertyIt; ++PropertyIt)
	{
		// The engine's own class fields (the asset's and UObject's) are not tunables.
		UStruct* const OwnerStruct = PropertyIt->GetOwnerStruct();
		if (!OwnerStruct->IsChildOf(USKKBExpresswayTuning::StaticClass()))
		{
			continue;
		}
		// A field the details view makes no row for has no handle to add; it is not one a designer can edit.
		if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
		{
			continue;
		}

		// A field whose Category the layout has not learned yet stays in the default layout.
		const FName Group(PropertyIt->GetMetaData(TEXT("Category")));
		IDetailCategoryBuilder* const* Category = CategoriesByGroup.Find(Group);
		if (Category == nullptr)
		{
			continue;
		}

		// Ask through the declaring struct: the property map is keyed by it, and the customised class may be a
		// subclass (S2's finding for the ship's Control/Body applies to every inherited property).
		const TSharedRef<IPropertyHandle> Handle = DetailBuilder.GetProperty(PropertyIt->GetFName(), OwnerStruct);
		if (!Handle->IsValidHandle())
		{
			UE_LOG(LogSeikanKyubinEditor, Error,
				TEXT("Expressway tuning layout: %s.%s has no property handle; its row is missing."),
				*OwnerStruct->GetName(), *PropertyIt->GetName());
			continue;
		}
		AddSKKBExpresswayFieldRow(**Category, Handle);
	}
}
