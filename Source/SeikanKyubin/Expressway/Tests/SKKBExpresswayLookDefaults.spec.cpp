#include "Misc/AutomationTest.h"

#include "Expressway/SKKBExpressway.h"
#include "Expressway/Tests/SKKBExpresswayLookDefaults.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
#if WITH_EDITOR
	/** The category the look defaults must cover exactly; field metadata exists only in the editor. */
	const TCHAR* const GExpresswayLookCategory = TEXT("Expressway|Look");

	/** True when the property is a look number, colour or switch the defaults table must carry a row for. */
	bool IsLookDefaultField(const FProperty* Property)
	{
		if (Property->IsA<FNumericProperty>() || Property->IsA<FBoolProperty>())
		{
			return true;
		}
		const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
		return StructProperty && StructProperty->Struct == TBaseStructure<FLinearColor>::Get();
	}
#endif // WITH_EDITOR
}

BEGIN_DEFINE_SPEC(FExpresswayLookDefaultsSpec, "SKKB.Expressway.LookDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FExpresswayLookDefaultsSpec)

void FExpresswayLookDefaultsSpec::Define()
{
#if WITH_EDITOR
	It("has a default row for every look field and no other", [this]()
	{
		// The look's numbers, colours and switches are pinned in SKKBExpresswayLookDefaults.h and read back by the
		// per-class defaults tests (the warp gate, the tunnel, the camera layer and the gravity range). A new look field
		// without a row would silently pin nothing; a row outside the category would pin a number that is not look.
		TSet<FString> RowPaths;
		const auto AddRow = [this, &RowPaths](const TCHAR* Path)
		{
			bool bAlreadyThere = false;
			RowPaths.Add(Path, &bAlreadyThere);
			TestFalse(*FString::Printf(TEXT("%s has more than one row"), Path), bAlreadyThere);
		};
		for (const SKKBExpresswayLookDefaults::FFloatRow& Row : SKKBExpresswayLookDefaults::FloatRows)
		{
			AddRow(Row.Path);
		}
		for (const SKKBExpresswayLookDefaults::FColorRow& Row : SKKBExpresswayLookDefaults::ColorRows)
		{
			AddRow(Row.Path);
		}
		for (const SKKBExpresswayLookDefaults::FBoolRow& Row : SKKBExpresswayLookDefaults::BoolRows)
		{
			AddRow(Row.Path);
		}

		TSet<FString> FieldPaths;
		for (TFieldIterator<FProperty> It(ASKKBExpressway::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			if (It->GetMetaData(TEXT("Category")) != GExpresswayLookCategory || !IsLookDefaultField(*It))
			{
				continue;
			}
			FieldPaths.Add(It->GetName());
			TestTrue(*FString::Printf(TEXT("%s has no default row: add it here"), *It->GetName()),
				RowPaths.Contains(It->GetName()));
		}
		for (const FString& RowPath : RowPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is not a look field: remove its row"), *RowPath),
				FieldPaths.Contains(RowPath));
		}
	});
#endif // WITH_EDITOR
}

#endif // WITH_DEV_AUTOMATION_TESTS
