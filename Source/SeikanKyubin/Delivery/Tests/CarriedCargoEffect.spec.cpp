#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Ship/CarriedCargoVisualComponent.h"
#include "Delivery/Tests/CarriedCargoEffectTestTypes.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/Actor.h"
#include "GameRound/GameRoundClockComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Ship/SKKBShipPawn.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCarriedCargoEffectSpec, "SKKB.Delivery.CarriedCargoEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AActor* Carrier = nullptr;
	UCarriedCargoVisualComponent* Visual = nullptr;
	UCargoTypeDefinition* EffectCargo = nullptr;
	URecordingCarriedCargoEffect* Template = nullptr;
	const FDeliveryPlaceRef Place = DeliveryTest::MakePlace(TEXT("planet-0"));

	FCargoItem MakeItem(int32 ItemValue, const UCargoTypeDefinition* Type) const
	{
		FCargoItem Item;
		Item.Id = FCargoItemId{ ItemValue };
		Item.Type = Type;
		return Item;
	}

	UStaticMeshComponent* GetOnlyMesh() const
	{
		TArray<UStaticMeshComponent*> Meshes;
		Carrier->GetComponents<UStaticMeshComponent>(Meshes);
		return Meshes.Num() == 1 ? Meshes[0] : nullptr;
	}

END_DEFINE_SPEC(FCarriedCargoEffectSpec)

void FCarriedCargoEffectSpec::Define()
{
	BeforeEach([this]()
	{
		URecordingCarriedCargoEffect::Begun.Reset();
		EffectCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		EffectCargo->Look.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		Template = NewObject<URecordingCarriedCargoEffect>(EffectCargo);
		EffectCargo->Look.Effect = Template;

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
		EffectCargo = nullptr;
		Template = nullptr;
		URecordingCarriedCargoEffect::Begun.Reset();
	});

	It("gives each carried item its own copy of the type's effect", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		Visual->AttachCargo(MakeItem(2, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 2))
		{
			return;
		}
		const URecordingCarriedCargoEffect* First = URecordingCarriedCargoEffect::Begun[0].Get();
		const URecordingCarriedCargoEffect* Second = URecordingCarriedCargoEffect::Begun[1].Get();
		TestTrue(TEXT("first is not the template"), First && First != Template);
		TestTrue(TEXT("second is not the template"), Second && Second != Template);
		TestTrue(TEXT("copies differ"), First != Second);
		TestEqual(TEXT("template never begun"), Template->BeginCalls, 0);
	});

	It("begins the effect with the item's body mesh", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		UStaticMeshComponent* Body = GetOnlyMesh();
		if (TestNotNull(TEXT("body"), Body) && TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			TestEqual(TEXT("begin calls"), URecordingCarriedCargoEffect::Begun[0]->BeginCalls, 1);
			TestTrue(TEXT("body"), URecordingCarriedCargoEffect::Begun[0]->BeganBody.Get() == Body);
		}
	});

	It("advances every effect once per tick with the delta, the ship's pose and its speed, without a carry motion", [this]()
	{
		const FVector ShipLocation(100.0, 200.0, 300.0);
		Carrier->SetActorLocationAndRotation(ShipLocation, FRotator(0.0, 90.0, 0.0));
		Carrier->GetRootComponent()->ComponentVelocity = FVector(300.0, 400.0, 0.0);
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		Visual->AttachCargo(MakeItem(2, EffectCargo), Place);
		static_cast<UActorComponent*>(Visual)->TickComponent(0.25f, LEVELTICK_All, nullptr);
		TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 2);
		for (const TWeakObjectPtr<URecordingCarriedCargoEffect>& Effect : URecordingCarriedCargoEffect::Begun)
		{
			TestEqual(TEXT("advance calls"), Effect->AdvanceCalls, 1);
			TestEqual(TEXT("delta"), Effect->LastDeltaS, 0.25f);
			TestTrue(TEXT("forward"), Effect->LastFrame.ShipForward.Equals(FVector::RightVector, 1e-4));
			TestTrue(TEXT("location"), Effect->LastFrame.ShipLocation.Equals(ShipLocation, 1e-3));
			TestEqual(TEXT("speed"), Effect->LastFrame.ShipSpeedCmS, 500.f, 1e-2f);
		}
	});

	It("writes the ship's pose and its share of the full speed, at most 1, to a Niagara child", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		URecordingCarriedCargoEffect* Effect = URecordingCarriedCargoEffect::Begun[0].Get();
		Effect->FullSpeedCmS = 1000.f;
		const UNiagaraComponent* Child = Effect->AddInactiveNiagara(NewObject<UNiagaraSystem>(GetTransientPackage()));
		if (!TestNotNull(TEXT("niagara child"), Child))
		{
			return;
		}
		Effect->Advance(0.1f, { FVector(100.0, 200.0, 300.0), FVector::RightVector, 500.f });
		TestEqual(TEXT("half speed"), SKKBNiagaraTest::FloatParam(Child, CarriedCargoFxParams::Speed01), 0.5f);
		// A system without a position parameter of that name takes the location as a vector.
		TestTrue(TEXT("location"), SKKBNiagaraTest::VectorParam(Child, CarriedCargoFxParams::ShipLocation).Equals(FVector3f(100.f, 200.f, 300.f)));
		TestTrue(TEXT("forward"), SKKBNiagaraTest::VectorParam(Child, CarriedCargoFxParams::ShipForward).Equals(FVector3f::RightVector));
		Effect->Advance(0.1f, { FVector::ZeroVector, FVector::ForwardVector, 5000.f });
		TestEqual(TEXT("over the full speed"), SKKBNiagaraTest::FloatParam(Child, CarriedCargoFxParams::Speed01), 1.f);
	});

	It("is at no speed when the ship rests and the full speed is 0", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		URecordingCarriedCargoEffect* Effect = URecordingCarriedCargoEffect::Begun[0].Get();
		Effect->FullSpeedCmS = 0.f;
		const UNiagaraComponent* Child = Effect->AddInactiveNiagara(NewObject<UNiagaraSystem>(GetTransientPackage()));
		if (!TestNotNull(TEXT("niagara child"), Child))
		{
			return;
		}
		Effect->Advance(0.1f, { FVector::ZeroVector, FVector::ForwardVector, 0.f });
		TestEqual(TEXT("speed"), SKKBNiagaraTest::FloatParam(Child, CarriedCargoFxParams::Speed01), 0.f);
	});

	It("gives a Niagara child added while carried the body's lighting channels and the latest pose and speed", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		URecordingCarriedCargoEffect* Effect = URecordingCarriedCargoEffect::Begun[0].Get();
		Effect->FullSpeedCmS = 1000.f;
		Effect->BeganBody->SetLightingChannels(false, true, true);
		Effect->Advance(0.1f, { FVector(100.0, 200.0, 300.0), FVector::RightVector, 500.f });
		const UNiagaraComponent* Child = Effect->AddInactiveNiagara(NewObject<UNiagaraSystem>(GetTransientPackage()));
		if (!TestNotNull(TEXT("niagara child"), Child))
		{
			return;
		}
		TestFalse(TEXT("channel 0"), Child->LightingChannels.bChannel0);
		TestTrue(TEXT("channel 1"), Child->LightingChannels.bChannel1);
		TestTrue(TEXT("channel 2"), Child->LightingChannels.bChannel2);
		TestEqual(TEXT("speed"), SKKBNiagaraTest::FloatParam(Child, CarriedCargoFxParams::Speed01), 0.5f);
		TestTrue(TEXT("location"), SKKBNiagaraTest::VectorParam(Child, CarriedCargoFxParams::ShipLocation).Equals(FVector3f(100.f, 200.f, 300.f)));
		TestTrue(TEXT("forward"), SKKBNiagaraTest::VectorParam(Child, CarriedCargoFxParams::ShipForward).Equals(FVector3f::RightVector));
	});

	It("deactivates its Niagara children at the end", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		URecordingCarriedCargoEffect* Effect = URecordingCarriedCargoEffect::Begun[0].Get();
		UNiagaraComponent* Child = Effect->AddInactiveNiagara(NewObject<UNiagaraSystem>(GetTransientPackage()));
		if (!TestNotNull(TEXT("niagara child"), Child))
		{
			return;
		}
		// Niagara never activates without a renderer, so the flag is set by hand.
		Child->SetActiveFlag(true);
		Effect->End();
		TestFalse(TEXT("active"), Child->IsActive());
	});

	It("ends the effect exactly once for every detach reason", [this]()
	{
		const TArray<ECargoDetachReason> Reasons = {
			ECargoDetachReason::Dropped, ECargoDetachReason::Launched, ECargoDetachReason::Withdrawn, ECargoDetachReason::Delivered };
		for (const ECargoDetachReason Reason : Reasons)
		{
			URecordingCarriedCargoEffect::Begun.Reset();
			Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
			Visual->DetachCargo(FCargoItemId{ 1 }, Reason, Place);
			if (TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
			{
				TestEqual(*FString::Printf(TEXT("end calls, reason %d"), static_cast<int32>(Reason)),
					URecordingCarriedCargoEffect::Begun[0]->EndCalls, 1);
			}
		}
	});

	It("ends the effect of a replaced item", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 2))
		{
			TestEqual(TEXT("old end calls"), URecordingCarriedCargoEffect::Begun[0]->EndCalls, 1);
			TestEqual(TEXT("new end calls"), URecordingCarriedCargoEffect::Begun[1]->EndCalls, 0);
		}
	});

	It("ends the effects of the items still carried at EndPlay", [this]()
	{
		Carrier->DispatchBeginPlay();
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		Visual->AttachCargo(MakeItem(2, EffectCargo), Place);
		Visual->DestroyComponent();
		if (TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 2))
		{
			TestEqual(TEXT("first end calls"), URecordingCarriedCargoEffect::Begun[0]->EndCalls, 1);
			TestEqual(TEXT("second end calls"), URecordingCarriedCargoEffect::Begun[1]->EndCalls, 1);
		}
	});

	It("leaves no attached child alive when a body is destroyed through the Look helper", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		UStaticMeshComponent* Body = GetOnlyMesh();
		if (!TestNotNull(TEXT("body"), Body) || !TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		const TWeakObjectPtr<USceneComponent> Child = URecordingCarriedCargoEffect::Begun[0]->Child;
		TestTrue(TEXT("child alive before"), IsValid(Child.Get()));
		FCarriedCargoLook::DestroyMeshComponent(Body);
		TestFalse(TEXT("child alive after"), IsValid(Child.Get()));
		TestFalse(TEXT("body alive after"), IsValid(Body));
	});

	It("leaves no child alive after a detach", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		const TWeakObjectPtr<USceneComponent> Child = URecordingCarriedCargoEffect::Begun[0]->Child;
		Visual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Dropped, Place);
		TestFalse(TEXT("child alive after"), IsValid(Child.Get()));
	});

	It("ticks a Niagara child last, after the cargo mesh is placed", [this]()
	{
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		if (!TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 1))
		{
			return;
		}
		const UNiagaraComponent* Child = URecordingCarriedCargoEffect::Begun[0]->AddInactiveNiagara(
			NewObject<UNiagaraSystem>(GetTransientPackage()));
		if (TestNotNull(TEXT("niagara child"), Child))
		{
			TestTrue(TEXT("tick behavior"), Child->GetTickBehavior() == ENiagaraTickBehavior::ForceTickLast);
		}
	});

	It("carries a type with no effect as before", [this]()
	{
		EffectCargo->Look.Effect = nullptr;
		Visual->AttachCargo(MakeItem(1, EffectCargo), Place);
		Visual->AdvanceEffects(0.1f);
		TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 0);
		TestNotNull(TEXT("body"), GetOnlyMesh());
		Visual->DetachCargo(FCargoItemId{ 1 }, ECargoDetachReason::Delivered, Place);
		TestNull(TEXT("body after detach"), GetOnlyMesh());
	});
}

BEGIN_DEFINE_SPEC(FCarriedCargoEffectPickupSpec, "SKKB.Delivery.CarriedCargoEffect.Pickup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;

END_DEFINE_SPEC(FCarriedCargoEffectPickupSpec)

void FCarriedCargoEffectPickupSpec::Define()
{
	BeforeEach([this]()
	{
		URecordingCarriedCargoEffect::Begun.Reset();
		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		// A bare ship has no collision sphere, so planet contact logs this; the spec does not use contact.
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		// The ship's hold subscribes to the delivery facts last, and a multicast delegate calls its last subscriber first.
		GameState->DispatchBeginPlay();
		if (TestNotNull(TEXT("ship"), Ship))
		{
			Ship->DispatchBeginPlay();
		}
		GameState->GetGameRoundClock()->BeginRoundForTest(true, 0.f);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		GameState = nullptr;
		Ship = nullptr;
		URecordingCarriedCargoEffect::Begun.Reset();
	});

	It("begins the effect with the order's own rule, already reset when the order is picked up again", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		SeedCargo->Look.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
		SeedCargo->Look.Effect = NewObject<URecordingCarriedCargoEffect>(SeedCargo);
		USeedRule* Template = NewObject<USeedRule>(SeedCargo);
		Template->RequiredCargoCount = 1;
		SeedCargo->RuleTemplate = Template;

		UOrderBoardComponent* Board = GameState->GetOrderBoard();
		const FOrderId Id = Board->Add(SeedCargo, DeliveryTest::MakePlace(TEXT("PlanetA")), DeliveryTest::MakeShipArrival(TEXT("planet-0")));
		UCargoRule* Rule = Board->FindOrder(Id)->GetRule();
		TestTrue(TEXT("picked up"), Board->TryPickup(Id, Ship));
		Rule->NotifyCargoReceived();
		TestTrue(TEXT("the rule is met"), Rule->CanDeliver());
		TestTrue(TEXT("dropped"), Board->ReturnToOffered(Id, Ship));
		TestTrue(TEXT("picked up again"), Board->TryPickup(Id, Ship));

		if (TestEqual(TEXT("effects begun"), URecordingCarriedCargoEffect::Begun.Num(), 2))
		{
			TestTrue(TEXT("the order's rule"), URecordingCarriedCargoEffect::Begun[1]->BeganRule.Get() == Rule);
			TestFalse(TEXT("met at the second begin"), URecordingCarriedCargoEffect::Begun[1]->bCouldDeliverAtBegin);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
