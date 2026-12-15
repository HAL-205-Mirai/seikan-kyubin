#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Delivery/Ship/CarriedCargoVisualComponent.h"
#include "Delivery/Tests/CarriedCargoEffectTestTypes.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCarriedCargoVisualSpec, "SKKB.Delivery.CarriedCargoVisual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AActor* Carrier = nullptr;
	UCarriedCargoVisualComponent* Visual = nullptr;
	UCargoTypeDefinition* CubeCargo = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	const FDeliveryPlaceRef PlanetPlace = DeliveryTest::MakePlace(TEXT("planet-0"));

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

	/** The ship's live cube meshes: the ship has static meshes of its own. */
	TArray<UStaticMeshComponent*> GetShipCargoMeshes() const
	{
		TArray<UStaticMeshComponent*> Meshes;
		Ship->GetComponents<UStaticMeshComponent>(Meshes);
		return Meshes.FilterByPredicate([](const UStaticMeshComponent* Mesh)
		{
			return IsValid(Mesh) && Mesh->GetStaticMesh()
				&& Mesh->GetStaticMesh()->GetPathName() == TEXT("/Engine/BasicShapes/Cube.Cube");
		});
	}

	/** A system named like DeliveryTest::MakePlace's, with planet-0 below the origin. */
	void SpawnStellarSystem() const
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(World, PlanetPlace.SystemId);
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();
		const FTransform Where(FVector(0.0, 0.0, -5000.0));
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Where);
		System->Definition = Definition;
		System->FinishSpawning(Where);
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
		Ship = nullptr;
	});

	It("creates one mesh component with the Look's mesh, offset and scale and no collision", [this]()
	{
		Visual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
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
		Visual->AttachCargo(MakeItem(1, nullptr), PlanetPlace);
		UCargoTypeDefinition* NoMesh = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Visual->AttachCargo(MakeItem(2, NoMesh), PlanetPlace);
		TestEqual(TEXT("mesh components"), GetMeshComponents().Num(), 0);
	});

	It("draws a withdrawn mesh into the carrier's centre, slow first, and removes it after WithdrawAbsorbS", [this]()
	{
		Visual->WithdrawAbsorbS = 0.4f;
		Visual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
		Visual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Withdrawn, PlanetPlace);
		TArray<UStaticMeshComponent*> Meshes = GetMeshComponents();
		if (!TestEqual(TEXT("kept while it shrinks"), Meshes.Num(), 1))
		{
			return;
		}
		TestEqual(TEXT("withdrawing"), Visual->GetWithdrawingCount(), 1);

		Visual->AdvanceWithdrawals(0.2f);
		const FVector HalfWayLocation = Meshes[0]->GetRelativeLocation();
		const FVector HalfWayScale = Meshes[0]->GetRelativeScale3D();
		TestTrue(*FString::Printf(TEXT("closer to the centre half way: %s"), *HalfWayLocation.ToString()), HalfWayLocation.Z < 200.0);
		TestTrue(TEXT("more than half the way left half way"), HalfWayLocation.Z > 100.0);
		TestTrue(*FString::Printf(TEXT("smaller half way: %s"), *HalfWayScale.ToString()), HalfWayScale.X < 2.0 && HalfWayScale.X > 0.0);

		Visual->AdvanceWithdrawals(0.25f);
		TestEqual(TEXT("removed at the end"), GetMeshComponents().Num(), 0);
		TestEqual(TEXT("withdrawing after the end"), Visual->GetWithdrawingCount(), 0);
	});

	It("removes the mesh component on detach", [this]()
	{
		Visual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
		Visual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Delivered, PlanetPlace);
		TestEqual(TEXT("mesh components"), GetMeshComponents().Num(), 0);
	});

	It("gives each item its own component and detaches only the named one", [this]()
	{
		Visual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
		Visual->AttachCargo(MakeItem(2, CubeCargo), PlanetPlace);
		TestEqual(TEXT("two components"), GetMeshComponents().Num(), 2);
		Visual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Dropped, PlanetPlace);
		TestEqual(TEXT("one left"), GetMeshComponents().Num(), 1);
		Visual->DetachCargo(FCargoItemId{ 3 }, ECargoDetachReason::Delivered, PlanetPlace);
		TestEqual(TEXT("unknown id keeps it"), GetMeshComponents().Num(), 1);
	});

	Describe("on a ship with a handover motion and the place's planet", [this]()
	{
		BeforeEach([this]()
		{
			World->InitializeActorsForPlay(FURL());
			SpawnStellarSystem();
			// A bare ship has no collision sphere, so planet contact logs this; the spec does not use contact.
			AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
			Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
			if (TestNotNull(TEXT("ship"), Ship))
			{
				Ship->DispatchBeginPlay();
			}
		});

		It("destroys a delivered mesh at once when the type has no delivery motion", [this]()
		{
			if (!Ship)
			{
				return;
			}
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
			Ship->CarriedCargoVisual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Delivered, PlanetPlace);
			TestEqual(TEXT("cargo meshes"), GetShipCargoMeshes().Num(), 0);
			TestFalse(TEXT("motion playing"), Ship->CargoHandoverMotion->IsPlaying());
		});

		It("hands a delivered mesh to the delivery motion", [this]()
		{
			if (!Ship)
			{
				return;
			}
			CubeCargo->DeliveryMotion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
			Ship->CarriedCargoVisual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Delivered, PlanetPlace);
			TestEqual(TEXT("cargo meshes"), GetShipCargoMeshes().Num(), 1);
			TestTrue(TEXT("motion playing"), Ship->CargoHandoverMotion->IsPlaying());
		});

		It("ends the effect of a mesh it hands to the delivery motion", [this]()
		{
			if (!Ship)
			{
				return;
			}
			URecordingCarriedCargoEffect::Begun.Reset();
			CubeCargo->Look.Effect = NewObject<URecordingCarriedCargoEffect>(CubeCargo);
			CubeCargo->DeliveryMotion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
			Ship->CarriedCargoVisual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Delivered, PlanetPlace);
			TestTrue(TEXT("motion playing"), Ship->CargoHandoverMotion->IsPlaying());
			if (TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
			{
				TestEqual(TEXT("end calls"), URecordingCarriedCargoEffect::Begun[0]->EndCalls, 1);
			}
			URecordingCarriedCargoEffect::Begun.Reset();
		});

		It("plays the pickup motion on attach, and a drop cancels it and destroys the mesh", [this]()
		{
			if (!Ship)
			{
				return;
			}
			CubeCargo->PickupMotion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
			TestTrue(TEXT("motion playing"), Ship->CargoHandoverMotion->IsPlaying());
			Ship->CarriedCargoVisual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Dropped, PlanetPlace);
			TestFalse(TEXT("motion cancelled"), Ship->CargoHandoverMotion->IsPlaying());
			TestEqual(TEXT("cargo meshes"), GetShipCargoMeshes().Num(), 0);
		});

		It("destroys a launched mesh at once without the delivery motion in a world without a cargo shot visual, and cancels the pickup motion", [this]()
		{
			if (!Ship)
			{
				return;
			}
			CubeCargo->PickupMotion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
			CubeCargo->DeliveryMotion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
			TestTrue(TEXT("pickup motion playing"), Ship->CargoHandoverMotion->IsPlaying());
			Ship->CarriedCargoVisual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Launched, PlanetPlace);
			TestFalse(TEXT("no motion"), Ship->CargoHandoverMotion->IsPlaying());
			TestEqual(TEXT("cargo meshes"), GetShipCargoMeshes().Num(), 0);
		});

		It("lights the cargo on the ship model's lighting channels", [this]()
		{
			if (!Ship)
			{
				return;
			}
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), PlanetPlace);
			const TArray<UStaticMeshComponent*> Meshes = GetShipCargoMeshes();
			if (TestEqual(TEXT("cargo meshes"), Meshes.Num(), 1))
			{
				const FLightingChannels& Cargo = Meshes[0]->LightingChannels;
				const FLightingChannels& Model = Ship->GetShipModel()->LightingChannels;
				TestTrue(TEXT("the ship's own light channel"), static_cast<bool>(Cargo.bChannel1));
				TestTrue(TEXT("the model's channels"),
					Cargo.bChannel0 == Model.bChannel0 && Cargo.bChannel1 == Model.bChannel1 && Cargo.bChannel2 == Model.bChannel2);
			}
		});

		It("plays no motion when the place's planet is not found", [this]()
		{
			if (!Ship)
			{
				return;
			}
			CubeCargo->PickupMotion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
			Ship->CarriedCargoVisual->AttachCargo(MakeItem(1, CubeCargo), DeliveryTest::MakePlace(TEXT("planet-9")));
			TestFalse(TEXT("motion playing"), Ship->CargoHandoverMotion->IsPlaying());
			TestEqual(TEXT("cargo meshes"), GetShipCargoMeshes().Num(), 1);
		});
	});
}

#endif
