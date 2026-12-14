#if WITH_DEV_AUTOMATION_TESTS
#if WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/VolumeTexture.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialExpressionTextureBase.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialInterface.h"
#include "Ship/Exhaust/SKKBExhaustMaterialParams.h"

namespace
{
	/** The folder _tools\SeikanExhaustFx\ue\build_exhaust_materials.py writes the exhaust's assets to (Task 6). */
	const TCHAR* const GSKKBExhaustAssetsDirectory = TEXT("/Game/FX/Exhaust");

	/** The display chain's measured inverse (Task 8): the volume texture the display match samples. */
	const TCHAR* const GSKKBExhaustAssetsInverseName = TEXT("VT_SKKBExhaustDisplayInverse");

	/** The Custom-node input that carries the inverse, so the .ush sees `DisplayInverse` and `DisplayInverseSampler`. */
	const TCHAR* const GSKKBExhaustAssetsInverseInput = TEXT("DisplayInverse");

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

	It("matches the display through the inverse volume texture", [this]()
	{
		// The texture: 32 x 32 x 32, RGBA16F, no mips, clamped, uncompressed, and standing alone (the saved asset
		// must not need the 2D atlas it was built from, or a cook would pull the atlas in).
		const FString VolumePath = FString::Printf(TEXT("%s/%s.%s"), GSKKBExhaustAssetsDirectory,
			GSKKBExhaustAssetsInverseName, GSKKBExhaustAssetsInverseName);
		UVolumeTexture* Volume = LoadObject<UVolumeTexture>(nullptr, *VolumePath);
		if (TestNotNull(*FString::Printf(TEXT("%s (run _tools\\SeikanExhaustFx\\ue\\exhaust_display_fit.py, then the import)"),
			*VolumePath), Volume))
		{
			TestEqual(TEXT("the volume's width"), static_cast<int32>(Volume->Source.GetSizeX()), 32);
			TestEqual(TEXT("the volume's height"), static_cast<int32>(Volume->Source.GetSizeY()), 32);
			TestEqual(TEXT("the volume's depth"), Volume->Source.GetNumSlices(), 32);
			TestEqual(TEXT("the volume's source format"), static_cast<int32>(Volume->Source.GetFormat()),
				static_cast<int32>(TSF_RGBA16F));
			TestEqual(TEXT("the volume's source mips"), Volume->Source.GetNumMips(), 1);
			TestEqual(TEXT("the volume has no mips"), static_cast<int32>(Volume->MipGenSettings.GetValue()),
				static_cast<int32>(TMGS_NoMipmaps));
			TestEqual(TEXT("the volume is uncompressed HDR"), static_cast<int32>(Volume->CompressionSettings.GetValue()),
				static_cast<int32>(TC_HDR));
			TestFalse(TEXT("the volume is linear, not sRGB"), Volume->SRGB);
			TestEqual(TEXT("the volume clamps"), static_cast<int32>(Volume->AddressMode.GetValue()),
				static_cast<int32>(TA_Clamp));
			TestNull(TEXT("the volume keeps no source atlas"), Volume->Source2DTexture.Get());

			TArray<FName> Dependencies;
			IAssetRegistry::GetChecked().GetDependencies(Volume->GetOutermost()->GetFName(), Dependencies,
				UE::AssetRegistry::EDependencyCategory::Package);
			for (const FName Dependency : Dependencies)
			{
				TestFalse(*FString::Printf(TEXT("the volume depends on %s"), *Dependency.ToString()),
					Dependency.ToString().StartsWith(TEXT("/Game/")));
			}
		}

		// The materials: the flame, the root glow and the sparkle sample it; the nozzle glow does not.
		struct FSKKBExhaustAssetsSpecInverse
		{
			const TCHAR* Name;
			bool bSamples;
		};
		const FSKKBExhaustAssetsSpecInverse Rows[] =
		{
			{ TEXT("M_SKKBExhaustFlame"), true },
			{ TEXT("M_SKKBExhaustRootGlow"), true },
			{ TEXT("M_SKKBExhaustNozzleGlow"), false },
			{ TEXT("M_SKKBExhaustSparkle"), true },
		};
		for (const FSKKBExhaustAssetsSpecInverse& Row : Rows)
		{
			UMaterial* Material = SKKBExhaustAssetsSpecLoadMaterial(Row.Name);
			if (!TestNotNull(*SKKBExhaustAssetsSpecHint(Row.Name), Material))
			{
				continue;
			}
			UMaterialExpressionCustom* Custom = nullptr;
			int32 TextureExpressions = 0;
			for (UMaterialExpression* Expression : Material->GetExpressions())
			{
				if (UMaterialExpressionCustom* Candidate = Cast<UMaterialExpressionCustom>(Expression))
				{
					Custom = Candidate;
				}
				else if (Cast<UMaterialExpressionTextureBase>(Expression))
				{
					++TextureExpressions;
				}
			}
			if (!TestNotNull(*FString::Printf(TEXT("%s's Custom node"), Row.Name), Custom))
			{
				continue;
			}

			const FCustomInput* Input = Custom->Inputs.FindByPredicate([](const FCustomInput& Candidate)
				{ return Candidate.InputName == GSKKBExhaustAssetsInverseInput; });
			const UMaterialExpressionTextureObject* Object = Input
				? Cast<UMaterialExpressionTextureObject>(Input->Input.Expression) : nullptr;
			if (Row.bSamples)
			{
				TestNotNull(*FString::Printf(TEXT("%s has the %s input"), Row.Name, GSKKBExhaustAssetsInverseInput), Input);
				TestNotNull(*FString::Printf(TEXT("%s's %s reads a texture object"), Row.Name,
					GSKKBExhaustAssetsInverseInput), Object);
				TestTrue(*FString::Printf(TEXT("%s's %s reads %s"), Row.Name, GSKKBExhaustAssetsInverseInput,
					GSKKBExhaustAssetsInverseName),
					Object != nullptr && Volume != nullptr && Object->Texture == Volume);
				TestEqual(*FString::Printf(TEXT("%s's texture expressions"), Row.Name), TextureExpressions, 1);
				TestTrue(*FString::Printf(TEXT("%s passes the volume and its sampler to the match"), Row.Name),
					Custom->Code.Contains(TEXT("SKKBExhaustDisplayMatch(")) &&
					Custom->Code.Contains(TEXT("DisplayInverse, DisplayInverseSampler")));
			}
			else
			{
				TestNull(*FString::Printf(TEXT("%s has no %s input"), Row.Name, GSKKBExhaustAssetsInverseInput), Input);
				TestEqual(*FString::Printf(TEXT("%s's texture expressions"), Row.Name), TextureExpressions, 0);
				TestFalse(*FString::Printf(TEXT("%s does not call the display match"), Row.Name),
					Custom->Code.Contains(TEXT("SKKBExhaustDisplayMatch(")));
			}
		}
	});
}

#endif // WITH_EDITOR

#endif // WITH_DEV_AUTOMATION_TESTS
