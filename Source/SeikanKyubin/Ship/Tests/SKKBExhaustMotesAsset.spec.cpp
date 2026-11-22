#include "Misc/AutomationTest.h"

#include "Materials/MaterialInterface.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Ship/SKKBExhaustFxParams.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** The mote material the system's sprite renderer must draw with. */
	const TCHAR* const GSKKBExhaustMotesAssetSpecMoteMaterialPath =
		TEXT("/Game/FX/Exhaust/M_SKKBExhaustMote.M_SKKBExhaustMote");

	/** Loads the mote system by the path the exhaust component will use, or null. */
	UNiagaraSystem* SKKBExhaustMotesAssetSpecLoadSystem()
	{
		return LoadObject<UNiagaraSystem>(nullptr, SKKBExhaustFxParams::Paths::MotesSystem);
	}

	/** Does System expose a user parameter of this type and name? */
	bool SKKBExhaustMotesAssetSpecExposes(const UNiagaraSystem* System, const FNiagaraTypeDefinition& Type,
		const FName Name)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Name)) != INDEX_NONE;
	}

	/** The data of the system's only emitter, or null when the system has no single emitter. */
	const FVersionedNiagaraEmitterData* SKKBExhaustMotesAssetSpecOnlyEmitter(const UNiagaraSystem* System)
	{
		if (!System)
		{
			return nullptr;
		}
		const TArray<FNiagaraEmitterHandle>& Handles = System->GetEmitterHandles();
		return Handles.Num() == 1 ? Handles[0].GetEmitterData() : nullptr;
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustMotesAssetSpec, "SKKB.Ship.ExhaustMotesAsset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBExhaustMotesAssetSpec)

void FSKKBExhaustMotesAssetSpec::Define()
{
	It("exposes the exhaust's mote user parameters", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustMotesAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustMotes (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		const FNiagaraTypeDefinition& Float = FNiagaraTypeDefinition::GetFloatDef();
		const FNiagaraTypeDefinition& Color = FNiagaraTypeDefinition::GetColorDef();
		const FNiagaraTypeDefinition& Vec3 = FNiagaraTypeDefinition::GetVec3Def();

		const TPair<const FNiagaraTypeDefinition*, FName> Parameters[] = {
			{ &Float, SKKBExhaustFxParams::Motes::SpawnRate },
			{ &Float, SKKBExhaustFxParams::Motes::Lifetime },
			{ &Vec3, SKKBExhaustFxParams::Motes::BaseVelocity },
			{ &Float, SKKBExhaustFxParams::Motes::Spread },
			{ &Float, SKKBExhaustFxParams::Motes::SpriteSize },
			{ &Float, SKKBExhaustFxParams::Motes::Burner },
			{ &Color, SKKBExhaustFxParams::Motes::CruiseColor },
			{ &Color, SKKBExhaustFxParams::Motes::BurnerColor },
		};
		for (const TPair<const FNiagaraTypeDefinition*, FName>& Parameter : Parameters)
		{
			TestTrue(*FString::Printf(TEXT("NS_SKKBExhaustMotes exposes %s"), *Parameter.Value.ToString()),
				SKKBExhaustMotesAssetSpecExposes(System, *Parameter.Key, Parameter.Value));
		}
	});

	It("authors the brief's default parameter values", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustMotesAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustMotes (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		const FNiagaraUserRedirectionParameterStore& Parameters = System->GetExposedParameters();
		const FLinearColor Cruise = Parameters.GetParameterValue<FLinearColor>(
			FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(), SKKBExhaustFxParams::Motes::CruiseColor));
		const FLinearColor Burner = Parameters.GetParameterValue<FLinearColor>(
			FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(), SKKBExhaustFxParams::Motes::BurnerColor));
		const float Spread = Parameters.GetParameterValue<float>(
			FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), SKKBExhaustFxParams::Motes::Spread));
		const float Lifetime = Parameters.GetParameterValue<float>(
			FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), SKKBExhaustFxParams::Motes::Lifetime));

		// The two mote colours are asset-authored and never written by C++, so the asset is their only home.
		// The nozzle's cyan at cruise and its violet with the burner lit, so the motes shift with the nozzle.
		const FLinearColor ExpectedCruise(0.25f, 0.75f, 1.f, 0.8f);
		const FLinearColor ExpectedBurner(0.45f, 0.15f, 1.f, 1.f);
		TestTrue(*FString::Printf(TEXT("CruiseColor's default %s"), *Cruise.ToString()),
			Cruise.Equals(ExpectedCruise, 0.001f));
		TestTrue(*FString::Printf(TEXT("BurnerColor's default %s"), *Burner.ToString()),
			Burner.Equals(ExpectedBurner, 0.001f));
		TestEqual(TEXT("Spread's default"), Spread, 150.f, 1e-4f);
		TestEqual(TEXT("Lifetime's default"), Lifetime, 0.8f, 1e-4f);
	});

	It("makes one enabled CPU emitter in world space with a fixed particle count", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustMotesAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustMotes (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		TestEqual(TEXT("the system's emitters"), System->GetEmitterHandles().Num(), 1);
		const FVersionedNiagaraEmitterData* Emitter = SKKBExhaustMotesAssetSpecOnlyEmitter(System);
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
		TestEqual(TEXT("the emitter's pre-allocation count"), Emitter->PreAllocationCount, 1000);
	});

	It("draws the motes with one sprite renderer on M_SKKBExhaustMote", [this]()
	{
		const UNiagaraSystem* System = SKKBExhaustMotesAssetSpecLoadSystem();
		if (!TestNotNull(TEXT("NS_SKKBExhaustMotes (built by the exhaust asset tools; rebuild it)"), System))
		{
			return;
		}

		const FVersionedNiagaraEmitterData* Emitter = SKKBExhaustMotesAssetSpecOnlyEmitter(System);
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

		const UMaterialInterface* MoteMaterial =
			LoadObject<UMaterialInterface>(nullptr, GSKKBExhaustMotesAssetSpecMoteMaterialPath);
		if (!TestNotNull(TEXT("M_SKKBExhaustMote (built by the exhaust asset tools; rebuild it)"), MoteMaterial))
		{
			return;
		}
		TestTrue(TEXT("the sprite renderer draws M_SKKBExhaustMote"), Sprite->Material == MoteMaterial);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
