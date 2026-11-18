#include "Misc/AutomationTest.h"

#include "Curves/RichCurve.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** One number of the class defaults: the field's name and the value an unedited asset follows. */
	struct FExpresswayTunableNumberDefault
	{
		const TCHAR* Path;
		double Value;
	};

	/**
	 * Every tunable number's C++ default. A USKKBExpresswayTuning asset stores only the fields that differ from these, so
	 * changing one here changes every asset that leaves that field unedited. This is the only place they are pinned.
	 */
	const FExpresswayTunableNumberDefault GExpresswayTunableNumberDefaults[] =
	{
		// Shape: the gates, the funnel and the tube (spec 4.1).
		{ TEXT("GateRadiusM"), 30.0 },
		{ TEXT("GateFieldRadiusM"), 80.0 },
		{ TEXT("FunnelLengthM"), 0.0 },
		{ TEXT("TubeRadiusM"), 30.0 },
		{ TEXT("TubeFieldRadiusM"), 80.0 },
		// Pull (spec 4.5, 4.6).
		{ TEXT("MaxPullAccelMs2"), 60.0 },
		{ TEXT("MaxPullSpeedMs"), 30.0 },
		{ TEXT("CenteringTimeS"), 1.0 },
		{ TEXT("CenteringLeadS"), 0.3 },
		// Flow.
		{ TEXT("FlowAccelMs2"), 250.0 },
		{ TEXT("FlowTopSpeedMs"), 372.0 },
		{ TEXT("AlignAssist"), 0.5 },
		{ TEXT("AlignFullErrorDeg"), 10.0 },
		{ TEXT("StrafeSpeedMs"), 100.0 },
		{ TEXT("StrafeAccelMs2"), 120.0 },
		// Exit.
		{ TEXT("GateExitDecelMs2"), 531.0 },
		{ TEXT("SideExitFadeS"), 3.0 },
		{ TEXT("HitRecoveryHalfLifeS"), 0.3 },
	};
}

BEGIN_DEFINE_SPEC(FExpresswayTuningDefaultsSpec, "SKKB.Expressway.TuningDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FExpresswayTuningDefaultsSpec)

void FExpresswayTuningDefaultsSpec::Define()
{
	It("keeps every C++ default the designers' asset falls back to", [this]()
	{
		const USKKBExpresswayTuning* ClassDefaults = GetDefault<USKKBExpresswayTuning>();
		if (!TestNotNull(TEXT("USKKBExpresswayTuning defaults"), ClassDefaults))
		{
			return;
		}

		for (const FExpresswayTunableNumberDefault& Row : GExpresswayTunableNumberDefaults)
		{
			const FFloatProperty* NumberProperty =
				FindFProperty<FFloatProperty>(USKKBExpresswayTuning::StaticClass(), Row.Path);
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), Row.Path), NumberProperty))
			{
				continue;
			}
			const double Actual = NumberProperty->GetPropertyValue_InContainer(ClassDefaults);
			TestEqual(*FString::Printf(TEXT("%s (an unedited asset follows this value)"), Row.Path),
				Actual, Row.Value, 1.0e-5);
		}
	});

	It("has a default row for every tunable number and no other", [this]()
	{
		// Delta serialization makes every unedited field follow the C++ default, whatever its type: a new number
		// without a row here would silently pin nothing.
		TSet<FString> RowPaths;
		for (const FExpresswayTunableNumberDefault& Row : GExpresswayTunableNumberDefaults)
		{
			bool bAlreadyThere = false;
			RowPaths.Add(Row.Path, &bAlreadyThere);
			TestFalse(*FString::Printf(TEXT("%s has more than one row"), Row.Path), bAlreadyThere);
		}

		TSet<FString> FieldPaths;
		for (TFieldIterator<FFloatProperty> It(USKKBExpresswayTuning::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			FieldPaths.Add(It->GetName());
			TestTrue(*FString::Printf(TEXT("%s has no default row: add it here"), *It->GetName()),
				RowPaths.Contains(It->GetName()));
		}
		for (const FString& RowPath : RowPaths)
		{
			TestTrue(*FString::Printf(TEXT("%s is not a tunable number: remove its row"), *RowPath),
				FieldPaths.Contains(RowPath));
		}
	});

	It("draws the pull curve from (0, 0) through (0.5, 0.25) to (1, 1)", [this]()
	{
		const USKKBExpresswayTuning* ClassDefaults = GetDefault<USKKBExpresswayTuning>();
		if (!TestNotNull(TEXT("USKKBExpresswayTuning defaults"), ClassDefaults))
		{
			return;
		}
		const FRichCurve* PullCurve = ClassDefaults->GetPullCurve();
		if (!TestNotNull(TEXT("the pull curve"), PullCurve))
		{
			return;
		}

		const TArray<FRichCurveKey> Keys = PullCurve->GetCopyOfKeys();
		if (!TestEqual(TEXT("three keys"), Keys.Num(), 3))
		{
			return;
		}
		const float ExpectedTimes[] = { 0.f, 0.5f, 1.f };
		const float ExpectedValues[] = { 0.f, 0.25f, 1.f };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("key %d time"), Index), Keys[Index].Time, ExpectedTimes[Index], 1.0e-6f);
			TestEqual(*FString::Printf(TEXT("key %d value"), Index), Keys[Index].Value, ExpectedValues[Index], 1.0e-6f);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
