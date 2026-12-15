#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/NoContactRule.h"
#include "Delivery/Presentation/SteamSpillCargoEffect.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSteamSpillCargoEffectSpec, "SKKB.Delivery.SteamSpillCargoEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UStaticMeshComponent* Body = nullptr;
	UNiagaraSystem* SteamSystem = nullptr;
	UNiagaraSystem* SpillSystem = nullptr;
	USteamSpillCargoEffect* Effect = nullptr;
	UNoContactRule* Rule = nullptr;
	const FCarriedCargoEffectFrame Frame;

	TArray<UNiagaraComponent*> ChildrenOf(const UNiagaraSystem* System) const
	{
		TArray<UNiagaraComponent*> Found;
		for (USceneComponent* Child : Body->GetAttachChildren())
		{
			UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
			if (Niagara && Niagara->GetAsset() == System)
			{
				Found.Add(Niagara);
			}
		}
		return Found;
	}

	void FailTheRule()
	{
		Rule->Begin();
		Rule->Sample(0.f, Rule->ArmDelaySeconds + 1.f);
		Rule->NotifyContact();
	}

END_DEFINE_SPEC(FSteamSpillCargoEffectSpec)

void FSteamSpillCargoEffectSpec::Define()
{
	Describe("PickSpillSide", [this]()
	{
		It("picks the right side when the cargo is level", [this]()
		{
			TestEqual(TEXT("side"), SteamSpill::PickSpillSide(FVector::RightVector, FVector::UpVector), 1.f);
		});

		It("picks the left side when the right side is up", [this]()
		{
			TestEqual(TEXT("side"), SteamSpill::PickSpillSide(FVector(0.0, 0.8, 0.6), FVector::UpVector), -1.f);
		});

		It("picks the right side when the right side is down", [this]()
		{
			TestEqual(TEXT("side"), SteamSpill::PickSpillSide(FVector(0.0, 0.8, -0.6), FVector::UpVector), 1.f);
		});
	});

	Describe("effect on a body", [this]()
	{
		BeforeEach([this]()
		{
			SteamSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			SpillSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect = NewObject<USteamSpillCargoEffect>(GetTransientPackage());
			Effect->Steam = SteamSystem;
			Effect->Spill = SpillSystem;
			Effect->LeakDelaySeconds = 0.25f;
			Effect->LeakPeriodSeconds = 0.75f;
			Rule = NewObject<UNoContactRule>(GetTransientPackage());
			Rule->Begin();

			World = UWorld::CreateWorld(EWorldType::Game, false);
			AActor* Carrier = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
			if (TestNotNull(TEXT("carrier"), Carrier))
			{
				Body = NewObject<UStaticMeshComponent>(Carrier);
				Carrier->SetRootComponent(Body);
				Body->RegisterComponent();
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
			SteamSystem = nullptr;
			SpillSystem = nullptr;
			Effect = nullptr;
			Rule = nullptr;
		});

		It("shows steam and no spill while the rule holds", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("steam children"), ChildrenOf(SteamSystem).Num(), 1);
			TestEqual(TEXT("spill children"), ChildrenOf(SpillSystem).Num(), 0);
		});

		It("stops the steam and spills once, with the leak timing, after the rule fails", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Effect->Advance(0.1f, Frame);
			const TArray<UNiagaraComponent*> Steam = ChildrenOf(SteamSystem);
			if (!TestEqual(TEXT("steam children"), Steam.Num(), 1))
			{
				return;
			}
			// Niagara never activates without a renderer, so the flag is set by hand.
			Steam[0]->SetActiveFlag(true);
			FailTheRule();
			Effect->Advance(0.1f, Frame);
			Effect->Advance(0.1f, Frame);

			const TArray<UNiagaraComponent*> Spill = ChildrenOf(SpillSystem);
			if (!TestEqual(TEXT("spill children"), Spill.Num(), 1))
			{
				return;
			}
			TestFalse(TEXT("steam deactivated"), Steam[0]->IsActive());
			TestEqual(TEXT("side"), SKKBNiagaraTest::FloatParam(Spill[0], SteamSpillFxParams::SpillSide),
				SteamSpill::PickSpillSide(Body->GetRightVector(), FVector::UpVector));
			TestEqual(TEXT("leak delay"), SKKBNiagaraTest::FloatParam(Spill[0], SteamSpillFxParams::LeakDelay), 0.25f);
			TestEqual(TEXT("leak period"), SKKBNiagaraTest::FloatParam(Spill[0], SteamSpillFxParams::LeakPeriod), 0.75f);
		});

		It("never spills without a rule", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, nullptr);
			Effect->Advance(0.1f, Frame);
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("steam children"), ChildrenOf(SteamSystem).Num(), 1);
			TestEqual(TEXT("spill children"), ChildrenOf(SpillSystem).Num(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
