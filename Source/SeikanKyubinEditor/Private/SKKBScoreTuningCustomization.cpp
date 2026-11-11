#include "SKKBScoreTuningCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "PropertyHandle.h"
#include "Score/ScoreComboParams.h"
#include "Score/SKKBScoreTuning.h"
#include "SeikanKyubinEditor.h"
#include "SKKBTuningLayout.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Adds one Score.* child row to its group: the handle is the real nested one, so the path stays Score.X. */
	void AddSKKBScoreFieldRow(IDetailCategoryBuilder& Category, const TSharedPtr<IPropertyHandle>& Handle)
	{
		Category.AddProperty(Handle);
	}
}

TSharedRef<IDetailCustomization> FSKKBScoreTuningCustomization::MakeInstance()
{
	return MakeShared<FSKKBScoreTuningCustomization>();
}

void FSKKBScoreTuningCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	// Score is declared on USKKBScoreTuning, not on a subclass that is being customized: ask through the
	// declaring class (the same requirement S2 found for the ship's inherited structs). Fetch the handle first:
	// when it is invalid no row can be re-added, so the default (ungrouped) layout must stay rather than be hidden
	// into an empty panel.
	const TSharedRef<IPropertyHandle> ScoreHandle = DetailBuilder.GetProperty(
		GET_MEMBER_NAME_CHECKED(USKKBScoreTuning, Score), USKKBScoreTuning::StaticClass());
	if (!ScoreHandle->IsValidHandle())
	{
		UE_LOG(LogSeikanKyubinEditor, Error,
			TEXT("Score tuning layout: no handle for USKKBScoreTuning.Score; the score rows are missing."));
		return;
	}

	// Every row is re-added below through a real child handle, so hide the default categories. Never hide an
	// output group name: a future field whose original Category is Combo (and so on) would put that name in the
	// forced-hidden set and the rebuilt group with it would disappear. Adding a row marks the property hidden by
	// customization, so a colliding field the layout re-adds is not duplicated; one it does not re-add stays
	// visible once.
	const TArrayView<const FName> OutputGroups = SKKBTuningLayout::GetScoreGroups();
	TArray<FName> ExistingCategories;
	DetailBuilder.GetCategoryNames(ExistingCategories);
	for (const FName& CategoryName : ExistingCategories)
	{
		if (!OutputGroups.Contains(CategoryName))
		{
			DetailBuilder.HideCategory(CategoryName);
		}
	}

	// The groups are created in display order at one priority: the details view keeps categories of the same
	// priority in the order they were added (DetailLayoutBuilderImpl.cpp), and explicit SortCategories
	// overrides dropped a category in UE 5.7 (S2).
	TMap<FName, IDetailCategoryBuilder*> CategoriesByGroup;
	for (const FName& Group : SKKBTuningLayout::GetScoreGroups())
	{
		IDetailCategoryBuilder& Category = DetailBuilder.EditCategory(
			Group, SKKBTuningLayout::GetScoreCategoryTitle(Group), ECategoryPriority::Default);
		CategoriesByGroup.Add(Group, &Category);
	}

	for (TFieldIterator<FProperty> PropertyIt(FSKKBScoreParams::StaticStruct()); PropertyIt; ++PropertyIt)
	{
		// A property the details view makes no row for has no handle to add; it is not one a designer can edit.
		if (!SKKBTuningLayout::IsDetailsRow(**PropertyIt))
		{
			continue;
		}

		const FSKKBTuningSlot Slot = SKKBTuningLayout::ClassifyScoreField(**PropertyIt);
		IDetailCategoryBuilder* const* Category = CategoriesByGroup.Find(Slot.Group);
		if (Category == nullptr)
		{
			UE_LOG(LogSeikanKyubinEditor, Error,
				TEXT("Score tuning layout: %s was classified into the unknown group %s; its row is missing."),
				*PropertyIt->GetName(), *Slot.Group.ToString());
			continue;
		}

		TSharedPtr<IPropertyHandle> ChildHandle = ScoreHandle->GetChildHandle(PropertyIt->GetFName());
		if (!ChildHandle.IsValid() || !ChildHandle->IsValidHandle())
		{
			UE_LOG(LogSeikanKyubinEditor, Error,
				TEXT("Score tuning layout: Score.%s has no property handle; its row is missing."),
				*PropertyIt->GetName());
			continue;
		}
		AddSKKBScoreFieldRow(**Category, ChildHandle);
	}
}
