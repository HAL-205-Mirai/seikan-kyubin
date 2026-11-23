#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Ship/CargoHoldComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/DeliverySite.h"
#include "GameFramework/DefaultPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDeliverySiteSpec, "SKKB.Delivery.Site",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	DeliveryTest::FRound Round;
	APawn* Ship = nullptr;
	TArray<FDeliveryFact> Facts;

	const FDeliveryPlaceRef PickupPlace = DeliveryTest::MakePlace(TEXT("PlanetA"));
	const FDeliveryPlaceRef DropoffPlace = DeliveryTest::MakePlace(TEXT("PlanetB"));
	const FVector SiteCentre = FVector(1000.0, 0.0, 0.0);
	const float SiteRadiusCm = 100.f;

	FOrderId AddOrder()
	{
		return Round.Board->Add(nullptr, PickupPlace,DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId));
	}

	ADeliverySite* SpawnSite(EDeliverySitePurpose Purpose, FOrderId OrderId)
	{
		ADeliverySite* Site = World->SpawnActor<ADeliverySite>(ADeliverySite::StaticClass(), FTransform(SiteCentre));
		if (Site)
		{
			const FDeliveryPlaceRef& Place = Purpose == EDeliverySitePurpose::Pickup ? PickupPlace : DropoffPlace;
			Site->Initialize(Purpose, SiteRadiusCm, OrderId, Place, Round.Board, Round.Router);
		}
		return Site;
	}

	void MoveShipTo(const FVector& Location)
	{
		Ship->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	}

	EOrderState StateOf(FOrderId Id) const
	{
		const UDeliveryOrder* Order = Round.Board->FindOrder(Id);
		return Order ? Order->GetState() : EOrderState::Completed;
	}

	void ExpectState(const TCHAR* What, FOrderId Id, EOrderState Expected)
	{
		TestEqual(What, static_cast<int32>(StateOf(Id)), static_cast<int32>(Expected));
	}

	bool HasFact(const FGameplayTag& Type) const
	{
		return Facts.ContainsByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; });
	}

END_DEFINE_SPEC(FDeliverySiteSpec)

void FDeliverySiteSpec::Define()
{
	BeforeEach([this]()
	{
		Facts.Reset();
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Round = DeliveryTest::SpawnRound(World);
		Ship = World ? World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("events"), Round.Events) && TestNotNull(TEXT("ship"), Ship))
		{
			Round.Events->OnFact.AddLambda([this](const FDeliveryFact& Fact) { Facts.Add(Fact); });
		}
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Round = {};
		Ship = nullptr;
		Facts.Reset();
	});

	It("a Pickup site reports a ship inside its sphere to the board", [this]()
	{
		const FOrderId Id = AddOrder();
		ADeliverySite* Site = SpawnSite(EDeliverySitePurpose::Pickup, Id);
		if (!TestNotNull(TEXT("site"), Site))
		{
			return;
		}
		MoveShipTo(SiteCentre + FVector(50.0, 0.0, 0.0));
		Site->CheckShipArrival(*Ship);
		ExpectState(TEXT("state"), Id, EOrderState::Carrying);
		TestTrue(TEXT("picked up fact"), HasFact(DeliveryTags::CargoPickedUp));
	});

	It("a Pickup site does not report a ship whose cargo hold is full", [this]()
	{
		UCargoTypeDefinition* SpecialCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		SpecialCargo->SlotTag = DeliveryTags::CargoSlotSpecial;
		UCargoHoldComponent* Hold = DeliveryTest::AddComponent<UCargoHoldComponent>(*Ship);
		Hold->Load(SpecialCargo, FOrderId{ 999 }, PickupPlace);
		const FOrderId Id = Round.Board->Add(SpecialCargo, PickupPlace, DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId));
		ADeliverySite* Site = SpawnSite(EDeliverySitePurpose::Pickup, Id);
		if (!TestNotNull(TEXT("site"), Site))
		{
			return;
		}
		MoveShipTo(SiteCentre);
		Site->CheckShipArrival(*Ship);
		ExpectState(TEXT("state"), Id, EOrderState::Offered);
		TestFalse(TEXT("picked up fact"), HasFact(DeliveryTags::CargoPickedUp));
	});

	It("a Pickup site ignores a ship outside its sphere", [this]()
	{
		const FOrderId Id = AddOrder();
		ADeliverySite* Site = SpawnSite(EDeliverySitePurpose::Pickup, Id);
		if (!TestNotNull(TEXT("site"), Site))
		{
			return;
		}
		MoveShipTo(SiteCentre + FVector(0.0, 500.0, 0.0));
		Site->CheckShipArrival(*Ship);
		ExpectState(TEXT("state"), Id, EOrderState::Offered);
	});

	It("a Dropoff site reports a ship that flies through its sphere in one step to the router", [this]()
	{
		const FOrderId Id = AddOrder();
		Round.Board->TryPickup(Id, Ship);
		ADeliverySite* Site = SpawnSite(EDeliverySitePurpose::Dropoff, Id);
		if (!TestNotNull(TEXT("site"), Site))
		{
			return;
		}
		MoveShipTo(SiteCentre - FVector(300.0, 0.0, 0.0));
		Site->CheckShipArrival(*Ship);
		ExpectState(TEXT("before"), Id, EOrderState::Carrying);

		MoveShipTo(SiteCentre + FVector(300.0, 0.0, 0.0));
		Site->CheckShipArrival(*Ship);
		TestNull(TEXT("order completed and removed"), Round.Board->FindOrder(Id));
		TestTrue(TEXT("delivered fact"), HasFact(DeliveryTags::CargoDelivered));
	});

	It("a Dropoff site does not deliver an order that is not carried", [this]()
	{
		const FOrderId Id = AddOrder();
		ADeliverySite* Site = SpawnSite(EDeliverySitePurpose::Dropoff, Id);
		if (!TestNotNull(TEXT("site"), Site))
		{
			return;
		}
		MoveShipTo(SiteCentre);
		Site->CheckShipArrival(*Ship);
		ExpectState(TEXT("state"), Id, EOrderState::Offered);
		TestFalse(TEXT("delivered fact"), HasFact(DeliveryTags::CargoDelivered));
	});

	It("a site tests only the ship's location after ForgetShipLocation", [this]()
	{
		const FOrderId Id = AddOrder();
		ADeliverySite* Site = SpawnSite(EDeliverySitePurpose::Pickup, Id);
		if (!TestNotNull(TEXT("site"), Site))
		{
			return;
		}
		MoveShipTo(SiteCentre - FVector(300.0, 0.0, 0.0));
		Site->CheckShipArrival(*Ship);
		Site->ForgetShipLocation();
		MoveShipTo(SiteCentre + FVector(300.0, 0.0, 0.0));
		Site->CheckShipArrival(*Ship);
		ExpectState(TEXT("state"), Id, EOrderState::Offered);
	});
}

#endif
