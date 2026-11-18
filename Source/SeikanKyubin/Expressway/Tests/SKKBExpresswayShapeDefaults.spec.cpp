#include "Misc/AutomationTest.h"

#include "Expressway/SKKBExpressway.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** One of the actor's shape numbers: the field's name and the value an unedited actor follows. */
	struct FExpresswayShapeDefault
	{
		const TCHAR* Path;
		double Value;
	};

	/**
	 * The five shape defaults. They are on the actor, not the tuning asset, because the shape belongs to each
	 * expressway (R20): the test map's actors and every other unedited actor keep exactly these numbers. This is the
	 * only place they are pinned.
	 */
	const FExpresswayShapeDefault GExpresswayShapeDefaults[] =
	{
		{ TEXT("GateRadiusM"), 30.0 },
		{ TEXT("GateFieldRadiusM"), 80.0 },
		{ TEXT("FunnelLengthM"), 0.0 },
		{ TEXT("TubeRadiusM"), 30.0 },
		{ TEXT("TubeFieldRadiusM"), 80.0 },
	};

#if WITH_EDITOR
	/** The category the actor's shape fields are in; the defaults table must cover exactly these fields. */
	const TCHAR* const GExpresswayShapeCategory = TEXT("Expressway|Shape");
#endif
}

BEGIN_DEFINE_SPEC(FExpresswayShapeDefaultsSpec, "SKKB.Expressway.ShapeDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FExpresswayShapeDefaultsSpec)

void FExpresswayShapeDefaultsSpec::Define()
{
	It("keeps every shape's C++ default the map's actors fall back to", [this]()
	{
		const ASKKBExpressway* ClassDefaults = GetDefault<ASKKBExpressway>();
		if (!TestNotNull(TEXT("ASKKBExpressway defaults"), ClassDefaults))
		{
			return;
		}

		for (const FExpresswayShapeDefault& Row : GExpresswayShapeDefaults)
		{
			const FFloatProperty* NumberProperty =
				FindFProperty<FFloatProperty>(ASKKBExpressway::StaticClass(), Row.Path);
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), Row.Path), NumberProperty))
			{
				continue;
			}
			const double Actual = NumberProperty->GetPropertyValue_InContainer(ClassDefaults);
			TestEqual(*FString::Printf(TEXT("%s (an unedited actor follows this value)"), Row.Path),
				Actual, Row.Value, 1.0e-5);
		}
	});

#if WITH_EDITOR
	It("has a default row for every shape field and no other", [this]()
	{
		// Metadata (the Category) exists only in the editor; the game target compiles this spec without it. The
		// shape is the actor's own, so a new field in Expressway|Shape without a row here would silently pin
		// nothing; a row outside the category would pin a number that is not the expressway's shape.
		TSet<FString> RowPaths;
		for (const FExpresswayShapeDefault& Row : GExpresswayShapeDefaults)
		{
			bool bAlreadyThere = false;
			RowPaths.Add(Row.Path, &bAlreadyThere);
			TestFalse(*FString::Printf(TEXT("%s has more than one row"), Row.Path), bAlreadyThere);
		}

		TSet<FString> FieldPaths;
		for (TFieldIterator<FFloatProperty> It(ASKKBExpressway::StaticClass(), EFieldIteratorFlags::ExcludeSuper);
			It; ++It)
		{
			if (It->GetMetaData(TEXT("Category")) != GExpresswayShapeCategory)
			{
				continue;
			}
			FieldPaths.Add(It->GetName());
			TestTrue(*FString::Printf(TEXT("%s has no default row: add it here"), *It->GetName()),
				RowPaths.Contains(It->GetName()));
		}
		for (const FString& RowPath : RowPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is not a shape field: remove its row"), *RowPath),
				FieldPaths.Contains(RowPath));
		}
	});
#endif // WITH_EDITOR
}

#endif // WITH_DEV_AUTOMATION_TESTS
