#include "Misc/AutomationTest.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Ship/SKKBExhaustFxParams.h"

#if WITH_EDITOR
#include "Materials/MaterialExpressionConstant.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** The haze sprites' material, which the system's sprite renderer must draw with. */
	const TCHAR* const GSKKBExhaustHazeAssetSpecSpriteMaterialPath =
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustHazeSprite.M_SKKBExhaustHazeSprite");

	/** The tiling noise normal map the sprite material samples. */
	const TCHAR* const GSKKBExhaustHazeAssetSpecNormalPath =
		TEXT("/Game/FX/Exhaust/T_SKKBExhaustHazeNormal.T_SKKBExhaustHazeNormal");

#if WITH_EDITOR
	/**
	 * The value of the constant wired straight into one of Material's inputs, or unset when the input is empty or fed
	 * by anything other than one constant.
	 */
	TOptional<float> SKKBExhaustHazeAssetSpecInputConstant(UMaterial& Material, const EMaterialProperty Property)
	{
		const FExpressionInput* Input = Material.GetExpressionInputForProperty(Property);
		const UMaterialExpressionConstant* Constant =
			Input ? Cast<UMaterialExpressionConstant>(Input->Expression) : nullptr;
		return Constant ? TOptional<float>(Constant->R) : TOptional<float>();
	}
#endif

	/** The sprite material's scalar: the most a sprite bends the normal at full alpha. */
	const FName GSKKBExhaustHazeAssetSpecMaxBend(TEXT("MaxBend"));

	/** Loads the haze system by the path the exhaust component will use, or null. */
	UNiagaraSystem* SKKBExhaustHazeAssetSpecLoadSystem()
	{
		return LoadObject<UNiagaraSystem>(nullptr, SKKBExhaustFxParams::Paths::HazeSystem);
	}

	/** Does System expose a user parameter of this type and name? */
	bool SKKBExhaustHazeAssetSpecExposes(const UNiagaraSystem* System, const FNiagaraTypeDefinition& Type,
		const FName Name)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Name)) != INDEX_NONE;
	}

	/** The data of the system's only emitter, or null when the system has no single emitter. */
	const FVersionedNiagaraEmitterData* SKKBExhaustHazeAssetSpecOnlyEmitter(const UNiagaraSystem* System)
	{
		if (!System)
		{
			return nullptr;
		}
		const TArray<FNiagaraEmitterHandle>& Handles = System->GetEmitterHandles();
		return Handles.Num() == 1 ? Handles[0].GetEmitterData() : nullptr;
	}

	/** The authored default of one of the system's float user parameters. */
	float SKKBExhaustHazeAssetSpecFloatDefault(const UNiagaraSystem* System, const FName Name)
	{
		return System->GetExposedParameters().GetParameterValue<float>(
			FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), Name));
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustHazeAssetSpec, "SKKB.Ship.ExhaustHazeAsset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBExhaustHazeAssetSpec)

void FSKKBExhaustHazeAssetSpec::Define()
{
	It("exposes the exhaust's haze user parameters", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustHazeAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustHaze (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		const FNiagaraTypeDefinition& Float = FNiagaraTypeDefinition::GetFloatDef();
		const FNiagaraTypeDefinition& Vec3 = FNiagaraTypeDefinition::GetVec3Def();

		const TPair<const FNiagaraTypeDefinition*, FName> Parameters[] = {
			{ &Float, SKKBExhaustFxParams::Haze::SpawnRate },
			{ &Float, SKKBExhaustFxParams::Haze::Lifetime },
			{ &Vec3, SKKBExhaustFxParams::Haze::BaseVelocity },
			{ &Float, SKKBExhaustFxParams::Haze::SpriteSize },
			{ &Float, SKKBExhaustFxParams::Haze::Strength },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& Parameter : Parameters)
		{
			TestTrue(*FString::Printf(TEXT("NS_SKKBExhaustHaze exposes %s"), *Parameter.Value.ToString()),
				SKKBExhaustHazeAssetSpecExposes(System, *Parameter.Key, Parameter.Value));
		}
	});

	It("authors the brief's default parameter values", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustHazeAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustHaze (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		// Everything is off until the exhaust component writes it, except a sprite's life and size.
		TestEqual(TEXT("SpawnRate's default"),
			SKKBExhaustHazeAssetSpecFloatDefault(System, SKKBExhaustFxParams::Haze::SpawnRate), 0.f, 1e-4f);
		TestEqual(TEXT("Lifetime's default"),
			SKKBExhaustHazeAssetSpecFloatDefault(System, SKKBExhaustFxParams::Haze::Lifetime), 0.5f, 1e-4f);
		TestEqual(TEXT("SpriteSize's default"),
			SKKBExhaustHazeAssetSpecFloatDefault(System, SKKBExhaustFxParams::Haze::SpriteSize), 80.f, 1e-4f);
		TestEqual(TEXT("Strength's default"),
			SKKBExhaustHazeAssetSpecFloatDefault(System, SKKBExhaustFxParams::Haze::Strength), 0.f, 1e-4f);
		const FVector3f BaseVelocity = System->GetExposedParameters().GetParameterValue<FVector3f>(
			FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), SKKBExhaustFxParams::Haze::BaseVelocity));
		TestTrue(*FString::Printf(TEXT("BaseVelocity's default %s"), *BaseVelocity.ToString()),
			BaseVelocity.Equals(FVector3f::ZeroVector, 1e-4f));
	});

	It("makes one enabled CPU emitter in world space with a fixed particle count", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustHazeAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustHaze (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		TestEqual(TEXT("the system's emitters"), System->GetEmitterHandles().Num(), 1);
		const FVersionedNiagaraEmitterData* Emitter = SKKBExhaustHazeAssetSpecOnlyEmitter(System);
		if (!TestNotNull(TEXT("the system's only emitter"), Emitter))
		{
			return;
		}
		TestTrue(TEXT("the emitter is enabled"), System->GetEmitterHandles()[0].GetIsEnabled());
		TestEqual(TEXT("the emitter's SimTarget"), static_cast<int32>(Emitter->SimTarget),
			static_cast<int32>(ENiagaraSimTarget::CPUSim));
		TestFalse(TEXT("the emitter is not in local space"), Emitter->bLocalSpace);
		TestEqual(TEXT("the emitter's AllocationMode"), static_cast<int32>(Emitter->AllocationMode),
			static_cast<int32>(EParticleAllocationMode::FixedCount));
		TestEqual(TEXT("the emitter's pre-allocation count"), Emitter->PreAllocationCount, 200);
	});

	It("draws the haze with one sprite renderer on M_SKKBExhaustHazeSprite", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustHazeAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustHaze (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		const FVersionedNiagaraEmitterData* Emitter = SKKBExhaustHazeAssetSpecOnlyEmitter(System);
		if (!TestNotNull(TEXT("the system's only emitter"), Emitter))
		{
			return;
		}

		const TArray<UNiagaraRendererProperties*>& Renderers = Emitter->GetRenderers();
		TestEqual(TEXT("the emitter's renderers"), Renderers.Num(), 1);
		if (Renderers.Num() != 1)
		{
			return;
		}
		const UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderers[0]);
		if (!TestNotNull(TEXT("the emitter's renderer is a sprite renderer"), Sprite))
		{
			return;
		}
		TestTrue(TEXT("the sprite renderer is enabled"), Sprite->GetIsEnabled());

		const UMaterialInterface* SpriteMaterial =
			LoadObject<UMaterialInterface>(nullptr, GSKKBExhaustHazeAssetSpecSpriteMaterialPath);
		if (!TestNotNull(TEXT("M_SKKBExhaustHazeSprite (built by the exhaust asset tools; rebuild it)"),
			SpriteMaterial))
		{
			return;
		}
		TestTrue(TEXT("the sprite renderer draws M_SKKBExhaustHazeSprite"), Sprite->Material == SpriteMaterial);
	});

	It("makes the haze sprite material a translucent unlit pixel-normal refraction", [this]()
	{
		UMaterial* Sprite = LoadObject<UMaterial>(nullptr, GSKKBExhaustHazeAssetSpecSpriteMaterialPath);
		if (!TestNotNull(TEXT("M_SKKBExhaustHazeSprite (built by the exhaust asset tools; rebuild it)"), Sprite))
		{
			return;
		}
		TestTrue(TEXT("M_SKKBExhaustHazeSprite's blend mode is translucent"),
			Sprite->GetBlendMode() == BLEND_Translucent);
		TestTrue(TEXT("M_SKKBExhaustHazeSprite is unlit"), Sprite->GetShadingModels().IsUnlit());
		TestTrue(TEXT("M_SKKBExhaustHazeSprite refracts with the pixel normal offset"),
			Sprite->RefractionMethod.GetValue() == RM_PixelNormalOffset);
		TestTrue(TEXT("M_SKKBExhaustHazeSprite is used with Niagara sprites"),
			Sprite->GetUsageByFlag(MATUSAGE_NiagaraSprites));
		TestTrue(TEXT("M_SKKBExhaustHazeSprite is two-sided"), Sprite->IsTwoSided());
#if WITH_EDITOR
		// The refraction is only the normal's bend: Refraction is a constant 2 (an offset scale of 1; 1 would bend
		// nothing) and Opacity a constant 0, so the sprites add no colour of their own.
		const TOptional<float> Refraction = SKKBExhaustHazeAssetSpecInputConstant(*Sprite, MP_Refraction);
		if (TestTrue(TEXT("M_SKKBExhaustHazeSprite's Refraction is one constant"), Refraction.IsSet()))
		{
			TestEqual(TEXT("M_SKKBExhaustHazeSprite's Refraction"), Refraction.GetValue(), 2.f, 1e-5f);
		}
		const TOptional<float> Opacity = SKKBExhaustHazeAssetSpecInputConstant(*Sprite, MP_Opacity);
		if (TestTrue(TEXT("M_SKKBExhaustHazeSprite's Opacity is one constant"), Opacity.IsSet()))
		{
			TestEqual(TEXT("M_SKKBExhaustHazeSprite's Opacity"), Opacity.GetValue(), 0.f, 1e-5f);
		}
#endif

		float MaxBend = -1.f;
		const bool bHasMaxBend = Sprite->GetScalarParameterDefaultValue(
			FHashedMaterialParameterInfo(GSKKBExhaustHazeAssetSpecMaxBend), MaxBend);
		TestTrue(TEXT("M_SKKBExhaustHazeSprite exposes the scalar MaxBend"), bHasMaxBend);
		// Pixel Normal Offset moves pixels in viewport UV units and overlapping sprites add up, so the bend is small:
		// at the tuning's haze strengths (0.15 / 0.3) this gives a soft wobble, not torn edges.
		TestEqual(TEXT("MaxBend's default"), MaxBend, 0.025f, 1e-5f);
	});

	It("imports the haze's normal map as a linear, tiling normal map", [this]()
	{
		const UTexture2D* Normal = LoadObject<UTexture2D>(nullptr, GSKKBExhaustHazeAssetSpecNormalPath);
		if (!TestNotNull(TEXT("T_SKKBExhaustHazeNormal (built by the exhaust asset tools; rebuild it)"), Normal))
		{
			return;
		}
		// A re-import that loses one of these would silently change the haze's bend.
		TestEqual(TEXT("T_SKKBExhaustHazeNormal's compression"), static_cast<int32>(Normal->CompressionSettings),
			static_cast<int32>(TC_Normalmap));
		TestFalse(TEXT("T_SKKBExhaustHazeNormal is not sRGB"), static_cast<bool>(Normal->SRGB));
		TestEqual(TEXT("T_SKKBExhaustHazeNormal wraps in X"), static_cast<int32>(Normal->AddressX),
			static_cast<int32>(TA_Wrap));
		TestEqual(TEXT("T_SKKBExhaustHazeNormal wraps in Y"), static_cast<int32>(Normal->AddressY),
			static_cast<int32>(TA_Wrap));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
