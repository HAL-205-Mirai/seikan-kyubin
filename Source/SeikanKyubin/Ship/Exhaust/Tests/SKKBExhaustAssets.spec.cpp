#if WITH_DEV_AUTOMATION_TESTS
#if WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Materials/Material.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialInterface.h"
#include "Ship/Exhaust/SKKBExhaustMaterialParams.h"

namespace
{
	/** The folder _tools\SeikanExhaustFx\ue\build_exhaust_materials.py writes the exhaust's assets to (Task 6). */
	const TCHAR* const GSKKBExhaustAssetsDirectory = TEXT("/Game/FX/Exhaust");

	/** One of the four exhaust materials and the settings the brief pins for it. */
	struct FSKKBExhaustAssetsSpecMaterial
	{
		const TCHAR* Name;
		EBlendMode BlendMode;
		bool bTwoSided;
		bool bResponsiveAA;
	};

	const FSKKBExhaustAssetsSpecMaterial GSKKBExhaustAssetsSpecMaterials[] =
	{
		{ TEXT("M_SKKBExhaustFlame"), BLEND_Translucent, false, true },
		{ TEXT("M_SKKBExhaustRootGlow"), BLEND_Translucent, false, false },
		{ TEXT("M_SKKBExhaustNozzleGlow"), BLEND_Additive, false, false },
		{ TEXT("M_SKKBExhaustSparkle"), BLEND_Translucent, true, true },
	};

	FString SKKBExhaustAssetsSpecPath(const TCHAR* Name)
	{
		return FString::Printf(TEXT("%s/%s.%s"), GSKKBExhaustAssetsDirectory, Name, Name);
	}

	UMaterial* SKKBExhaustAssetsSpecLoadMaterial(const TCHAR* Name)
	{
		return LoadObject<UMaterial>(nullptr, *SKKBExhaustAssetsSpecPath(Name));
	}

	/** How a material is missing in a failure message: which script builds it. */
	FString SKKBExhaustAssetsSpecHint(const TCHAR* Name)
	{
		return FString::Printf(TEXT("%s (run _tools\\SeikanExhaustFx\\ue\\build_exhaust_materials.py)"), Name);
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustAssetsSpec, "SKKB.Ship.Exhaust.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBExhaustAssetsSpec)

void FSKKBExhaustAssetsSpec::Define()
{
	It("loads the four materials", [this]()
	{
		for (const FSKKBExhaustAssetsSpecMaterial& Row : GSKKBExhaustAssetsSpecMaterials)
		{
			TestNotNull(*SKKBExhaustAssetsSpecHint(Row.Name), SKKBExhaustAssetsSpecLoadMaterial(Row.Name));
		}
	});

	It("sets each material's blend and shading", [this]()
	{
		// The exhaust materials render in the expressway tunnel's translucency pass: its wall and funnels are
		// TranslucencySortPriority -1 (SKKBExpressway.cpp:363, 371, 378) and the exhaust must draw after them.
		// Reading the pass from the tunnel's own material keeps the two from drifting apart.
		UMaterial* Tunnel = LoadObject<UMaterial>(nullptr,
			TEXT("/Game/Expressway/Tunnel/M_SKKBTunnelWall.M_SKKBTunnelWall"));
		if (!TestNotNull(TEXT("M_SKKBTunnelWall (the pass the exhaust materials copy)"), Tunnel))
		{
			return;
		}

		for (const FSKKBExhaustAssetsSpecMaterial& Row : GSKKBExhaustAssetsSpecMaterials)
		{
			UMaterial* Material = SKKBExhaustAssetsSpecLoadMaterial(Row.Name);
			if (!TestNotNull(*SKKBExhaustAssetsSpecHint(Row.Name), Material))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s is unlit"), Row.Name),
				Material->GetShadingModels().HasShadingModel(MSM_Unlit));
			TestEqual(*FString::Printf(TEXT("%s's blend mode"), Row.Name),
				static_cast<int32>(Material->GetBlendMode()), static_cast<int32>(Row.BlendMode));
			if (Row.bTwoSided)
			{
				TestTrue(*FString::Printf(TEXT("%s is two-sided"), Row.Name), Material->IsTwoSided());
			}
			else
			{
				TestFalse(*FString::Printf(TEXT("%s is two-sided"), Row.Name), Material->IsTwoSided());
			}
			TestFalse(*FString::Printf(TEXT("%s applies fogging"), Row.Name), Material->bUseTranslucencyVertexFog);
			TestFalse(*FString::Printf(TEXT("%s disables the depth test"), Row.Name), Material->bDisableDepthTest);
			TestFalse(*FString::Printf(TEXT("%s outputs depth"), Row.Name), Material->bOutputTranslucentVelocity);
			if (Row.bResponsiveAA)
			{
				TestTrue(*FString::Printf(TEXT("%s has responsive AA"), Row.Name), Material->bEnableResponsiveAA != 0);
			}
			else
			{
				TestFalse(*FString::Printf(TEXT("%s has responsive AA"), Row.Name), Material->bEnableResponsiveAA != 0);
			}
			TestEqual(*FString::Printf(TEXT("%s's translucency pass"), Row.Name),
				static_cast<int32>(Material->TranslucencyPass.GetValue()),
				static_cast<int32>(Tunnel->TranslucencyPass.GetValue()));
		}
	});

	It("calls the shared shader file", [this]()
	{
		/** A material and the .ush function its Custom node must call. */
		struct FSKKBExhaustAssetsSpecFunction
		{
			const TCHAR* Name;
			const TCHAR* Call;
		};
		const FSKKBExhaustAssetsSpecFunction Functions[] =
		{
			{ TEXT("M_SKKBExhaustFlame"), TEXT("SKKBExhaustFlame(") },
			{ TEXT("M_SKKBExhaustRootGlow"), TEXT("SKKBExhaustRootGlow(") },
			{ TEXT("M_SKKBExhaustNozzleGlow"), TEXT("SKKBExhaustNozzleGlow(") },
			{ TEXT("M_SKKBExhaustSparkle"), TEXT("SKKBExhaustSparkle(") },
		};

		for (const FSKKBExhaustAssetsSpecFunction& Row : Functions)
		{
			UMaterial* Material = SKKBExhaustAssetsSpecLoadMaterial(Row.Name);
			if (!TestNotNull(*SKKBExhaustAssetsSpecHint(Row.Name), Material))
			{
				continue;
			}

			TArray<UMaterialExpressionCustom*> Customs;
			for (UMaterialExpression* Expression : Material->GetExpressions())
			{
				if (UMaterialExpressionCustom* Custom = Cast<UMaterialExpressionCustom>(Expression))
				{
					Customs.Add(Custom);
				}
			}
			if (!TestEqual(*FString::Printf(TEXT("%s's Custom nodes"), Row.Name), Customs.Num(), 1))
			{
				continue;
			}
			UMaterialExpressionCustom* Custom = Customs[0];
			TestTrue(*FString::Printf(TEXT("%s's Custom node includes the shared file"), Row.Name),
				Custom->IncludeFilePaths.Contains(TEXT("/Project/SKKBExhaustFlame.ush")));
			TestTrue(*FString::Printf(TEXT("%s's Custom node calls %s"), Row.Name, Row.Call),
				Custom->Code.Contains(Row.Call));

			// The emissive must be the inverse-exposure multiply of the Custom node's RGB, and nothing else
			// (MaterialExpressions.cpp:19903-19908: LightValueInput x the eye-adaptation inverse of AlphaInput).
			const FExpressionInput* Emissive = Material->GetExpressionInputForProperty(MP_EmissiveColor);
			UMaterialExpressionEyeAdaptationInverse* Eye = Emissive
				? Cast<UMaterialExpressionEyeAdaptationInverse>(Emissive->Expression) : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("%s's emissive is an EyeAdaptationInverse"), Row.Name), Eye))
			{
				continue;
			}
			const UMaterialExpressionComponentMask* Rgb = Cast<UMaterialExpressionComponentMask>(Eye->LightValueInput.Expression);
			if (!TestNotNull(*FString::Printf(TEXT("%s's eye adaptation reads an RGB mask"), Row.Name), Rgb))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s's RGB mask keeps RGB only"), Row.Name),
				Rgb->R != 0 && Rgb->G != 0 && Rgb->B != 0 && Rgb->A == 0);
			TestTrue(*FString::Printf(TEXT("%s's RGB mask reads the Custom node"), Row.Name),
				Rgb->Input.Expression == Custom);
			const UMaterialExpressionConstant* One = Cast<UMaterialExpressionConstant>(Eye->AlphaInput.Expression);
			TestTrue(*FString::Printf(TEXT("%s's eye adaptation alpha is a constant 1"), Row.Name),
				One != nullptr && FMath::IsNearlyEqual(One->R, 1.0f));

			const FExpressionInput* Opacity = Material->GetExpressionInputForProperty(MP_Opacity);
			const UMaterialExpressionComponentMask* Alpha = Opacity
				? Cast<UMaterialExpressionComponentMask>(Opacity->Expression) : nullptr;
			TestTrue(*FString::Printf(TEXT("%s's A mask keeps A only"), Row.Name),
				Alpha != nullptr && Alpha->R == 0 && Alpha->G == 0 && Alpha->B == 0 && Alpha->A != 0);
			TestTrue(*FString::Printf(TEXT("%s's A mask reads the Custom node"), Row.Name),
				Alpha != nullptr && Alpha->Input.Expression == Custom);
		}
	});

	It("exposes the parameters the component writes", [this]()
	{
		/** A parameter the component writes: its material, the name in SKKBExhaustMaterialParams.h, its type. */
		struct FSKKBExhaustAssetsSpecParameter
		{
			const TCHAR* Material;
			FName Name;
			bool bVector;
		};
		const FSKKBExhaustAssetsSpecParameter Parameters[] =
		{
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::IsCentral, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::Seed, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::SkirtIndex, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::TeethAmp, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::PieceFade, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::Intensity, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::ThickWhiteThresh, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::EdgeSoftness, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::TailOpacity, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::WarpMix, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::WarpPhase, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::WarpBandFreq, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::WarpSaturation, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::UnitsToCm, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::DebugCoverage, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::CoreColour, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::TeethColour, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::DeepColour, true },

			{ TEXT("M_SKKBExhaustRootGlow"), SKKBExhaustMaterialParams::Power, false },
			{ TEXT("M_SKKBExhaustRootGlow"), SKKBExhaustMaterialParams::DebugCoverage, false },
			{ TEXT("M_SKKBExhaustRootGlow"), SKKBExhaustMaterialParams::CoreColour, true },
			{ TEXT("M_SKKBExhaustRootGlow"), SKKBExhaustMaterialParams::RimColour, true },

			{ TEXT("M_SKKBExhaustNozzleGlow"), SKKBExhaustMaterialParams::Strength, false },
			{ TEXT("M_SKKBExhaustNozzleGlow"), SKKBExhaustMaterialParams::Colour, true },

			{ TEXT("M_SKKBExhaustSparkle"), SKKBExhaustMaterialParams::Alpha, false },
			{ TEXT("M_SKKBExhaustSparkle"), SKKBExhaustMaterialParams::Size, false },
			{ TEXT("M_SKKBExhaustSparkle"), SKKBExhaustMaterialParams::Colour, true },
		};

		TMap<FString, UMaterial*> Loaded;
		for (const FSKKBExhaustAssetsSpecParameter& Row : Parameters)
		{
			UMaterial*& Material = Loaded.FindOrAdd(Row.Material);
			if (!Material)
			{
				Material = SKKBExhaustAssetsSpecLoadMaterial(Row.Material);
				TestNotNull(*SKKBExhaustAssetsSpecHint(Row.Material), Material);
			}
			if (!Material)
			{
				continue;
			}
			TArray<FMaterialParameterInfo> ParameterInfo;
			TArray<FGuid> ParameterIds;
			if (Row.bVector)
			{
				Material->GetAllVectorParameterInfo(ParameterInfo, ParameterIds);
			}
			else
			{
				Material->GetAllScalarParameterInfo(ParameterInfo, ParameterIds);
			}
			TestTrue(*FString::Printf(TEXT("%s exposes the %s %s"), Row.Material,
				Row.bVector ? TEXT("vector") : TEXT("scalar"), *Row.Name.ToString()),
				ParameterInfo.ContainsByPredicate([&Row](const FMaterialParameterInfo& Info)
					{ return Info.Name == Row.Name; }));
		}
	});
}

#endif // WITH_EDITOR

#endif // WITH_DEV_AUTOMATION_TESTS
