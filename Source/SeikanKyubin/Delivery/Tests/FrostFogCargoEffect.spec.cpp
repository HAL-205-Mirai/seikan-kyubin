#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Presentation/FrostFogCargoEffect.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFrostFogCargoEffectSpec, "SKKB.Delivery.FrostFogCargoEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float AboveSpeedMs = 100.f;
	static constexpr float BelowSpeedMs = 10.f;

	UWorld* World = nullptr;
	UStaticMeshComponent* Body = nullptr;
	UNiagaraSystem* FogSystem = nullptr;
	UFrostFogCargoEffect* Effect = nullptr;
	UMinSpeedRule* Rule = nullptr;
	const FCarriedCargoEffectFrame Frame;

	MinSpeedRule::FParams Params() const
	{
		return { 75.f, 3.f, 4.f };
	}

	MinSpeedRule::FState StateAfter(float SpeedMs, float DeltaS, const MinSpeedRule::FParams& WithParams) const
	{
		MinSpeedRule::FState State;
		MinSpeedRule::Step(State, AboveSpeedMs, WithParams.ArmDelayS, WithParams);
		MinSpeedRule::Step(State, SpeedMs, DeltaS, WithParams);
		return State;
	}

	MinSpeedRule::FState StateAfter(float SpeedMs, float DeltaS) const
	{
		return StateAfter(SpeedMs, DeltaS, Params());
	}

	/** Samples the rule and advances the effect by the same step. */
	void Run(float SpeedMs, float DeltaS)
	{
		Rule->Sample(SpeedMs, DeltaS);
		Effect->Advance(DeltaS, Frame);
	}

	void ArmTheRule()
	{
		Rule->Sample(AboveSpeedMs, Rule->ArmDelaySeconds);
		Effect->Advance(0.f, Frame);
	}

END_DEFINE_SPEC(FFrostFogCargoEffectSpec)

void FFrostFogCargoEffectSpec::Define()
{
	Describe("FreezeTarget", [this]()
	{
		It("is 0 while arming", [this]()
		{
			TestEqual(TEXT("target"), FrostFog::FreezeTarget(MinSpeedRule::FState{}, Params()), 0.f);
		});

		It("is 0 above the speed", [this]()
		{
			TestEqual(TEXT("target"), FrostFog::FreezeTarget(StateAfter(AboveSpeedMs, 1.f), Params()), 0.f);
		});

		It("is the elapsed share of the grace below the speed", [this]()
		{
			TestEqual(TEXT("target"), FrostFog::FreezeTarget(StateAfter(BelowSpeedMs, Params().GraceS * 0.5f), Params()), 0.5f);
		});

		It("is 1 once failed", [this]()
		{
			TestEqual(TEXT("target"), FrostFog::FreezeTarget(StateAfter(BelowSpeedMs, Params().GraceS), Params()), 1.f);
		});

		It("follows only the failure without a grace", [this]()
		{
			MinSpeedRule::FParams NoGrace = Params();
			NoGrace.GraceS = 0.f;
			TestEqual(TEXT("not failed"), FrostFog::FreezeTarget(StateAfter(AboveSpeedMs, 1.f, NoGrace), NoGrace), 0.f);
			TestEqual(TEXT("failed"), FrostFog::FreezeTarget(StateAfter(BelowSpeedMs, 1.f, NoGrace), NoGrace), 1.f);
		});
	});

	Describe("StepFreeze", [this]()
	{
		It("takes a rising target at once", [this]()
		{
			TestEqual(TEXT("freeze"), FrostFog::StepFreeze(0.2f, 0.7f, 0.01f, 0.5f), 0.7f);
		});

		It("thaws at 1 per ThawSeconds", [this]()
		{
			TestEqual(TEXT("freeze"), FrostFog::StepFreeze(1.f, 0.f, 0.25f, 0.5f), 0.5f);
		});

		It("never undershoots the target", [this]()
		{
			TestEqual(TEXT("freeze"), FrostFog::StepFreeze(0.5f, 0.4f, 10.f, 0.5f), 0.4f);
		});

		It("snaps to the target without a thaw time", [this]()
		{
			TestEqual(TEXT("freeze"), FrostFog::StepFreeze(1.f, 0.f, 0.01f, 0.f), 0.f);
		});
	});

	Describe("effect on a body", [this]()
	{
		BeforeEach([this]()
		{
			FogSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect = NewObject<UFrostFogCargoEffect>(GetTransientPackage());
			Effect->Fog = FogSystem;
			Effect->ThawSeconds = 0.5f;
			Rule = NewObject<UMinSpeedRule>(GetTransientPackage());
			Rule->MinSpeedMs = 75.f;
			Rule->ArmDelaySeconds = 3.f;
			Rule->GraceSeconds = 4.f;
			Rule->Begin();

			World = UWorld::CreateWorld(EWorldType::Game, false);
			AActor* Carrier = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
			if (TestNotNull(TEXT("carrier"), Carrier))
			{
				Body = NewObject<UStaticMeshComponent>(Carrier);
				UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
				Body->SetStaticMesh(Cube);
				Carrier->SetRootComponent(Body);
				Body->RegisterComponent();
				if (TestNotNull(TEXT("cube mesh"), Cube))
				{
					Effect->SurfaceSlot = Cube->GetStaticMaterials()[0].MaterialSlotName;
				}
			}
		});

		AfterEach([this]()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
			World = nullptr;
			Body = nullptr;
			FogSystem = nullptr;
			Effect = nullptr;
			Rule = nullptr;
		});

		It("stays unfrozen after arming at speed", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			ArmTheRule();
			Run(AboveSpeedMs, 1.f);
			TestEqual(TEXT("freeze"), Effect->GetFreeze01(), 0.f);
		});

		It("freezes by the share of the grace spent under the speed", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			ArmTheRule();
			Run(BelowSpeedMs, Rule->GraceSeconds * 0.5f);
			TestEqual(TEXT("freeze"), Effect->GetFreeze01(), 0.5f);
		});

		It("thaws over ThawSeconds when the speed is back", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			ArmTheRule();
			Run(BelowSpeedMs, Rule->GraceSeconds * 0.5f);
			Run(AboveSpeedMs, Effect->ThawSeconds * 0.25f);
			TestEqual(TEXT("part thawed"), Effect->GetFreeze01(), 0.25f);
			Run(AboveSpeedMs, Effect->ThawSeconds);
			TestEqual(TEXT("fully thawed"), Effect->GetFreeze01(), 0.f);
		});

		It("holds full frost after the failure", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			ArmTheRule();
			Run(BelowSpeedMs, Rule->GraceSeconds);
			TestEqual(TEXT("failed"), Effect->GetFreeze01(), 1.f);
			Run(AboveSpeedMs, 10.f);
			TestEqual(TEXT("after fast samples"), Effect->GetFreeze01(), 1.f);
		});

		It("writes the frost to the surface slot's dynamic material", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			ArmTheRule();
			Run(BelowSpeedMs, Rule->GraceSeconds * 0.5f);
			const UMaterialInstanceDynamic* Surface = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0));
			if (TestNotNull(TEXT("surface material"), Surface))
			{
				float Written = -1.f;
				TestTrue(TEXT("parameter written"), Surface->GetScalarParameterValue(FHashedMaterialParameterInfo(FrostFogFxParams::Freeze01), Written, true));
				TestEqual(TEXT("written"), Written, Effect->GetFreeze01());
			}
		});

		It("stays unfrozen without a rule and still shows the fog", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, nullptr);
			Effect->Advance(1.f, Frame);
			TestEqual(TEXT("freeze"), Effect->GetFreeze01(), 0.f);
			int32 FogChildren = 0;
			for (USceneComponent* Child : Body->GetAttachChildren())
			{
				const UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
				FogChildren += Niagara && Niagara->GetAsset() == FogSystem ? 1 : 0;
			}
			TestEqual(TEXT("fog children"), FogChildren, 1);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
