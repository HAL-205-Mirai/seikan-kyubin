#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Ship/CarriedCargoVisualComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCarriedCargoVisualSpec, "SKKB.Delivery.CarriedCargoVisual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AActor* Carrier = nullptr;
	UCarriedCargoVisualComponent* Visual = nullptr;
	UCargoTypeDefinition* CubeCargo = nullptr;

	FCargoItem MakeItem(int32 ItemValue, const UCargoTypeDefinition* Type) const
	{
		FCargoItem Item;
		Item.Id = FCargoItemId{ ItemValue };
		Item.Type = Type;
		return Item;
	}

	TArray<UStaticMeshComponent*> GetMeshComponents() const
	{
		TArray<UStaticMeshComponent*> Meshes;
		Carrier->GetComponents<UStaticMeshComponent>(Meshes);
		return Meshes;
	}

END_DEFINE_SPEC(FCarriedCargoVisualSpec)

void FCarriedCargoVisualSpec::Define()
{
	BeforeEach([this]()
	{
		CubeCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		CubeCargo->Look.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		CubeCargo->Look.RelativeOffset = FVector(0.0, 0.0, 200.0);
		CubeCargo->Look.Scale = FVector(2.0, 2.0, 2.0);

		World = UWorld::CreateWorld(EWorldType::Game, false);
		Carrier = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("carrier"), Carrier))
		{
			USceneComponent* Root = NewObject<USceneComponent>(Carrier);
			Carrier->SetRootComponent(Root);
			Root->RegisterComponent();
			Visual = NewObject<UCarriedCargoVisualComponent>(Carrier);
			Visual->RegisterComponent();
		}
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Carrier = nullptr;
		Visual = nullptr;
		CubeCargo = nullptr;
	});

	It("creates one mesh component with the Look's mesh, offset and scale and no collision", [this]()
	{
		Visual->AttachCargo(MakeItem(1, CubeCargo));
		const TArray<UStaticMeshComponent*> Meshes = GetMeshComponents();
		if (TestEqual(TEXT("mesh components"), Meshes.Num(), 1))
		{
			TestEqual(TEXT("mesh"), Meshes[0]->GetStaticMesh() ? Meshes[0]->GetStaticMesh()->GetPathName() : FString(),
				FString(TEXT("/Engine/BasicShapes/Cube.Cube")));
			TestTrue(TEXT("relative location"), Meshes[0]->GetRelativeLocation().Equals(FVector(0.0, 0.0, 200.0)));
			TestTrue(TEXT("relative scale"), Meshes[0]->GetRelativeScale3D().Equals(FVector(2.0, 2.0, 2.0)));
			TestEqual(TEXT("collision"), static_cast<int32>(Meshes[0]->GetCollisionEnabled()),
				static_cast<int32>(ECollisionEnabled::NoCollision));
			TestFalse(TEXT("overlap events"), Meshes[0]->GetGenerateOverlapEvents());
		}
	});

	It("creates nothing for a null type or an empty mesh", [this]()
	{
		Visual->AttachCargo(MakeItem(1, nullptr));
		UCargoTypeDefinition* NoMesh = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Visual->AttachCargo(MakeItem(2, NoMesh));
		TestEqual(TEXT("mesh components"), GetMeshComponents().Num(), 0);
	});

	It("removes the mesh component on detach", [this]()
	{
		Visual->AttachCargo(MakeItem(1, CubeCargo));
		Visual->DetachCargo(FCargoItemId{ 1 });
		TestEqual(TEXT("mesh components"), GetMeshComponents().Num(), 0);
	});

	It("gives each item its own component and detaches only the named one", [this]()
	{
		Visual->AttachCargo(MakeItem(1, CubeCargo));
		Visual->AttachCargo(MakeItem(2, CubeCargo));
		TestEqual(TEXT("two components"), GetMeshComponents().Num(), 2);
		Visual->DetachCargo(FCargoItemId{ 1 });
		TestEqual(TEXT("one left"), GetMeshComponents().Num(), 1);
		Visual->DetachCargo(FCargoItemId{ 3 });
		TestEqual(TEXT("unknown id keeps it"), GetMeshComponents().Num(), 1);
	});
}

#endif
