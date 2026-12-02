#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/CargoCarrierVisualTestTypes.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameFramework/DefaultPawn.h"
#include "Ship/SKKBShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoHoldSpec, "SKKB.Delivery.CargoHold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	APawn* Owner = nullptr;
	APawn* OtherShip = nullptr;
	UCargoHoldComponent* Hold = nullptr;
	UCargoTypeDefinition* SpecialCargo = nullptr;
	UCargoTypeDefinition* UnslottedCargo = nullptr;
	const FDeliveryPlaceRef PlanetA = DeliveryTest::MakePlace(TEXT("PlanetA"));

	UCargoTypeDefinition* MakeCargoType(const FGameplayTag& SlotTag)
	{
		UCargoTypeDefinition* Type = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Type->SlotTag = SlotTag;
		return Type;
	}

	FDeliveryFact MakeFact(const FGameplayTag& Type, APawn* Ship, FOrderId OrderId) const
	{
		return MakeDeliveryFact(World, Type, Ship, OrderId, SpecialCargo, PlanetA);
	}

END_DEFINE_SPEC(FCargoHoldSpec)

void FCargoHoldSpec::Define()
{
	BeforeEach([this]()
	{
		SpecialCargo = MakeCargoType(DeliveryTags::CargoSlotSpecial);
		UnslottedCargo = MakeCargoType(DeliveryTags::CargoTypeSpecial);
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Owner = World ? World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity) : nullptr;
		OtherShip = World ? World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("owner"), Owner) && TestNotNull(TEXT("other ship"), OtherShip))
		{
			Hold = NewObject<UCargoHoldComponent>(Owner);
		}
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Owner = nullptr;
		OtherShip = nullptr;
		Hold = nullptr;
		SpecialCargo = nullptr;
		UnslottedCargo = nullptr;
	});

	It("holds one Cargo.Slot.Special item by default", [this]()
	{
		const TMap<FGameplayTag, int32>& Layout = GetDefault<UCargoHoldComponent>()->GetLayout();
		TestEqual(TEXT("slots"), Layout.Num(), 1);
		const int32* Capacity = Layout.Find(DeliveryTags::CargoSlotSpecial);
		if (TestNotNull(TEXT("special slot"), Capacity))
		{
			TestEqual(TEXT("capacity"), *Capacity, 1);
		}
		TestEqual(TEXT("instance layout"), Hold->GetLayout().Num(), 1);
	});

	It("accepts a type while its slot has room and refuses it when the slot is full", [this]()
	{
		TestTrue(TEXT("empty"), Hold->CanAccept(SpecialCargo));
		Hold->Load(SpecialCargo, FOrderId{ 1 }, PlanetA);
		TestFalse(TEXT("full"), Hold->CanAccept(SpecialCargo));
	});

	It("refuses a type whose slot is not in the layout, and a null type", [this]()
	{
		TestFalse(TEXT("unknown slot"), Hold->CanAccept(UnslottedCargo));
		TestFalse(TEXT("null type"), Hold->CanAccept(nullptr));
	});

	It("records the type and the order of a loaded item", [this]()
	{
		const FCargoItemId Id = Hold->Load(SpecialCargo, FOrderId{ 7 }, PlanetA);
		TestTrue(TEXT("valid id"), Id.IsValid());
		const FCargoItem* Item = Hold->FindItemOfOrder(FOrderId{ 7 });
		if (TestNotNull(TEXT("item"), Item))
		{
			TestTrue(TEXT("id"), Item->Id == Id);
			TestTrue(TEXT("type"), Item->Type == SpecialCargo);
			TestTrue(TEXT("order"), Item->OrderId == FOrderId{ 7 });
		}
		TestEqual(TEXT("items"), Hold->GetItems().Num(), 1);
	});

	It("unloads by order and refuses an unknown order", [this]()
	{
		Hold->Load(SpecialCargo, FOrderId{ 1 }, PlanetA);
		Hold->Load(UnslottedCargo, FOrderId{ 2 }, PlanetA);
		TestFalse(TEXT("unknown order"), Hold->Unload(FOrderId{ 3 }, ECargoDetachReason::Delivered, PlanetA));
		TestTrue(TEXT("unloaded"), Hold->Unload(FOrderId{ 1 }, ECargoDetachReason::Delivered, PlanetA));
		TestNull(TEXT("item gone"), Hold->FindItemOfOrder(FOrderId{ 1 }));
		TestNotNull(TEXT("other item kept"), Hold->FindItemOfOrder(FOrderId{ 2 }));
	});

	It("loads on a Cargo.PickedUp fact for its owner only", [this]()
	{
		Hold->HandleFact(MakeFact(DeliveryTags::CargoPickedUp, OtherShip, FOrderId{ 1 }));
		TestEqual(TEXT("other ship"), Hold->GetItems().Num(), 0);

		Hold->HandleFact(MakeFact(DeliveryTags::CargoPickedUp, Owner, FOrderId{ 2 }));
		const FCargoItem* Item = Hold->FindItemOfOrder(FOrderId{ 2 });
		if (TestNotNull(TEXT("owner item"), Item))
		{
			TestTrue(TEXT("type from the fact"), Item->Type == SpecialCargo);
		}
	});

	It("unloads on Cargo.Delivered and Cargo.Dropped facts for its owner", [this]()
	{
		Hold->Load(SpecialCargo, FOrderId{ 1 }, PlanetA);
		Hold->Load(SpecialCargo, FOrderId{ 2 }, PlanetA);
		Hold->HandleFact(MakeFact(DeliveryTags::CargoDelivered, OtherShip, FOrderId{ 1 }));
		TestNotNull(TEXT("other ship's delivery ignored"), Hold->FindItemOfOrder(FOrderId{ 1 }));

		Hold->HandleFact(MakeFact(DeliveryTags::CargoDelivered, Owner, FOrderId{ 1 }));
		Hold->HandleFact(MakeFact(DeliveryTags::CargoDropped, Owner, FOrderId{ 2 }));
		TestEqual(TEXT("items"), Hold->GetItems().Num(), 0);
	});

	It("unloads on a Cargo.Launched fact for its owner, and the later Cargo.Delivered is harmless", [this]()
	{
		UCargoCarrierVisualRecorder* Recorder = NewObject<UCargoCarrierVisualRecorder>(GetTransientPackage());
		Hold->SetVisual(TScriptInterface<ICargoCarrierVisual>(Recorder));
		Hold->Load(SpecialCargo, FOrderId{ 1 }, PlanetA);
		Hold->HandleFact(MakeFact(DeliveryTags::CargoLaunched, OtherShip, FOrderId{ 1 }));
		TestNotNull(TEXT("other ship's launch ignored"), Hold->FindItemOfOrder(FOrderId{ 1 }));

		Hold->HandleFact(MakeFact(DeliveryTags::CargoLaunched, Owner, FOrderId{ 1 }));
		TestEqual(TEXT("items"), Hold->GetItems().Num(), 0);
		TestTrue(TEXT("room for a new cargo"), Hold->CanAccept(SpecialCargo));
		if (TestEqual(TEXT("detached"), Recorder->DetachReasons.Num(), 1))
		{
			TestTrue(TEXT("launched"), Recorder->DetachReasons[0] == ECargoDetachReason::Launched);
		}

		Hold->HandleFact(MakeFact(DeliveryTags::CargoDelivered, Owner, FOrderId{ 1 }));
		TestEqual(TEXT("no second detach"), Recorder->DetachReasons.Num(), 1);
	});

	Describe("with a carrier visual", [this]()
	{
		It("attaches the loaded item", [this]()
		{
			UCargoCarrierVisualRecorder* Recorder = NewObject<UCargoCarrierVisualRecorder>(GetTransientPackage());
			Hold->SetVisual(TScriptInterface<ICargoCarrierVisual>(Recorder));
			const FCargoItemId Id = Hold->Load(SpecialCargo, FOrderId{ 4 }, PlanetA);
			if (TestEqual(TEXT("attached"), Recorder->Attached.Num(), 1))
			{
				TestTrue(TEXT("item id"), Recorder->Attached[0].Id == Id);
				TestTrue(TEXT("item type"), Recorder->Attached[0].Type == SpecialCargo);
				TestTrue(TEXT("item order"), Recorder->Attached[0].OrderId == FOrderId{ 4 });
			}
		});

		It("detaches exactly the unloaded item", [this]()
		{
			UCargoCarrierVisualRecorder* Recorder = NewObject<UCargoCarrierVisualRecorder>(GetTransientPackage());
			Hold->SetVisual(TScriptInterface<ICargoCarrierVisual>(Recorder));
			const FCargoItemId First = Hold->Load(SpecialCargo, FOrderId{ 1 }, PlanetA);
			Hold->Load(UnslottedCargo, FOrderId{ 2 }, PlanetA);
			Hold->Unload(FOrderId{ 1 }, ECargoDetachReason::Delivered, PlanetA);
			if (TestEqual(TEXT("detached"), Recorder->DetachedIds.Num(), 1))
			{
				TestEqual(TEXT("detached id"), Recorder->DetachedIds[0], First.Value);
			}
		});

		It("passes the fact's place and the delivered or dropped reason to the visual", [this]()
		{
			UCargoCarrierVisualRecorder* Recorder = NewObject<UCargoCarrierVisualRecorder>(GetTransientPackage());
			Hold->SetVisual(TScriptInterface<ICargoCarrierVisual>(Recorder));
			const FDeliveryPlaceRef PlanetB = DeliveryTest::MakePlace(TEXT("PlanetB"));
			Hold->HandleFact(MakeFact(DeliveryTags::CargoPickedUp, Owner, FOrderId{ 1 }));
			Hold->HandleFact(MakeFact(DeliveryTags::CargoPickedUp, Owner, FOrderId{ 2 }));
			Hold->HandleFact(MakeDeliveryFact(World, DeliveryTags::CargoDelivered, Owner, FOrderId{ 1 }, SpecialCargo, PlanetB));
			Hold->HandleFact(MakeFact(DeliveryTags::CargoDropped, Owner, FOrderId{ 2 }));
			if (TestEqual(TEXT("attached"), Recorder->AttachedAt.Num(), 2))
			{
				TestTrue(TEXT("pickup place"), Recorder->AttachedAt[0] == PlanetA);
			}
			if (TestEqual(TEXT("detached"), Recorder->DetachReasons.Num(), 2))
			{
				TestTrue(TEXT("delivered"), Recorder->DetachReasons[0] == ECargoDetachReason::Delivered);
				TestTrue(TEXT("delivery place"), Recorder->DetachedAt[0] == PlanetB);
				TestTrue(TEXT("dropped"), Recorder->DetachReasons[1] == ECargoDetachReason::Dropped);
			}
		});

		It("detaches nothing for an unknown order", [this]()
		{
			UCargoCarrierVisualRecorder* Recorder = NewObject<UCargoCarrierVisualRecorder>(GetTransientPackage());
			Hold->SetVisual(TScriptInterface<ICargoCarrierVisual>(Recorder));
			Hold->Unload(FOrderId{ 9 }, ECargoDetachReason::Delivered, PlanetA);
			TestEqual(TEXT("detached"), Recorder->DetachedIds.Num(), 0);
		});
	});

	It("loads and unloads without a visual", [this]()
	{
		Hold->Load(SpecialCargo, FOrderId{ 1 }, PlanetA);
		TestTrue(TEXT("unloaded"), Hold->Unload(FOrderId{ 1 }, ECargoDetachReason::Dropped, PlanetA));
	});

	Describe("on its ship's reset", [this]()
	{
		It("returns each held order to Offered and ends empty", [this]()
		{
			World->InitializeActorsForPlay(FURL());
			ASKKBGameState* GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("game state"), GameState))
			{
				return;
			}
			World->SetGameState(GameState);
			ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
			if (!TestNotNull(TEXT("ship"), Ship) || !TestNotNull(TEXT("hold"), Ship->GetCargoHold()))
			{
				return;
			}
			Ship->DispatchBeginPlay();

			UOrderBoardComponent* Board = GameState->GetOrderBoard();
			const FOrderId Id = Board->Add(SpecialCargo, DeliveryTest::MakePlace(TEXT("PlanetA")),
				DeliveryTest::MakeShipArrival(TEXT("PlanetB")));
			Board->TryPickup(Id, Ship);
			TestNotNull(TEXT("loaded by the pickup fact"), Ship->GetCargoHold()->FindItemOfOrder(Id));

			Ship->OnReset.Broadcast();
			const UDeliveryOrder* Order = Board->FindOrder(Id);
			if (TestNotNull(TEXT("order"), Order))
			{
				TestEqual(TEXT("state"), static_cast<int32>(Order->GetState()), static_cast<int32>(EOrderState::Offered));
			}
			TestEqual(TEXT("items"), Ship->GetCargoHold()->GetItems().Num(), 0);
		});
	});
}

#endif
