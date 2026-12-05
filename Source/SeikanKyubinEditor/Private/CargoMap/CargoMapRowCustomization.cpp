#include "CargoMap/CargoMapRowCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "IDetailPropertyRow.h"
#include "PropertyHandle.h"

FCargoMapRowCustomization::FCargoMapRowCustomization(FName InArrayPropertyName, int32 InElementIndex)
	: ArrayPropertyName(InArrayPropertyName)
	, ElementIndex(InElementIndex)
{
}

void FCargoMapRowCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	const TSharedPtr<IPropertyHandleArray> Array = DetailBuilder.GetProperty(ArrayPropertyName)->AsArray();
	if (!Array.IsValid())
	{
		return;
	}
	const TSharedRef<IPropertyHandle> Element = Array->GetElement(ElementIndex);

	TArray<FName> ExistingCategories;
	DetailBuilder.GetCategoryNames(ExistingCategories);
	for (const FName& CategoryName : ExistingCategories)
	{
		DetailBuilder.HideCategory(CategoryName);
	}
	DetailBuilder.EditCategory(TEXT("Row")).AddProperty(Element).ShouldAutoExpand(true);
}
