#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CountdownDialCargoEffect.h"
#include "Delivery/Presentation/FrostFogCargoEffect.h"
#include "Delivery/Presentation/PlantGrowthCargoEffect.h"
#include "Delivery/Presentation/SteamSpillCargoEffect.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameters.h"
#include "NiagaraSystem.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Only the parameters a system or material reads are listed: an effect also writes the ship's pose to systems that ignore it. */
BEGIN_DEFINE_SPEC(FCargoEffectAssetsSpec, "SKKB.Delivery.CargoEffectAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const UCargoTypeDefinition* LoadCargoType(const TCHAR* Name)
	{
		const UCargoTypeDefinition* CargoType = LoadObject<UCargoTypeDefinition>(nullptr,
			*FString::Printf(TEXT("/Game/Delivery/%s.%s"), Name, Name));
		TestNotNull(Name, CargoType);
		return CargoType;
	}

	template <typename TEffect>
	const TEffect* EffectOf(const UCargoTypeDefinition* CargoType)
	{
		const TEffect* Effect = CargoType ? Cast<TEffect>(CargoType->Look.Effect.Get()) : nullptr;
		TestNotNull(TEXT("the type's effect"), Effect);
		return Effect;
	}

	void TestExposes(const TCHAR* What, const UNiagaraSystem* System, const FNiagaraTypeDefinition& Type, const TArray<FName>& Names)
	{
		for (const FName Name : Names)
		{
			TestTrue(*FString::Printf(TEXT("%s exposes %s"), What, *Name.ToString()), SKKBNiagaraTest::Exposes(System, Type, Name));
		}
	}

	const UMaterialInterface* MaterialOfSlot(const UCargoTypeDefinition& CargoType, FName SlotName)
	{
		const UStaticMesh* Mesh = CargoType.Look.Mesh.LoadSynchronous();
		const int32 SlotIndex = Mesh ? Mesh->GetMaterialIndex(SlotName) : INDEX_NONE;
		const UMaterialInterface* Material = SlotIndex == INDEX_NONE ? nullptr : Mesh->GetMaterial(SlotIndex);
		TestNotNull(*FString::Printf(TEXT("material of slot %s"), *SlotName.ToString()), Material);
		return Material;
	}

	void TestScalars(const UMaterialInterface* Material, const TArray<FName>& Names)
	{
		for (const FName Name : Names)
		{
			float Value = 0.f;
			TestTrue(*FString::Printf(TEXT("scalar %s"), *Name.ToString()),
				Material && Material->GetScalarParameterValue(FHashedMaterialParameterInfo(Name), Value));
		}
	}

	void TestVector(const UMaterialInterface* Material, FName Name)
	{
		FLinearColor Value;
		TestTrue(*FString::Printf(TEXT("vector %s"), *Name.ToString()),
			Material && Material->GetVectorParameterValue(FHashedMaterialParameterInfo(Name), Value));
	}

END_DEFINE_SPEC(FCargoEffectAssetsSpec)

void FCargoEffectAssetsSpec::Define()
{
	It("gives the food cargo systems with the parameters its effect writes", [this]()
	{
		const USteamSpillCargoEffect* Effect = EffectOf<USteamSpillCargoEffect>(LoadCargoType(TEXT("DA_CargoType_Food")));
		if (!Effect)
		{
			return;
		}
		const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
		const FNiagaraTypeDefinition Vector = FNiagaraTypeDefinition::GetVec3Def();
		TestExposes(TEXT("steam"), Effect->Steam, Float, { CarriedCargoFxParams::Speed01 });
		TestExposes(TEXT("steam"), Effect->Steam, Vector, { CarriedCargoFxParams::ShipForward });
		TestExposes(TEXT("spill"), Effect->Spill, Float, { CarriedCargoFxParams::Speed01,
			SteamSpillFxParams::SpillSide, SteamSpillFxParams::LeakDelay, SteamSpillFxParams::LeakPeriod });
		TestExposes(TEXT("spill"), Effect->Spill, Vector, { CarriedCargoFxParams::ShipForward });
	});

	It("gives the frozen cargo a system and a surface with the parameters its effect writes", [this]()
	{
		const UCargoTypeDefinition* CargoType = LoadCargoType(TEXT("DA_CargoType_Frozen"));
		const UFrostFogCargoEffect* Effect = EffectOf<UFrostFogCargoEffect>(CargoType);
		if (!Effect)
		{
			return;
		}
		TestExposes(TEXT("fog"), Effect->Fog, FNiagaraTypeDefinition::GetFloatDef(), { CarriedCargoFxParams::Speed01 });
		TestExposes(TEXT("fog"), Effect->Fog, FNiagaraTypeDefinition::GetVec3Def(), { CarriedCargoFxParams::ShipForward });
		TestScalars(MaterialOfSlot(*CargoType, Effect->SurfaceSlot), { FrostFogFxParams::Freeze01 });
	});

	It("gives the seed cargo systems with the parameters its effect writes", [this]()
	{
		const UPlantGrowthCargoEffect* Effect = EffectOf<UPlantGrowthCargoEffect>(LoadCargoType(TEXT("DA_CargoType_Seed")));
		if (!Effect)
		{
			return;
		}
		const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
		TestExposes(TEXT("leaves"), Effect->Leaves, Float, { CarriedCargoFxParams::Speed01,
			PlantGrowthFxParams::CrownHalfWidth, PlantGrowthFxParams::CrownTop });
		TestExposes(TEXT("leaves"), Effect->Leaves, FNiagaraTypeDefinition::GetVec3Def(), { CarriedCargoFxParams::ShipForward });
		TestExposes(TEXT("grow"), Effect->Grow, Float, { PlantGrowthFxParams::CrownHalfWidth,
			PlantGrowthFxParams::CrownTop, PlantGrowthFxParams::CrownBase, PlantGrowthFxParams::GrowthSeconds });
		TestExposes(TEXT("full grown"), Effect->FullGrown, Float, { PlantGrowthFxParams::CrownHalfWidth,
			PlantGrowthFxParams::CrownTop, PlantGrowthFxParams::CrownBase });
	});

	It("gives the express cargo a system, a dial and a lamp with the parameters its effect writes", [this]()
	{
		const UCargoTypeDefinition* CargoType = LoadCargoType(TEXT("DA_CargoType_Express"));
		const UCountdownDialCargoEffect* Effect = EffectOf<UCountdownDialCargoEffect>(CargoType);
		if (!Effect)
		{
			return;
		}
		TestExposes(TEXT("expired"), Effect->Expired, FNiagaraTypeDefinition::GetColorDef(), { CountdownDialFxParams::ExpiredColour });
		const UMaterialInterface* Dial = MaterialOfSlot(*CargoType, Effect->DialSlot);
		TestScalars(Dial, { CountdownDialFxParams::Digits, CountdownDialFxParams::DigitLight,
			CountdownDialFxParams::Drain01, CountdownDialFxParams::Expired01 });
		TestVector(Dial, CountdownDialFxParams::DialColour);
		TestVector(MaterialOfSlot(*CargoType, Effect->LightSlot), CountdownDialFxParams::LightColour);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
