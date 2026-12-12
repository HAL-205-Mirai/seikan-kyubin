#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameRound/GameRoundClockComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDeliveryBoardRouterSpec, "SKKB.Delivery.BoardRouter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	DeliveryTest::FRound Round;
	APawn* Ship = nullptr;
	TArray<FDeliveryFact> Facts;
	UCargoTypeDefinition* CargoType = nullptr;

	const FDeliveryPlaceRef PickupPlace = DeliveryTest::MakePlace(TEXT("PlanetA"));
	const FDeliveryPlaceRef DropoffPlace = DeliveryTest::MakePlace(TEXT("PlanetB"));

	FOrderId AddOrder()
	{
		return Round.Board->Add(CargoType, PickupPlace,DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId));
	}

	FOrderId AddMaxSpeedOrder(float TargetSpeedMs)
	{
		return Round.Board->Add(CargoType, PickupPlace, DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId),
			EOrderObjective::MaxSpeed, TargetSpeedMs);
	}

	FOrderId AddCarryingOrder()
	{
		const FOrderId Id = AddOrder();
		Round.Board->TryPickup(Id, Ship);
		return Id;
	}

	FOrderId AddCarryingMaxSpeedOrder(float TargetSpeedMs)
	{
		const FOrderId Id = AddMaxSpeedOrder(TargetSpeedMs);
		Round.Board->TryPickup(Id, Ship);
		return Id;
	}

	void SetShipSpeedMs(float SpeedMs) const
	{
		Ship->GetMovementComponent()->Velocity = FVector(SpeedMs * 100.f, 0.0, 0.0);
	}

	const FDeliveryFact* FindDelivered() const
	{
		return Facts.FindByPredicate([](const FDeliveryFact& Fact) { return Fact.Type == DeliveryTags::CargoDelivered; });
	}

	void ExpectState(const TCHAR* What, FOrderId Id, EOrderState Expected)
	{
		const UDeliveryOrder* Order = Round.Board->FindOrder(Id);
		if (TestNotNull(What, Order))
		{
			TestEqual(What, static_cast<int32>(Order->GetState()), static_cast<int32>(Expected));
		}
	}

	int32 CountFacts(const FGameplayTag& Type) const
	{
		return Facts.FilterByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; }).Num();
	}

END_DEFINE_SPEC(FDeliveryBoardRouterSpec)

void FDeliveryBoardRouterSpec::Define()
{
	BeforeEach([this]()
	{
		Facts.Reset();
		CargoType = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Round = DeliveryTest::SpawnRound(World);
		Ship = World ? World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform(FVector(10.0, 20.0, 30.0))) : nullptr;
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

	Describe("Board", [this]()
	{
		It("adds an Offered order with a fresh id and publishes Order.Offered", [this]()
		{
			const FOrderId First = AddOrder();
			const FOrderId Second = AddOrder();
			TestTrue(TEXT("valid id"), First.IsValid());
			TestTrue(TEXT("distinct ids"), First != Second);
			ExpectState(TEXT("first state"), First, EOrderState::Offered);
			TestEqual(TEXT("orders"), Round.Board->GetOrders().Num(), 2);
			if (TestEqual(TEXT("facts"), Facts.Num(), 2))
			{
				TestTrue(TEXT("type"), Facts[0].Type == DeliveryTags::OrderOffered);
				TestTrue(TEXT("order"), Facts[0].OrderId == First);
				TestTrue(TEXT("place"), Facts[0].Place == PickupPlace);
			}
		});

		It("picks up an Offered order and publishes Cargo.PickedUp with the ship", [this]()
		{
			const FOrderId Id = AddOrder();
			Facts.Reset();
			TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, Ship));
			ExpectState(TEXT("state"), Id, EOrderState::Carrying);
			if (TestEqual(TEXT("facts"), Facts.Num(), 1))
			{
				TestTrue(TEXT("type"), Facts[0].Type == DeliveryTags::CargoPickedUp);
				TestTrue(TEXT("ship"), Facts[0].Ship.Get() == Ship);
				TestTrue(TEXT("cargo type"), Facts[0].CargoType.Get() == CargoType);
				TestTrue(TEXT("place"), Facts[0].Place == PickupPlace);
				TestEqual(TEXT("location"), Facts[0].Location, Ship->GetActorLocation());
			}
		});

		It("refuses a second pickup and an unknown order", [this]()
		{
			const FOrderId Id = AddCarryingOrder();
			Facts.Reset();
			TestFalse(TEXT("second pickup"), Round.Board->TryPickup(Id, Ship));
			TestFalse(TEXT("unknown order"), Round.Board->TryPickup(FOrderId{ 999 }, Ship));
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});

		It("refuses to pick up an order while another is carried", [this]()
		{
			AddCarryingOrder();
			const FOrderId Waiting = Round.Board->Add(nullptr, DeliveryTest::MakePlace(TEXT("PlanetC")), DeliveryTest::MakeShipArrival(TEXT("PlanetD")));
			Facts.Reset();
			TestFalse(TEXT("picked up"), Round.Board->TryPickup(Waiting, Ship));
			TestEqual(TEXT("waiting order state"), Round.Board->FindOrder(Waiting)->GetState(), EOrderState::Offered);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});

		It("returns only a Carrying order to Offered and publishes Cargo.Dropped", [this]()
		{
			const FOrderId Id = AddOrder();
			Facts.Reset();
			TestFalse(TEXT("offered"), Round.Board->ReturnToOffered(Id, Ship));
			TestEqual(TEXT("no fact"), Facts.Num(), 0);

			Round.Board->TryPickup(Id, Ship);
			Facts.Reset();
			TestTrue(TEXT("carrying"), Round.Board->ReturnToOffered(Id, Ship));
			ExpectState(TEXT("state"), Id, EOrderState::Offered);
			if (TestEqual(TEXT("facts"), Facts.Num(), 1))
			{
				TestTrue(TEXT("type"), Facts[0].Type == DeliveryTags::CargoDropped);
				TestTrue(TEXT("cargo type"), Facts[0].CargoType.Get() == CargoType);
				TestTrue(TEXT("place"), Facts[0].Place == PickupPlace);
			}
		});

		It("refuses to complete a Carrying order with an unserved destination", [this]()
		{
			const FOrderId Id = AddCarryingOrder();
			Facts.Reset();
			TestFalse(TEXT("completed"), Round.Board->Complete(Id));
			ExpectState(TEXT("state"), Id, EOrderState::Carrying);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});
	});

	Describe("Router", [this]()
	{
		It("does not deliver an order that is not carried", [this]()
		{
			const FOrderId Id = AddOrder();
			Facts.Reset();
			TestFalse(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			ExpectState(TEXT("state"), Id, EOrderState::Offered);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});

		It("does not deliver at the wrong place", [this]()
		{
			const FOrderId Id = AddCarryingOrder();
			Facts.Reset();
			TestFalse(TEXT("pickup place"), Round.Router->ReportShipArrival(Ship, Id, PickupPlace));
			TestFalse(TEXT("unknown place"), Round.Router->ReportShipArrival(Ship, Id, DeliveryTest::MakePlace(TEXT("PlanetC"))));
			ExpectState(TEXT("state"), Id, EOrderState::Carrying);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});

		It("delivers an order once and removes it from the board", [this]()
		{
			const FOrderId Id = AddCarryingOrder();
			TestTrue(TEXT("first"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			TestFalse(TEXT("second"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			TestEqual(TEXT("delivered facts"), CountFacts(DeliveryTags::CargoDelivered), 1);
			TestEqual(TEXT("completed facts"), CountFacts(DeliveryTags::OrderCompleted), 1);
			TestNull(TEXT("order removed"), Round.Board->FindOrder(Id));
			TestEqual(TEXT("orders"), Round.Board->GetOrders().Num(), 0);
		});

		It("keeps a carried seed order undelivered until its rule can deliver", [this]()
		{
			CargoType->RuleTemplate = NewObject<USeedRule>(CargoType);
			const FOrderId Id = AddCarryingOrder();
			UCargoRule* Rule = Round.Board->FindOrder(Id)->GetRule();
			if (!TestNotNull(TEXT("rule"), Rule))
			{
				return;
			}
			Facts.Reset();
			TestFalse(TEXT("refused"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			ExpectState(TEXT("still carrying"), Id, EOrderState::Carrying);
			TestEqual(TEXT("facts"), Facts.Num(), 0);

			for (int32 Index = 0; Index < Cast<USeedRule>(Rule)->RequiredCargoCount; ++Index)
			{
				Rule->NotifyCargoReceived();
			}
			TestTrue(TEXT("delivered once met"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			TestEqual(TEXT("delivered facts"), CountFacts(DeliveryTags::CargoDelivered), 1);
		});

		It("still delivers a time limit order whatever the seed rule does", [this]()
		{
			CargoType->RuleTemplate = NewObject<UTimeLimitRule>(CargoType);
			const FOrderId Id = AddCarryingOrder();
			TestTrue(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
		});

		It("publishes Offered, PickedUp, Delivered, Completed in order for a full run", [this]()
		{
			const FOrderId Id = AddOrder();
			Round.Board->TryPickup(Id, Ship);
			Round.Router->ReportShipArrival(Ship, Id, DropoffPlace);

			const TArray<FGameplayTag> Expected = { DeliveryTags::OrderOffered, DeliveryTags::CargoPickedUp,
				DeliveryTags::CargoDelivered, DeliveryTags::OrderCompleted };
			if (!TestEqual(TEXT("facts"), Facts.Num(), Expected.Num()))
			{
				return;
			}
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestTrue(*FString::Printf(TEXT("fact %d is %s"), Index, *Expected[Index].ToString()), Facts[Index].Type == Expected[Index]);
				TestTrue(*FString::Printf(TEXT("fact %d order"), Index), Facts[Index].OrderId == Id);
				TestTrue(*FString::Printf(TEXT("fact %d cargo type"), Index), Facts[Index].CargoType.Get() == CargoType);
			}
			TestTrue(TEXT("delivered ship"), Facts[2].Ship.Get() == Ship);
			TestTrue(TEXT("delivered place"), Facts[2].Place == DropoffPlace);
		});

		It("marks a Max Speed delivery perfect when the delivery frame's own speed reached the target", [this]()
		{
			// Nothing sampled before the delivery: the router's own sample is the one that counts.
			const FOrderId Id = AddCarryingMaxSpeedOrder(115.f);
			Facts.Reset();
			SetShipSpeedMs(115.f);
			TestTrue(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			const FDeliveryFact* Delivered = FindDelivered();
			if (TestNotNull(TEXT("delivered fact"), Delivered))
			{
				TestTrue(TEXT("perfect"), Delivered->bPerfect);
				TestEqual(TEXT("ordinary route"), static_cast<int32>(Delivered->DeliveryMethod),
					static_cast<int32>(EDestinationKind::ShipArrival));
			}
		});

		It("leaves a Max Speed delivery below its target ordinary", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(115.f);
			Facts.Reset();
			SetShipSpeedMs(114.9f);
			TestTrue(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			const FDeliveryFact* Delivered = FindDelivered();
			TestTrue(TEXT("not perfect"), Delivered && !Delivered->bPerfect);
		});

		It("keeps a reached record perfect after the ship slows down before the delivery", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(115.f);
			UDeliveryOrder* Order = Round.Board->FindOrder(Id);
			Facts.Reset();
			SetShipSpeedMs(120.f);
			if (TestNotNull(TEXT("order"), Order))
			{
				Order->SampleMaxSpeed(120.f);
			}
			SetShipSpeedMs(60.f);
			TestTrue(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			const FDeliveryFact* Delivered = FindDelivered();
			TestTrue(TEXT("still perfect"), Delivered && Delivered->bPerfect);
		});

		It("keeps a gate impact perfect", [this]()
		{
			const FOrderId Id = Round.Board->Add(CargoType, PickupPlace,
				DeliveryTest::MakeGateShot(DropoffPlace.SystemId, DropoffPlace.PlanetId));
			Round.Board->TryPickup(Id, Ship);
			Facts.Reset();
			TestTrue(TEXT("served"), Round.Router->ReportCargoImpact(Ship, Id, DropoffPlace, FVector::ZeroVector));
			const FDeliveryFact* Delivered = FindDelivered();
			if (TestNotNull(TEXT("delivered fact"), Delivered))
			{
				TestTrue(TEXT("perfect"), Delivered->bPerfect);
				TestEqual(TEXT("gate method"), static_cast<int32>(Delivered->DeliveryMethod),
					static_cast<int32>(EDestinationKind::GateShot));
			}
		});
	});

	Describe("WithdrawAll", [this]()
	{
		It("publishes Order.Withdrawn for each order while it is on the board, then empties the board", [this]()
		{
			const FOrderId Offered = AddOrder();
			const FOrderId Carried = AddCarryingOrder();
			TArray<bool> FoundOnBoard;
			Round.Events->OnFact.AddLambda([this, &FoundOnBoard](const FDeliveryFact& Fact)
			{
				FoundOnBoard.Add(Round.Board->FindOrder(Fact.OrderId) != nullptr);
			});
			Facts.Reset();
			Round.Board->WithdrawAll();

			TestEqual(TEXT("withdrawn facts"), CountFacts(DeliveryTags::OrderWithdrawn), 2);
			TestEqual(TEXT("facts"), Facts.Num(), 2);
			TestTrue(TEXT("each order still on the board when its fact is heard"), !FoundOnBoard.Contains(false) && FoundOnBoard.Num() == 2);
			if (Facts.Num() == 2)
			{
				TestTrue(TEXT("first order"), Facts[0].OrderId == Offered);
				TestTrue(TEXT("second order"), Facts[1].OrderId == Carried);
				TestTrue(TEXT("cargo type"), Facts[1].CargoType.Get() == CargoType);
			}
			TestEqual(TEXT("orders"), Round.Board->GetOrders().Num(), 0);
		});
	});

	Describe("after the round ends", [this]()
	{
		BeforeEach([this]()
		{
			UGameRoundClockComponent* RoundClock = DeliveryTest::AddComponent<UGameRoundClockComponent>(*Round.Board->GetOwner());
			RoundClock->BeginRoundForTest(true, 0.f);
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());
			TestTrue(TEXT("round ended"), RoundClock->HasEnded());
		});

		It("refuses a pickup", [this]()
		{
			const FOrderId Id = AddOrder();
			Facts.Reset();
			TestFalse(TEXT("picked up"), Round.Board->TryPickup(Id, Ship));
			ExpectState(TEXT("state"), Id, EOrderState::Offered);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});

		It("does not deliver a carried order on arrival", [this]()
		{
			const FOrderId Id = AddOrder();
			Round.Board->FindOrder(Id)->TryPickUp();
			Facts.Reset();
			TestFalse(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
			ExpectState(TEXT("state"), Id, EOrderState::Carrying);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});

		It("does not deliver a cargo impact", [this]()
		{
			const FOrderId Id = Round.Board->Add(CargoType, PickupPlace, DeliveryTest::MakeGateShot(DropoffPlace.SystemId, DropoffPlace.PlanetId));
			Round.Board->FindOrder(Id)->TryPickUp();
			Facts.Reset();
			TestFalse(TEXT("delivered"), Round.Router->ReportCargoImpact(Ship, Id, DropoffPlace, FVector::ZeroVector));
			ExpectState(TEXT("state"), Id, EOrderState::Carrying);
			TestEqual(TEXT("facts"), Facts.Num(), 0);
		});
	});
}

#endif
