#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Presentation/PlantGrowthCargoEffect.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPlantGrowthCargoEffectSpec, "SKKB.Delivery.PlantGrowthCargoEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr int32 StageCount = 11;
	static constexpr float SwitchAtSeconds = 0.15f;
	static constexpr float GrowthSeconds = 0.5f;

	UWorld* World = nullptr;
	UStaticMeshComponent* Body = nullptr;
	UNiagaraSystem* LeavesSystem = nullptr;
	UNiagaraSystem* GrowSystem = nullptr;
	UNiagaraSystem* FullGrownSystem = nullptr;
	UPlantGrowthCargoEffect* Effect = nullptr;
	USeedRule* Rule = nullptr;
	const FCarriedCargoEffectFrame Frame;

	TArray<int32> StagesOver(int32 RequiredCount) const
	{
		TArray<int32> Stages;
		for (int32 Delivered = 0; Delivered <= RequiredCount; ++Delivered)
		{
			Stages.Add(PlantGrowth::StageOf(Delivered, RequiredCount, StageCount));
		}
		return Stages;
	}

	void TestStages(const TCHAR* What, int32 RequiredCount, const TArray<int32>& Expected)
	{
		const TArray<int32> Stages = StagesOver(RequiredCount);
		TestTrue(What, Stages == Expected);
		TestEqual(*FString::Printf(TEXT("%s first"), What), Stages[0], 0);
		TestEqual(*FString::Printf(TEXT("%s last"), What), Stages.Last(), StageCount - 1);
	}

	/** Eleven stage meshes; adjacent stages differ. */
	void FillPlantStages()
	{
		const TCHAR* Shapes[] = { TEXT("Cube"), TEXT("Sphere"), TEXT("Cylinder"), TEXT("Cone"), TEXT("Plane") };
		for (int32 Stage = 0; Stage < StageCount; ++Stage)
		{
			const FString Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shapes[Stage % 5], Shapes[Stage % 5]);
			Effect->PlantStages.Add(LoadObject<UStaticMesh>(nullptr, *Path));
		}
	}

	void SetRequired(int32 RequiredCount)
	{
		Rule->RequiredCargoCount = RequiredCount;
		Rule->Begin();
	}

	void Deliver(int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Rule->NotifyCargoReceived();
		}
	}

	/** Starts the growth the delivered cargo asks for and plays it to its end. */
	void GrowToTarget()
	{
		Effect->Advance(0.f, Frame);
		Effect->Advance(GrowthSeconds, Frame);
		Effect->Advance(GrowthSeconds, Frame);
	}

	const UStaticMesh* PlantMesh() const
	{
		return Effect->GetPlant() ? Effect->GetPlant()->GetStaticMesh() : nullptr;
	}

	UNiagaraComponent* ChildOf(const UNiagaraSystem* System) const
	{
		for (USceneComponent* Child : Body->GetAttachChildren())
		{
			UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
			if (Niagara && Niagara->GetAsset() == System)
			{
				return Niagara;
			}
		}
		return nullptr;
	}

	int32 CountChildrenOf(const UNiagaraSystem* System) const
	{
		int32 Count = 0;
		for (USceneComponent* Child : Body->GetAttachChildren())
		{
			const UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
			Count += (Niagara && Niagara->GetAsset() == System) ? 1 : 0;
		}
		return Count;
	}

END_DEFINE_SPEC(FPlantGrowthCargoEffectSpec)

void FPlantGrowthCargoEffectSpec::Define()
{
	Describe("StageOf", [this]()
	{
		It("steps once per cargo when 10 are required", [this]()
		{
			TestStages(TEXT("required 10"), 10, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 });
		});

		It("rounds halves up and skips a model when 8 are required", [this]()
		{
			TestStages(TEXT("required 8"), 8, { 0, 1, 3, 4, 5, 6, 8, 9, 10 });
		});

		It("holds a model for two cargo when 12 are required", [this]()
		{
			TestStages(TEXT("required 12"), 12, { 0, 1, 2, 3, 3, 4, 5, 6, 7, 8, 8, 9, 10 });
		});

		It("is 0 without stages", [this]()
		{
			TestEqual(TEXT("stage"), PlantGrowth::StageOf(5, 10, 0), 0);
		});

		It("does not divide by zero", [this]()
		{
			TestEqual(TEXT("stage"), PlantGrowth::StageOf(3, 0, StageCount), StageCount - 1);
		});
	});

	Describe("Step", [this]()
	{
		It("switches once, on the first step that reaches the switch time", [this]()
		{
			PlantGrowth::FGrowth Growth;
			TArray<int32> SwitchedAt;
			for (int32 Index = 0; Index < 10; ++Index)
			{
				if (PlantGrowth::Step(Growth, 0.1f, 0.25f))
				{
					SwitchedAt.Add(Index);
				}
			}
			TestTrue(TEXT("one switch on the third step"), SwitchedAt == TArray<int32>{ 2 });
			TestTrue(TEXT("switched"), Growth.bSwitched);
		});

		It("lands on the switch time after one huge step", [this]()
		{
			PlantGrowth::FGrowth Growth;
			TestTrue(TEXT("switch reported"), PlantGrowth::Step(Growth, 5.f, SwitchAtSeconds));
			TestEqual(TEXT("elapsed"), Growth.ElapsedS, SwitchAtSeconds);
			TestFalse(TEXT("no second switch"), PlantGrowth::Step(Growth, 5.f, SwitchAtSeconds));
		});
	});

	Describe("effect on a body", [this]()
	{
		BeforeEach([this]()
		{
			LeavesSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			GrowSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			FullGrownSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect = NewObject<UPlantGrowthCargoEffect>(GetTransientPackage());
			Effect->Leaves = LeavesSystem;
			Effect->Grow = GrowSystem;
			Effect->FullGrown = FullGrownSystem;
			Effect->SwitchAtSeconds = SwitchAtSeconds;
			Effect->GrowthSeconds = GrowthSeconds;
			Effect->LeavesFromStage = 2;
			FillPlantStages();
			Rule = NewObject<USeedRule>(GetTransientPackage());
			SetRequired(10);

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
			LeavesSystem = nullptr;
			GrowSystem = nullptr;
			FullGrownSystem = nullptr;
			Effect = nullptr;
			Rule = nullptr;
		});

		It("shows stage 0 on a plant attached to the body, without a growth", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			if (!TestNotNull(TEXT("plant"), Effect->GetPlant()))
			{
				return;
			}
			TestEqual(TEXT("attached to"), Effect->GetPlant()->GetAttachParent(), static_cast<USceneComponent*>(Body));
			TestEqual(TEXT("mesh"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[0]));
			TestEqual(TEXT("collision"), Effect->GetPlant()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
			TestFalse(TEXT("growing"), Effect->IsGrowing());
			Effect->Advance(1.f, Frame);
			TestFalse(TEXT("growing after an idle frame"), Effect->IsGrowing());
		});

		It("switches the mesh under the cloud and ends the growth after one delivery", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Deliver(1);
			Effect->Advance(0.f, Frame);
			TestTrue(TEXT("growing"), Effect->IsGrowing());
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("old mesh before the switch"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[0]));
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("new mesh after the switch"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[1]));
			TestTrue(TEXT("still growing"), Effect->IsGrowing());
			Effect->Advance(GrowthSeconds, Frame);
			TestFalse(TEXT("growing"), Effect->IsGrowing());
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), 1);
		});

		It("grows a skipped model as one growth", [this]()
		{
			if (!Body)
			{
				return;
			}
			SetRequired(8);
			Effect->Begin(*Body, Rule);
			Deliver(1);
			GrowToTarget();
			TestEqual(TEXT("stage after the first cargo"), Effect->GetShownStage(), 1);

			Deliver(1);
			Effect->Advance(0.f, Frame);
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("old mesh before the switch"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[1]));
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("target mesh after the switch"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[3]));
			Effect->Advance(GrowthSeconds, Frame);
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), 3);
			Effect->Advance(0.f, Frame);
			TestFalse(TEXT("no second growth"), Effect->IsGrowing());
		});

		It("starts no growth for a cargo that keeps the stage", [this]()
		{
			if (!Body)
			{
				return;
			}
			SetRequired(12);
			Effect->Begin(*Body, Rule);
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Deliver(1);
				GrowToTarget();
			}
			TestEqual(TEXT("stage after three cargo"), Effect->GetShownStage(), 3);
			Deliver(1);
			Effect->Advance(0.f, Frame);
			TestFalse(TEXT("growing"), Effect->IsGrowing());
			TestEqual(TEXT("stage"), Effect->GetShownStage(), 3);
		});

		It("does not lose a delivery that arrives during a growth", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Deliver(1);
			Effect->Advance(0.f, Frame);
			Deliver(1);
			Effect->Advance(0.2f, Frame);
			Effect->Advance(GrowthSeconds, Frame);
			TestFalse(TEXT("first growth over"), Effect->IsGrowing());
			TestEqual(TEXT("stage after the first growth"), Effect->GetShownStage(), 1);
			Effect->Advance(0.f, Frame);
			TestTrue(TEXT("second growth started"), Effect->IsGrowing());
			Effect->Advance(GrowthSeconds, Frame);
			Effect->Advance(GrowthSeconds, Frame);
			TestEqual(TEXT("stage after the second growth"), Effect->GetShownStage(), 2);
			TestEqual(TEXT("mesh"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[2]));
		});

		It("keeps the old mesh and still ends the growth at a null stage", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->PlantStages[1] = nullptr;
			Effect->Begin(*Body, Rule);
			Deliver(1);
			Effect->Advance(0.f, Frame);
			Effect->Advance(0.2f, Frame);
			TestEqual(TEXT("mesh"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[0]));
			Effect->Advance(GrowthSeconds, Frame);
			TestFalse(TEXT("growing"), Effect->IsGrowing());
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), 1);
		});

		It("creates no plant and never grows without stages", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->PlantStages.Empty();
			Effect->Begin(*Body, Rule);
			Deliver(3);
			Effect->Advance(0.f, Frame);
			Effect->Advance(1.f, Frame);
			TestNull(TEXT("plant"), Effect->GetPlant());
			TestFalse(TEXT("growing"), Effect->IsGrowing());
		});

		It("stops the leaves when a growth starts", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			UNiagaraComponent* Leaves = ChildOf(LeavesSystem);
			if (!TestNotNull(TEXT("leaves child"), Leaves))
			{
				return;
			}
			// Niagara never activates without a renderer, so the flag is set by hand.
			Leaves->SetActiveFlag(true);
			Deliver(2);
			Effect->Advance(0.f, Frame);
			TestFalse(TEXT("leaves during the growth"), Leaves->IsActive());
		});

		It("writes the growth clock on the grow child", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			const UNiagaraComponent* Grow = ChildOf(GrowSystem);
			if (!TestNotNull(TEXT("grow child"), Grow))
			{
				return;
			}
			TestEqual(TEXT("idle"), SKKBNiagaraTest::FloatParam(Grow, PlantGrowthFxParams::GrowthSeconds), -1.f);
			Deliver(1);
			Effect->Advance(0.f, Frame);
			Effect->Advance(0.1f, Frame);
			TestEqual(TEXT("during a growth"), SKKBNiagaraTest::FloatParam(Grow, PlantGrowthFxParams::GrowthSeconds), 0.1f);
			Effect->Advance(GrowthSeconds, Frame);
			Effect->Advance(GrowthSeconds, Frame);
			TestEqual(TEXT("after the growth"), SKKBNiagaraTest::FloatParam(Grow, PlantGrowthFxParams::GrowthSeconds), -1.f);
		});

		It("writes the crown of the shown stage to the leaves", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			const UNiagaraComponent* Leaves = ChildOf(LeavesSystem);
			const UStaticMesh* Mesh = Effect->PlantStages[0];
			if (!TestNotNull(TEXT("leaves child"), Leaves) || !TestNotNull(TEXT("mesh"), Mesh))
			{
				return;
			}
			const FBoxSphereBounds Bounds = Mesh->GetBounds();
			TestEqual(TEXT("top"), SKKBNiagaraTest::FloatParam(Leaves, PlantGrowthFxParams::CrownTop),
				static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z));
			TestEqual(TEXT("base"), SKKBNiagaraTest::FloatParam(Leaves, PlantGrowthFxParams::CrownBase),
				static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z));
		});

		It("shows the stage of an earlier count at once, without a growth", [this]()
		{
			if (!Body)
			{
				return;
			}
			Deliver(5);
			Effect->Begin(*Body, Rule);
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), 5);
			TestEqual(TEXT("mesh"), PlantMesh(), static_cast<const UStaticMesh*>(Effect->PlantStages[5]));
			TestFalse(TEXT("growing"), Effect->IsGrowing());
			Effect->Advance(0.2f, Frame);
			TestFalse(TEXT("growing after a frame"), Effect->IsGrowing());
		});

		It("plays the full grown system with the growth to the last stage", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			TestEqual(TEXT("children before the growth"), CountChildrenOf(FullGrownSystem), 0);
			Deliver(10);
			Effect->Advance(0.f, Frame);
			const UNiagaraComponent* FullGrown = ChildOf(FullGrownSystem);
			if (!TestNotNull(TEXT("full grown child"), FullGrown))
			{
				return;
			}
			TestEqual(TEXT("attached to"), FullGrown->GetAttachParent(), static_cast<USceneComponent*>(Body));
			const UNiagaraComponent* Grow = ChildOf(GrowSystem);
			if (!TestNotNull(TEXT("grow child"), Grow))
			{
				return;
			}
			TestEqual(TEXT("half width"), SKKBNiagaraTest::FloatParam(FullGrown, PlantGrowthFxParams::CrownHalfWidth),
				SKKBNiagaraTest::FloatParam(Grow, PlantGrowthFxParams::CrownHalfWidth));
			TestEqual(TEXT("top"), SKKBNiagaraTest::FloatParam(FullGrown, PlantGrowthFxParams::CrownTop),
				SKKBNiagaraTest::FloatParam(Grow, PlantGrowthFxParams::CrownTop));
			TestEqual(TEXT("base"), SKKBNiagaraTest::FloatParam(FullGrown, PlantGrowthFxParams::CrownBase),
				SKKBNiagaraTest::FloatParam(Grow, PlantGrowthFxParams::CrownBase));
			GrowToTarget();
			TestEqual(TEXT("children after the growth"), CountChildrenOf(FullGrownSystem), 1);
		});

		It("does not play the full grown system with a growth to another stage", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Deliver(9);
			GrowToTarget();
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), StageCount - 2);
			TestEqual(TEXT("children"), CountChildrenOf(FullGrownSystem), 0);
		});

		It("does not play the full grown system for an item that begins at the last stage", [this]()
		{
			if (!Body)
			{
				return;
			}
			Deliver(10);
			Effect->Begin(*Body, Rule);
			Effect->Advance(0.f, Frame);
			Effect->Advance(GrowthSeconds, Frame);
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), StageCount - 1);
			TestEqual(TEXT("children"), CountChildrenOf(FullGrownSystem), 0);
		});

		It("does not play the full grown system a second time after the stage drops", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Deliver(10);
			GrowToTarget();
			SetRequired(10);
			GrowToTarget();
			TestEqual(TEXT("stage after the drop"), Effect->GetShownStage(), 0);
			Deliver(10);
			GrowToTarget();
			TestEqual(TEXT("stage after the second growth"), Effect->GetShownStage(), StageCount - 1);
			TestEqual(TEXT("children"), CountChildrenOf(FullGrownSystem), 1);
		});

		It("adds no full grown child without a system", [this]()
		{
			if (!Body)
			{
				return;
			}
			Effect->FullGrown = nullptr;
			Effect->Begin(*Body, Rule);
			Deliver(10);
			GrowToTarget();
			TestEqual(TEXT("shown stage"), Effect->GetShownStage(), StageCount - 1);
			TestEqual(TEXT("children"), CountChildrenOf(FullGrownSystem), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
