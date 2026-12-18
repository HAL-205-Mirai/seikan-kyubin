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
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureBase.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInterface.h"
#include "Ship/Exhaust/SKKBExhaustMaterialParams.h"

namespace
{
	/** The folder the exhaust's four materials and its display-match LUT live in. */
	const TCHAR* const GSKKBExhaustAssetsDirectory = TEXT("/Game/FX/Exhaust");

	/** The display chain's measured inverse: the volume texture the display match samples. */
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

	/** Where the exhaust assets' recipe lives, for the failure messages. */
	const TCHAR* const GSKKBExhaustAssetsRecipe = TEXT("unreal-proj-docs/seikan-kyubin/work/"
		"2026-11-18-issue74-exhaust-flame/2026-12-13-issue74-exhaust-assets-recipe.md");

	/**
	 * How a material is missing in a failure message: restore the shipped package first. The materials are edited in
	 * place, never rebuilt from scratch on a checkout the component references (the component holds them loaded).
	 */
	FString SKKBExhaustAssetsSpecHint(const TCHAR* Name)
	{
		return FString::Printf(TEXT("%s does not load; restore the shipped asset first (git lfs pull, or check it out "
			"again). To change a material, edit it in place as section (b) of %s describes"), Name,
			GSKKBExhaustAssetsRecipe);
	}

	/** The Custom input with this name, or null. */
	const FCustomInput* SKKBExhaustAssetsSpecInput(const UMaterialExpressionCustom& Custom, const FName Name)
	{
		return Custom.Inputs.FindByPredicate([Name](const FCustomInput& Input) { return Input.InputName == Name; });
	}

	/**
	 * True when every scalar and vector parameter the material exposes is read by the Custom input of the same name,
	 * directly from that parameter and nothing else, a vector one through its RGB pin. A graph edit that exchanges two
	 * parameters still exposes both names, so only reading each input's source catches it.
	 */
	bool SKKBExhaustAssetsSpecInputsMatchParameters(const UMaterial& Material, const UMaterialExpressionCustom& Custom,
		FString& OutProblem)
	{
		TArray<FMaterialParameterInfo> ParameterInfo;
		TArray<FGuid> ParameterIds;
		Material.GetAllScalarParameterInfo(ParameterInfo, ParameterIds);
		for (const FMaterialParameterInfo& Info : ParameterInfo)
		{
			const FCustomInput* Input = SKKBExhaustAssetsSpecInput(Custom, Info.Name);
			const UMaterialExpressionScalarParameter* Parameter =
				Input ? Cast<UMaterialExpressionScalarParameter>(Input->Input.Expression) : nullptr;
			if (!Parameter || Parameter->ParameterName != Info.Name)
			{
				OutProblem = FString::Printf(TEXT("Custom input %s does not read the scalar parameter of that name"),
					*Info.Name.ToString());
				return false;
			}
		}
		Material.GetAllVectorParameterInfo(ParameterInfo, ParameterIds);
		for (const FMaterialParameterInfo& Info : ParameterInfo)
		{
			const FCustomInput* Input = SKKBExhaustAssetsSpecInput(Custom, Info.Name);
			const UMaterialExpressionVectorParameter* Parameter =
				Input ? Cast<UMaterialExpressionVectorParameter>(Input->Input.Expression) : nullptr;
			if (!Parameter || Parameter->ParameterName != Info.Name)
			{
				OutProblem = FString::Printf(TEXT("Custom input %s does not read the vector parameter of that name"),
					*Info.Name.ToString());
				return false;
			}
			// The RGB pin (output 0, mask RGB without A): a single channel pin would broadcast one value as a colour.
			const FExpressionInput& Pin = Input->Input;
			if (Pin.OutputIndex != 0 || Pin.Mask == 0 || Pin.MaskR == 0 || Pin.MaskG == 0 || Pin.MaskB == 0
				|| Pin.MaskA != 0)
			{
				OutProblem = FString::Printf(TEXT("Custom input %s reads its vector parameter through output %d, "
					"not the RGB pin"), *Info.Name.ToString(), Pin.OutputIndex);
				return false;
			}
		}
		return true;
	}

	/** True when the named Custom input reads exactly one channel of one UV set through a ComponentMask. */
	bool SKKBExhaustAssetsSpecUvInput(const UMaterialExpressionCustom& Custom, const TCHAR* InputName,
		const int32 UvIndex, const int32 Channel)
	{
		const FCustomInput* Input = SKKBExhaustAssetsSpecInput(Custom, FName(InputName));
		const UMaterialExpressionComponentMask* Mask =
			Input ? Cast<UMaterialExpressionComponentMask>(Input->Input.Expression) : nullptr;
		if (!Mask)
		{
			return false;
		}
		const int32 KeptCount = (Mask->R != 0 ? 1 : 0) + (Mask->G != 0 ? 1 : 0) + (Mask->B != 0 ? 1 : 0)
			+ (Mask->A != 0 ? 1 : 0);
		const bool bChannelKept = Channel == 0 ? Mask->R != 0 : (Channel == 1 ? Mask->G != 0
			: (Channel == 2 ? Mask->B != 0 : Mask->A != 0));
		if (KeptCount != 1 || !bChannelKept)
		{
			return false;
		}
		const UMaterialExpressionTextureCoordinate* Coordinates =
			Cast<UMaterialExpressionTextureCoordinate>(Mask->Input.Expression);
		return Coordinates && Coordinates->CoordinateIndex == UvIndex;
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
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::AfterburnerMix, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::PacketStart, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::PacketEnd, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostWeight, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostAge, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostLevel, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostHighlight, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostRedRoot, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostRainbowStart, false },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::CoreColour, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::TeethColour, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::DeepColour, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostBody, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostEdge, true },
			{ TEXT("M_SKKBExhaustFlame"), SKKBExhaustMaterialParams::BoostRed, true },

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

	It("wires each Custom input to its own parameter", [this]()
	{
		const TCHAR* const MaterialNames[] =
		{
			TEXT("M_SKKBExhaustFlame"),
			TEXT("M_SKKBExhaustRootGlow"),
			TEXT("M_SKKBExhaustNozzleGlow"),
			TEXT("M_SKKBExhaustSparkle"),
		};
		for (const TCHAR* Name : MaterialNames)
		{
			UMaterial* Material = SKKBExhaustAssetsSpecLoadMaterial(Name);
			if (!TestNotNull(*SKKBExhaustAssetsSpecHint(Name), Material))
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
			if (!TestEqual(*FString::Printf(TEXT("%s's Custom nodes"), Name), Customs.Num(), 1))
			{
				continue;
			}
			FString Problem;
			const bool bWired = SKKBExhaustAssetsSpecInputsMatchParameters(*Material, *Customs[0], Problem);
			TestTrue(*FString::Printf(TEXT("%s wires every parameter input by name (%s)"), Name,
				bWired ? TEXT("ok") : *Problem), bWired);
		}

		// The flame's UV channel masks: alpha and thickness share UV1, so a channel swap would leave both inputs
		// looking connected to a name-only check.
		UMaterial* Flame = SKKBExhaustAssetsSpecLoadMaterial(TEXT("M_SKKBExhaustFlame"));
		UMaterialExpressionCustom* FlameCustom = nullptr;
		if (TestNotNull(TEXT("M_SKKBExhaustFlame"), Flame))
		{
			for (UMaterialExpression* Expression : Flame->GetExpressions())
			{
				if (UMaterialExpressionCustom* Custom = Cast<UMaterialExpressionCustom>(Expression))
				{
					FlameCustom = Custom;
					break;
				}
			}
		}
		if (!TestNotNull(TEXT("the flame's Custom node"), FlameCustom))
		{
			return;
		}
		TestTrue(TEXT("U reads UV0's R channel"), SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("U"), 0, 0));
		TestTrue(TEXT("S reads UV0's G channel"), SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("S"), 0, 1));
		TestTrue(TEXT("Alpha reads UV1's R channel"), SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("Alpha"), 1, 0));
		TestTrue(TEXT("Thickness reads UV1's G channel"),
			SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("Thickness"), 1, 1));
		TestTrue(TEXT("Spike reads UV2's R channel"), SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("Spike"), 2, 0));
		TestTrue(TEXT("Displacement reads UV2's G channel"),
			SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("Displacement"), 2, 1));
		TestTrue(TEXT("the flame's Custom code passes Displacement to the shader"),
			FlameCustom->Code.Contains(TEXT("Spike, Displacement,")));
		for (const TCHAR* BurnerInputName : { TEXT("AfterburnerMix"), TEXT("PacketStart"), TEXT("PacketEnd") })
		{
			const FCustomInput* Input = SKKBExhaustAssetsSpecInput(*FlameCustom, FName(BurnerInputName));
			const UMaterialExpressionScalarParameter* Parameter =
				Input ? Cast<UMaterialExpressionScalarParameter>(Input->Input.Expression) : nullptr;
			TestTrue(*FString::Printf(TEXT("%s reads the scalar parameter of that name"), BurnerInputName),
				Parameter != nullptr && Parameter->ParameterName == FName(BurnerInputName));
		}
		TestTrue(TEXT("the flame's Custom code passes the burner mix and the packet span to the shader"),
			FlameCustom->Code.Contains(TEXT("DebugCoverage, AfterburnerMix, PacketStart, PacketEnd,")));
		for (const TCHAR* BoostInputName : { TEXT("BoostWeight"), TEXT("BoostAge"), TEXT("BoostLevel"),
			TEXT("BoostHighlight"), TEXT("BoostRedRoot"), TEXT("BoostRainbowStart") })
		{
			const FCustomInput* Input = SKKBExhaustAssetsSpecInput(*FlameCustom, FName(BoostInputName));
			const UMaterialExpressionScalarParameter* Parameter =
				Input ? Cast<UMaterialExpressionScalarParameter>(Input->Input.Expression) : nullptr;
			TestTrue(*FString::Printf(TEXT("%s reads the scalar parameter of that name"), BoostInputName),
				Parameter != nullptr && Parameter->ParameterName == FName(BoostInputName));
		}
		for (const TCHAR* BoostColourName : { TEXT("BoostBody"), TEXT("BoostEdge"), TEXT("BoostRed") })
		{
			const FCustomInput* Input = SKKBExhaustAssetsSpecInput(*FlameCustom, FName(BoostColourName));
			const UMaterialExpressionVectorParameter* Parameter =
				Input ? Cast<UMaterialExpressionVectorParameter>(Input->Input.Expression) : nullptr;
			TestTrue(*FString::Printf(TEXT("%s reads the vector parameter of that name"), BoostColourName),
				Parameter != nullptr && Parameter->ParameterName == FName(BoostColourName));
		}
		TestTrue(TEXT("BoostPositionHue reads UV3's R channel"),
			SKKBExhaustAssetsSpecUvInput(*FlameCustom, TEXT("BoostPositionHue"), 3, 0));
		TestTrue(TEXT("the flame's Custom code passes the drift boost tint to the shader"),
			FlameCustom->Code.Contains(TEXT("PacketEnd, BoostWeight, BoostAge, BoostLevel, BoostHighlight, BoostRedRoot, "
				"BoostRainbowStart, BoostPositionHue,")));
		TestTrue(TEXT("the flame's Custom code passes the boost colours after the families"),
			FlameCustom->Code.Contains(TEXT("DeepColour, BoostBody, BoostEdge, BoostRed")));

		// A swap of CoreColour and DeepColour must fail the by-name check: run the same predicate on a transient Custom
		// node whose two inputs exchange their source expressions. Nothing is saved: the asset graph is only read.
		UMaterialExpressionCustom* Swapped = NewObject<UMaterialExpressionCustom>(GetTransientPackage());
		if (!TestNotNull(TEXT("the transient Custom node"), Swapped))
		{
			return;
		}
		Swapped->Inputs = FlameCustom->Inputs;
		const auto FindInput = [Swapped](const TCHAR* InputName) -> FCustomInput*
		{
			return Swapped->Inputs.FindByPredicate([InputName](const FCustomInput& Candidate)
				{ return Candidate.InputName == FName(InputName); });
		};
		FCustomInput* Core = FindInput(TEXT("CoreColour"));
		FCustomInput* Deep = FindInput(TEXT("DeepColour"));
		if (TestNotNull(TEXT("the CoreColour input"), Core) && TestNotNull(TEXT("the DeepColour input"), Deep))
		{
			Swap(Core->Input.Expression, Deep->Input.Expression);
			FString Problem;
			TestFalse(TEXT("a CoreColour/DeepColour swap fails the by-name check"),
				SKKBExhaustAssetsSpecInputsMatchParameters(*Flame, *Swapped, Problem));
			TestFalse(TEXT("the swap's failure names the input"), Problem.IsEmpty());
			AddInfo(FString::Printf(TEXT("CoreColour/DeepColour swap rejected: %s"), *Problem));

			// The same mutation proves the UV pin catches a thickness/alpha channel swap.
			FCustomInput* AlphaInput = FindInput(TEXT("Alpha"));
			FCustomInput* ThicknessInput = FindInput(TEXT("Thickness"));
			if (TestNotNull(TEXT("the Alpha input"), AlphaInput)
				&& TestNotNull(TEXT("the Thickness input"), ThicknessInput))
			{
				Swap(AlphaInput->Input.Expression, ThicknessInput->Input.Expression);
				const bool bAlphaStillReadsAlpha = SKKBExhaustAssetsSpecUvInput(*Swapped, TEXT("Alpha"), 1, 0);
				const bool bThicknessStillReadsThickness =
					SKKBExhaustAssetsSpecUvInput(*Swapped, TEXT("Thickness"), 1, 1);
				TestFalse(TEXT("a thickness/alpha swap fails the UV channel pin"),
					bAlphaStillReadsAlpha && bThicknessStillReadsThickness);
				AddInfo(FString::Printf(TEXT("thickness/alpha swap: Alpha still read: %s, Thickness still read: %s"),
					bAlphaStillReadsAlpha ? TEXT("yes") : TEXT("no"),
					bThicknessStillReadsThickness ? TEXT("yes") : TEXT("no")));
			}
		}

		// The right parameter read through one channel pin must fail too: the shader's float3 input would take the
		// scalar R and broadcast it, so the graph still compiles with a grey core.
		UMaterialExpressionCustom* OneChannel = NewObject<UMaterialExpressionCustom>(GetTransientPackage());
		if (!TestNotNull(TEXT("the second transient Custom node"), OneChannel))
		{
			return;
		}
		OneChannel->Inputs = FlameCustom->Inputs;
		FCustomInput* CoreThroughR = OneChannel->Inputs.FindByPredicate([](const FCustomInput& Candidate)
			{ return Candidate.InputName == FName(TEXT("CoreColour")); });
		if (TestNotNull(TEXT("the CoreColour input"), CoreThroughR))
		{
			CoreThroughR->Input.OutputIndex = 1;
			CoreThroughR->Input.SetMask(1, 1, 0, 0, 0);
			FString Problem;
			TestFalse(TEXT("CoreColour read through its R pin fails the by-name check"),
				SKKBExhaustAssetsSpecInputsMatchParameters(*Flame, *OneChannel, Problem));
			TestFalse(TEXT("the R pin's failure names the input"), Problem.IsEmpty());
			AddInfo(FString::Printf(TEXT("CoreColour through R rejected: %s"), *Problem));
		}
	});

	It("matches the display through the inverse volume texture", [this]()
	{
		// The texture: 32 x 32 x 32, RGBA16F, no mips, clamped, uncompressed, and standing alone (the saved asset
		// must not need the 2D atlas it was built from, or a cook would pull the atlas in).
		const FString VolumePath = FString::Printf(TEXT("%s/%s.%s"), GSKKBExhaustAssetsDirectory,
			GSKKBExhaustAssetsInverseName, GSKKBExhaustAssetsInverseName);
		UVolumeTexture* Volume = LoadObject<UVolumeTexture>(nullptr, *VolumePath);
		if (TestNotNull(*FString::Printf(TEXT("%s does not load; restore the shipped asset first (git lfs pull, or "
			"check it out again). To rebuild it, reimport the shipped LUT as section (a) of %s describes"), *VolumePath,
			GSKKBExhaustAssetsRecipe), Volume))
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
