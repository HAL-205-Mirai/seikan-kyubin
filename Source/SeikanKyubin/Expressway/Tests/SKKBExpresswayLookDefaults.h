#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/SKKBExpressway.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

/**
 * The look's start values: one row per ASKKBExpressway numeric, colour and bool field in the Expressway|Look category.
 * The rows pin the values here, once; the per-class defaults tests read their group back through TestGroup, and
 * SKKBExpresswayLookDefaults checks that the rows cover exactly the category's fields. A new look number without a
 * row therefore fails a test rather than silently losing its default pin.
 */
namespace SKKBExpresswayLookDefaults
{
	/** Which defaults test reads a row: the warp gate, the tunnel material, the camera layer or the gravity range. */
	enum class EGroup : uint8
	{
		WarpGate,
		Tunnel,
		CameraLayer,
		GravityRange,
	};

	/** One float look number: its field name, its C++ default and the test that reads it. */
	struct FFloatRow
	{
		const TCHAR* Path;
		double Value;
		EGroup Group;
	};

	/** One colour look number: its field name, its C++ default and the test that reads it. */
	struct FColorRow
	{
		const TCHAR* Path;
		FLinearColor Value;
		EGroup Group;
	};

	/** One bool look switch: its field name, its C++ default and the test that reads it. */
	struct FBoolRow
	{
		const TCHAR* Path;
		bool Value;
		EGroup Group;
	};

	/** The float look numbers. */
	inline const FFloatRow FloatRows[] =
	{
		// The warp gate: its dishes' tilt and the two glow slots' numbers. The spin is read every frame.
		{ TEXT("WarpGateMeshOpeningRadiusCm"), 368.0, EGroup::WarpGate },
		{ TEXT("WarpGateDishSpinDegS"), 20.0, EGroup::WarpGate },
		{ TEXT("WarpGateDishTiltDeg"), 25.0, EGroup::WarpGate },
		{ TEXT("WarpGateEnergyIntensity"), 2.0, EGroup::WarpGate },
		{ TEXT("WarpGateLampIntensity"), 1.6, EGroup::WarpGate },
		{ TEXT("WarpGatePulseAmount"), 0.25, EGroup::WarpGate },
		{ TEXT("WarpGatePulseHz"), 0.5, EGroup::WarpGate },
		// The tunnel wall's placement numbers.
		{ TEXT("TunnelOpacity"), 0.3, EGroup::Tunnel },
		{ TEXT("TunnelGlow"), 1.5, EGroup::Tunnel },
		{ TEXT("TunnelStreakDensity"), 0.25, EGroup::Tunnel },
		{ TEXT("TunnelSparkleDensity"), 1.0, EGroup::Tunnel },
		// The funnel flare's shape: the exponent the tunnel mesh and the camera layer draw with.
		{ TEXT("TunnelFunnelFlare"), 3.0, EGroup::Tunnel },
		// The camera layer's per-frame numbers.
		{ TEXT("TunnelGateFadeM"), 80.0, EGroup::CameraLayer },
		{ TEXT("TunnelWallFadeM"), 10.0, EGroup::CameraLayer },
		{ TEXT("TunnelStreaksPerSecond"), 600.0, EGroup::CameraLayer },
		{ TEXT("TunnelVignette"), 0.9, EGroup::CameraLayer },
		{ TEXT("TunnelFringe"), 2.0, EGroup::CameraLayer },
	};

	/** The colour look numbers. */
	inline const FColorRow ColorRows[] =
	{
		{ TEXT("WarpGateEnergyColor"), FLinearColor(0.0685f, 0.6584f, 0.6584f, 1.0f), EGroup::WarpGate },
		{ TEXT("WarpGateLampColor"), FLinearColor(1.0f, 0.4793f, 0.0685f, 1.0f), EGroup::WarpGate },
		{ TEXT("TunnelColorA"), FLinearColor(0.10f, 0.55f, 1.0f, 1.0f), EGroup::Tunnel },
		{ TEXT("TunnelColorB"), FLinearColor(1.0f, 0.40f, 0.55f, 1.0f), EGroup::Tunnel },
	};

	/** The bool look switches. */
	inline const FBoolRow BoolRows[] =
	{
		{ TEXT("bShowGravityRange"), false, EGroup::GravityRange },
		{ TEXT("bShowGravityRangeInEditor"), true, EGroup::GravityRange },
	};

	/**
	 * Checks one group's rows against the class defaults: every row's field must exist, and its value must be the
	 * default an unedited expressway follows. The four per-class defaults tests call this, so the values live only in
	 * the tables above.
	 */
	inline void TestGroup(FAutomationTestBase& Test, const ASKKBExpressway* ClassDefaults, const EGroup Group)
	{
		if (!ClassDefaults)
		{
			return;
		}
		for (const FFloatRow& Row : FloatRows)
		{
			if (Row.Group != Group)
			{
				continue;
			}
			const FFloatProperty* Property = FindFProperty<FFloatProperty>(ASKKBExpressway::StaticClass(), Row.Path);
			if (!Test.TestNotNull(*FString::Printf(TEXT("%s exists"), Row.Path), Property))
			{
				continue;
			}
			Test.TestEqual(*FString::Printf(TEXT("%s default"), Row.Path),
				static_cast<double>(Property->GetPropertyValue_InContainer(ClassDefaults)), Row.Value, 1.0e-6);
		}
		for (const FColorRow& Row : ColorRows)
		{
			if (Row.Group != Group)
			{
				continue;
			}
			const FStructProperty* Property = FindFProperty<FStructProperty>(ASKKBExpressway::StaticClass(), Row.Path);
			if (!Test.TestNotNull(*FString::Printf(TEXT("%s exists"), Row.Path), Property)
				|| !Test.TestTrue(*FString::Printf(TEXT("%s is a colour"), Row.Path),
					Property->Struct == TBaseStructure<FLinearColor>::Get()))
			{
				continue;
			}
			const FLinearColor& Actual = *Property->ContainerPtrToValuePtr<FLinearColor>(ClassDefaults);
			Test.TestEqual(*FString::Printf(TEXT("%s R"), Row.Path), Actual.R, Row.Value.R, 1.0e-6f);
			Test.TestEqual(*FString::Printf(TEXT("%s G"), Row.Path), Actual.G, Row.Value.G, 1.0e-6f);
			Test.TestEqual(*FString::Printf(TEXT("%s B"), Row.Path), Actual.B, Row.Value.B, 1.0e-6f);
			Test.TestEqual(*FString::Printf(TEXT("%s A"), Row.Path), Actual.A, Row.Value.A, 1.0e-6f);
		}
		for (const FBoolRow& Row : BoolRows)
		{
			if (Row.Group != Group)
			{
				continue;
			}
			const FBoolProperty* Property = FindFProperty<FBoolProperty>(ASKKBExpressway::StaticClass(), Row.Path);
			if (!Test.TestNotNull(*FString::Printf(TEXT("%s exists"), Row.Path), Property))
			{
				continue;
			}
			Test.TestEqual(*FString::Printf(TEXT("%s default"), Row.Path),
				Property->GetPropertyValue_InContainer(ClassDefaults), Row.Value);
		}
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
