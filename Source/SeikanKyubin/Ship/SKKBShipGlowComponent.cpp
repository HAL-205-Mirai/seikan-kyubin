#include "Ship/SKKBShipGlowComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"

TConstArrayView<SKKBShipGlow::FSlot> SKKBShipGlow::GetSlots()
{
	// The hull's three slots, then the dish's. A mesh's slot names are what the models carry (the scout import, #51).
	static const FSlot Slots[] =
	{
		{ ESKKBShipPart::Hull, FName(TEXT("M_Thruster")), &USKKBShipTuning::GlowThrusterIntensity },
		{ ESKKBShipPart::Hull, FName(TEXT("M_NoseLens")), &USKKBShipTuning::GlowNoseLensIntensity },
		{ ESKKBShipPart::Hull, FName(TEXT("M_CanopyGlass")), &USKKBShipTuning::GlowCanopyIntensity },
		{ ESKKBShipPart::Dish, FName(TEXT("M_FeedBall")), &USKKBShipTuning::GlowFeedBallIntensity },
	};
	return TConstArrayView<FSlot>(Slots, UE_ARRAY_COUNT(Slots));
}

void USKKBShipGlowComponent::ApplyGlow()
{
	// A CDO, an archetype or a CDO's subobject has no ship around it and no game to light: no material calls at all.
	if (IsTemplate())
	{
		return;
	}

	// Only a game-world instance: the instances live in OverrideMaterials, which is serialized, and construction
	// also runs in the editor, so an actor placed in a map would save them. The editor viewport shows the material
	// instances' own preview Intensity instead.
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	const USKKBShipTuning* Numbers = Ship ? Ship->GetShipNumbers() : nullptr;
	if (!Numbers)
	{
		return;
	}

	// A part's glow slots share its component, so apply each component once: a mesh change rebuilds it once.
	TArray<UStaticMeshComponent*> Components;
	for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
	{
		UStaticMeshComponent* Component = Ship->GetPartComponent(Slot.Part);
		if (!Component || Components.Contains(Component))
		{
			continue;
		}
		Components.Add(Component);
		ApplyToPart(*Ship, *Numbers, *Component);
	}
}

UMaterialInstanceDynamic* USKKBShipGlowComponent::GetGlowMaterial(const FName SlotName) const
{
	for (const FSKKBShipGlowRecord& Record : Records)
	{
		if (Record.SlotName == SlotName)
		{
			return Record.Material.Get();
		}
	}
	return nullptr;
}

void USKKBShipGlowComponent::ApplyToPart(const ASKKBShipPawn& Ship, const USKKBShipTuning& Numbers,
	UStaticMeshComponent& Component)
{
	UStaticMesh* Mesh = Component.GetStaticMesh();

	// An instance is stale when anything it was made from has changed: the mesh, the slot's index or material, or
	// the component's material on that index.
	bool bRebuild = false;
	for (const FSKKBShipGlowRecord& Record : Records)
	{
		if (Record.Component.Get() != &Component)
		{
			continue;
		}
		if (!Mesh || Record.Mesh.Get() != Mesh)
		{
			bRebuild = true;
			break;
		}
		const int32 Index = Mesh->GetMaterialIndex(Record.SlotName);
		if (Index != Record.SlotIndex
			|| Mesh->GetMaterial(Index) != Record.SourceMaterial.Get()
			|| Component.GetMaterial(Record.SlotIndex) != Record.Material.Get())
		{
			bRebuild = true;
			break;
		}
	}

	// And every glow slot the mesh has needs an instance this component made.
	if (!bRebuild && Mesh)
	{
		for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
		{
			if (Ship.GetPartComponent(Slot.Part) != &Component)
			{
				continue;
			}
			if (Mesh->GetMaterialIndex(Slot.SlotName) != INDEX_NONE && !FindRecord(Component, Slot.SlotName))
			{
				bRebuild = true;
				break;
			}
		}
	}

	if (bRebuild)
	{
		RebuildPart(Ship, Component);
	}

	for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
	{
		if (Ship.GetPartComponent(Slot.Part) != &Component)
		{
			continue;
		}
		if (const FSKKBShipGlowRecord* Record = FindRecord(Component, Slot.SlotName))
		{
			Record->Material->SetScalarParameterValue(SKKBShipGlow::IntensityParam, Numbers.*(Slot.Intensity));
		}
	}
}

void USKKBShipGlowComponent::RebuildPart(const ASKKBShipPawn& Ship, UStaticMeshComponent& Component)
{
	// Keep the non-null overrides this component did not make: they belong to the game, not to the glow. Read the
	// array, never write it: MeshComponent.h says a direct write races the garbage collector and the render thread.
	TArray<TPair<int32, TObjectPtr<UMaterialInterface>>> Kept;
	for (int32 Index = 0; Index < Component.OverrideMaterials.Num(); ++Index)
	{
		UMaterialInterface* Material = Component.OverrideMaterials[Index].Get();
		if (Material && !IsOwnedMaterial(Component, Material))
		{
			Kept.Emplace(Index, Material);
		}
	}

	UStaticMesh* Mesh = Component.GetStaticMesh();
	const int32 SlotCount = Mesh ? Mesh->GetStaticMaterials().Num() : 0;

	// Empty, not SetMaterial(i, nullptr): the latter leaves the array long, and an override array longer than the
	// mesh trips the renderer's extra-materials check. Per-slot overlay materials clear with it; ship parts use none.
	Component.EmptyOverrideMaterials();
	for (const TPair<int32, TObjectPtr<UMaterialInterface>>& Entry : Kept)
	{
		if (Entry.Key < SlotCount)
		{
			Component.SetMaterial(Entry.Key, Entry.Value);
		}
	}

	DropRecords(Component);

	if (!Mesh)
	{
		return;
	}

	for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
	{
		if (Ship.GetPartComponent(Slot.Part) != &Component)
		{
			continue;
		}
		const int32 Index = Mesh->GetMaterialIndex(Slot.SlotName);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		// The mesh's own material, never the component's current one: the one-argument CreateDynamicMaterialInstance
		// would return the instance already installed on the index instead of making one from the slot.
		UMaterialInterface* Source = Mesh->GetMaterial(Index);
		if (!Source)
		{
			continue;
		}
		UMaterialInstanceDynamic* Material = Component.CreateDynamicMaterialInstance(Index, Source);
		if (!Material)
		{
			continue;
		}
		FSKKBShipGlowRecord& Record = Records.AddDefaulted_GetRef();
		Record.Component = &Component;
		Record.Mesh = Mesh;
		Record.Material = Material;
		Record.SourceMaterial = Source;
		Record.SlotName = Slot.SlotName;
		Record.SlotIndex = Index;
	}
}

const FSKKBShipGlowRecord* USKKBShipGlowComponent::FindRecord(const UStaticMeshComponent& Component,
	const FName SlotName) const
{
	for (const FSKKBShipGlowRecord& Record : Records)
	{
		if (Record.Component.Get() == &Component && Record.SlotName == SlotName)
		{
			return &Record;
		}
	}
	return nullptr;
}

bool USKKBShipGlowComponent::IsOwnedMaterial(const UStaticMeshComponent& Component,
	const UMaterialInterface* Material) const
{
	for (const FSKKBShipGlowRecord& Record : Records)
	{
		if (Record.Component.Get() == &Component && Record.Material.Get() == Material)
		{
			return true;
		}
	}
	return false;
}

void USKKBShipGlowComponent::DropRecords(const UStaticMeshComponent& Component)
{
	Records.RemoveAll([&Component](const FSKKBShipGlowRecord& Record)
	{
		return Record.Component.Get() == &Component;
	});
}
