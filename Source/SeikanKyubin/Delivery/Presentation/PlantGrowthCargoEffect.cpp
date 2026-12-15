#include "Delivery/Presentation/PlantGrowthCargoEffect.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/SeedRule.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"

namespace
{
	struct FCrown
	{
		float HalfWidth = 0.f;
		float Top = 0.f;
		float Base = 0.f;
	};

	/** The union of the meshes' local bounds; a null mesh is skipped, no mesh gives zeros. */
	FCrown CrownOf(std::initializer_list<const UStaticMesh*> Meshes)
	{
		FCrown Crown;
		bool bFirst = true;
		for (const UStaticMesh* Mesh : Meshes)
		{
			if (!Mesh)
			{
				continue;
			}
			const FBoxSphereBounds Bounds = Mesh->GetBounds();
			const float HalfWidth = static_cast<float>(FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y));
			const float Top = static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z);
			const float Base = static_cast<float>(Bounds.Origin.Z - Bounds.BoxExtent.Z);
			Crown.HalfWidth = bFirst ? HalfWidth : FMath::Max(Crown.HalfWidth, HalfWidth);
			Crown.Top = bFirst ? Top : FMath::Max(Crown.Top, Top);
			Crown.Base = bFirst ? Base : FMath::Min(Crown.Base, Base);
			bFirst = false;
		}
		return Crown;
	}

	void WriteCrown(UNiagaraComponent* Child, const FCrown& Crown)
	{
		if (!IsValid(Child))
		{
			return;
		}
		Child->SetVariableFloat(PlantGrowthFxParams::CrownHalfWidth, Crown.HalfWidth);
		Child->SetVariableFloat(PlantGrowthFxParams::CrownTop, Crown.Top);
		Child->SetVariableFloat(PlantGrowthFxParams::CrownBase, Crown.Base);
	}

	void WriteGrowthSeconds(UNiagaraComponent* Child, float Seconds)
	{
		if (IsValid(Child))
		{
			Child->SetVariableFloat(PlantGrowthFxParams::GrowthSeconds, Seconds);
		}
	}
}

int32 PlantGrowth::StageOf(int32 DeliveredCount, int32 RequiredCount, int32 StageCount)
{
	if (StageCount <= 0)
	{
		return 0;
	}
	const int64 Required = FMath::Max(RequiredCount, 1);
	const int64 Numerator = static_cast<int64>(FMath::Max(DeliveredCount, 0)) * (StageCount - 1) * 2 + Required;
	return static_cast<int32>(FMath::Clamp<int64>(Numerator / (Required * 2), 0, StageCount - 1));
}

bool PlantGrowth::Step(FGrowth& Growth, float DeltaS, float SwitchAtSeconds)
{
	Growth.ElapsedS += DeltaS;
	if (Growth.bSwitched || Growth.ElapsedS < SwitchAtSeconds)
	{
		return false;
	}
	Growth.ElapsedS = SwitchAtSeconds;
	Growth.bSwitched = true;
	return true;
}

void UPlantGrowthCargoEffect::Begin(UStaticMeshComponent& InBody, const UCargoRule* InRule)
{
	Super::Begin(InBody, InRule);
	Growth.Reset();
	ShownStage = 0;
	Plant = nullptr;

	AActor* Owner = InBody.GetOwner();
	if (!PlantStages.IsEmpty() && Owner)
	{
		ShownStage = TargetStage();
		Plant = NewObject<UStaticMeshComponent>(Owner);
		Plant->SetStaticMesh(PlantStages[ShownStage]);
		Plant->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plant->SetGenerateOverlapEvents(false);
		Plant->SetupAttachment(&InBody);
		Plant->RegisterComponent();
	}

	LeavesChild = AddNiagara(Leaves, false);
	GrowChild = AddNiagara(Grow, false);
	FullGrownChild = nullptr;
	WriteGrowthSeconds(GrowChild, -1.f);
	ShowAmbientLeaves();
}

void UPlantGrowthCargoEffect::Advance(float DeltaS, const FCarriedCargoEffectFrame& Frame)
{
	Super::Advance(DeltaS, Frame);
	if (!IsValid(Plant))
	{
		return;
	}
	if (Growth.IsSet())
	{
		ContinueGrowth(DeltaS);
		return;
	}
	const int32 Target = TargetStage();
	if (Target != ShownStage)
	{
		StartGrowth(Target);
	}
}

int32 UPlantGrowthCargoEffect::TargetStage() const
{
	const USeedRule* SeedRule = Cast<USeedRule>(Rule);
	return SeedRule ? PlantGrowth::StageOf(SeedRule->GetDeliveredCount(), SeedRule->RequiredCargoCount, PlantStages.Num()) : 0;
}

void UPlantGrowthCargoEffect::StartGrowth(int32 ToStage)
{
	Growth = PlantGrowth::FGrowth{ ShownStage, ToStage };
	if (IsValid(LeavesChild))
	{
		LeavesChild->Deactivate();
	}
	if (IsValid(GrowChild))
	{
		WriteCrown(GrowChild, CrownOf({ Plant->GetStaticMesh(), PlantStages[ToStage] }));
		WriteGrowthSeconds(GrowChild, 0.f);
		GrowChild->Activate(true);
	}
	if (ToStage == PlantStages.Num() - 1 && !IsValid(FullGrownChild))
	{
		FullGrownChild = AddNiagara(FullGrown, false);
		if (IsValid(FullGrownChild))
		{
			WriteCrown(FullGrownChild, CrownOf({ Plant->GetStaticMesh(), PlantStages[ToStage] }));
			FullGrownChild->Activate(true);
		}
	}
}

void UPlantGrowthCargoEffect::ContinueGrowth(float DeltaS)
{
	if (PlantGrowth::Step(*Growth, DeltaS, SwitchAtSeconds))
	{
		if (UStaticMesh* NextMesh = PlantStages[Growth->ToStage])
		{
			Plant->SetStaticMesh(NextMesh);
		}
		ShownStage = Growth->ToStage;
	}
	if (Growth->bSwitched && Growth->ElapsedS >= GrowthSeconds)
	{
		EndGrowth();
		return;
	}
	WriteGrowthSeconds(GrowChild, Growth->ElapsedS);
}

void UPlantGrowthCargoEffect::EndGrowth()
{
	Growth.Reset();
	WriteGrowthSeconds(GrowChild, -1.f);
	ShowAmbientLeaves();
}

void UPlantGrowthCargoEffect::ShowAmbientLeaves()
{
	if (!IsValid(LeavesChild) || !IsValid(Plant))
	{
		return;
	}
	WriteCrown(LeavesChild, CrownOf({ Plant->GetStaticMesh() }));
	if (ShownStage >= LeavesFromStage)
	{
		LeavesChild->Activate();
	}
}
