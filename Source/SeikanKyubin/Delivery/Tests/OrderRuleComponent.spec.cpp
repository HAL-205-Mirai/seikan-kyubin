#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/NoContactRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "FlightShipPawn.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PawnMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FOrderRuleComponentSpec, "SKKB.Delivery.OrderRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	DeliveryTest::FRound Round;
	UOrderRuleComponent* Rules = nullptr;
	APawn* Ship = nullptr;
	AFlightShipPawn* FlightShip = nullptr;
	UCargoTypeDefinition* FrozenCargo = nullptr;
	TArray<FDeliveryFact> Facts;

	const FDeliveryPlaceRef PickupPlace = DeliveryTest::MakePlace(TEXT("PlanetA"));
	const FDeliveryPlaceRef DropoffPlace = DeliveryTest::MakePlace(TEXT("PlanetB"));

	FOrderId AddCarryingOrder(const UCargoTypeDefinition* CargoType)
	{
		const FOrderId Id = Round.Board->Add(CargoType, PickupPlace, DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId));
		TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, Ship));
		return Id;
	}

	void SetShipSpeedMs(float SpeedMs)
	{
		Ship->GetMovementComponent()->Velocity = FVector(SpeedMs * 100.f, 0.0, 0.0);
	}

	/** Advances Seconds of game time in 0.25 s steps. */
	void Fly(float Seconds)
	{
		for (int32 Step = 0; Step < FMath::RoundToInt(Seconds * 4.f); ++Step)
		{
			Rules->Advance(0.25f);
		}
	}

	int32 CountFacts(const FGameplayTag& Type) const
	{
		return Facts.FilterByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; }).Num();
	}

	const FDeliveryFact* FindFact(const FGameplayTag& Type) const
	{
		return Facts.FindByPredicate([&Type](const FDeliveryFact& Fact) { return Fact.Type == Type; });
	}

END_DEFINE_SPEC(FOrderRuleComponentSpec)

void FOrderRuleComponentSpec::Define()
{
	BeforeEach([this]()
	{
		Facts.Reset();
		FrozenCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		UMinSpeedRule* Template = NewObject<UMinSpeedRule>(FrozenCargo);
		Template->MinSpeedMs = 75.f;
		Template->ArmDelaySeconds = 3.f;
		Template->GraceSeconds = 5.f;
		FrozenCargo->RuleTemplate = Template;

		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		Round = DeliveryTest::SpawnRound(World);
		if (!TestNotNull(TEXT("events"), Round.Events))
		{
			return;
		}
		AActor* Holder = Round.Events->GetOwner();
		Rules = DeliveryTest::AddComponent<UOrderRuleComponent>(*Holder);
		Holder->DispatchBeginPlay();
		Round.Events->OnFact.AddLambda([this](const FDeliveryFact& Fact) { Facts.Add(Fact); });
		Ship = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
		TestNotNull(TEXT("ship"), Ship);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
			World = nullptr;
		}
		Round = {};
		Rules = nullptr;
		Ship = nullptr;
		FlightShip = nullptr;
		FrozenCargo = nullptr;
	});

	It("gives every order its own copy of the cargo's rule and none to cargo without one", [this]()
	{
		const FOrderId Frozen = AddCarryingOrder(FrozenCargo);
		const FOrderId Plain = Round.Board->Add(NewObject<UCargoTypeDefinition>(GetTransientPackage()), PickupPlace,
			DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId));
		const UDeliveryOrder* FrozenOrder = Round.Board->FindOrder(Frozen);
		const UDeliveryOrder* PlainOrder = Round.Board->FindOrder(Plain);
		if (TestNotNull(TEXT("frozen order"), FrozenOrder) && TestNotNull(TEXT("plain order"), PlainOrder))
		{
			TestTrue(TEXT("a copy, not the template"),
				FrozenOrder->GetRule() && FrozenOrder->GetRule() != FrozenCargo->RuleTemplate);
			TestNull(TEXT("no rule"), PlainOrder->GetRule());
			TestEqual(TEXT("no rule result"), static_cast<int32>(PlainOrder->GetRuleResult()),
				static_cast<int32>(ECargoRuleResult::NoRule));
		}
	});

	It("publishes Order.RuleFailed once after the grace under the threshold and still lets the order deliver", [this]()
	{
		const FOrderId Id = AddCarryingOrder(FrozenCargo);
		SetShipSpeedMs(60.f);
		Fly(3.f + 4.75f);
		TestEqual(TEXT("no failure inside the grace"), CountFacts(DeliveryTags::OrderRuleFailed), 0);
		Fly(0.25f);
		TestEqual(TEXT("one failure"), CountFacts(DeliveryTags::OrderRuleFailed), 1);
		Fly(2.f);
		TestEqual(TEXT("still one failure"), CountFacts(DeliveryTags::OrderRuleFailed), 1);

		TestTrue(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
		if (const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered); TestNotNull(TEXT("delivered fact"), Delivered))
		{
			TestEqual(TEXT("failed result on the fact"), static_cast<int32>(Delivered->RuleResult),
				static_cast<int32>(ECargoRuleResult::Failed));
		}
		TestNull(TEXT("no carried rule after the delivery"), Rules->FindCarriedRule(*Ship));
	});

	It("delivers as achieved while the ship keeps its speed", [this]()
	{
		const FOrderId Id = AddCarryingOrder(FrozenCargo);
		SetShipSpeedMs(80.f);
		Fly(20.f);
		TestNotNull(TEXT("the ship's carried rule"), Rules->FindCarriedRule(*Ship));
		Round.Router->ReportShipArrival(Ship, Id, DropoffPlace);
		if (const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered); TestNotNull(TEXT("delivered fact"), Delivered))
		{
			TestEqual(TEXT("achieved"), static_cast<int32>(Delivered->RuleResult),
				static_cast<int32>(ECargoRuleResult::Achieved));
		}
	});

	It("publishes Order.RuleFailed once after the time limit while carried and delivers as failed", [this]()
	{
		UCargoTypeDefinition* ExpressCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		UTimeLimitRule* Template = NewObject<UTimeLimitRule>(ExpressCargo);
		Template->LimitSeconds = 30.f;
		Template->ArmDelaySeconds = 3.f;
		ExpressCargo->RuleTemplate = Template;

		const FOrderId Id = AddCarryingOrder(ExpressCargo);
		SetShipSpeedMs(80.f);
		Fly(3.f + 29.75f);
		TestEqual(TEXT("no failure inside the limit"), CountFacts(DeliveryTags::OrderRuleFailed), 0);
		Fly(0.25f);
		TestEqual(TEXT("one failure"), CountFacts(DeliveryTags::OrderRuleFailed), 1);
		Fly(2.f);
		TestEqual(TEXT("still one failure"), CountFacts(DeliveryTags::OrderRuleFailed), 1);

		Round.Router->ReportShipArrival(Ship, Id, DropoffPlace);
		if (const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered); TestNotNull(TEXT("delivered fact"), Delivered))
		{
			TestEqual(TEXT("failed result on the fact"), static_cast<int32>(Delivered->RuleResult),
				static_cast<int32>(ECargoRuleResult::Failed));
		}
	});

	It("delivers as achieved inside the time limit", [this]()
	{
		UCargoTypeDefinition* ExpressCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		ExpressCargo->RuleTemplate = NewObject<UTimeLimitRule>(ExpressCargo);

		const FOrderId Id = AddCarryingOrder(ExpressCargo);
		Fly(20.f);
		Round.Router->ReportShipArrival(Ship, Id, DropoffPlace);
		if (const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered); TestNotNull(TEXT("delivered fact"), Delivered))
		{
			TestEqual(TEXT("achieved"), static_cast<int32>(Delivered->RuleResult),
				static_cast<int32>(ECargoRuleResult::Achieved));
		}
	});

	It("starts the rule over on the next pickup after a drop", [this]()
	{
		const FOrderId Id = AddCarryingOrder(FrozenCargo);
		SetShipSpeedMs(60.f);
		Fly(8.f);
		TestTrue(TEXT("failed"), Rules->FindCarriedRule(*Ship) && Rules->FindCarriedRule(*Ship)->HasFailed());

		Round.Board->ReturnToOffered(Id, Ship);
		Fly(10.f);
		TestEqual(TEXT("a dropped order is not judged"), CountFacts(DeliveryTags::OrderRuleFailed), 1);
		Round.Board->TryPickup(Id, Ship);
		const UCargoRule* Rule = Rules->FindCarriedRule(*Ship);
		TestTrue(TEXT("the rule starts over"), Rule && !Rule->HasFailed());
	});

	Describe("ship contact", [this]()
	{
		BeforeEach([this]()
		{
			FlightShip = World->SpawnActor<AFlightShipPawn>(AFlightShipPawn::StaticClass(), FTransform::Identity);
			Ship = FlightShip;
			TestNotNull(TEXT("flight ship"), FlightShip);
		});

		It("fails a carried no-contact order on the next advance after a contact past the arm delay", [this]()
		{
			UCargoTypeDefinition* FoodCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			FoodCargo->RuleTemplate = NewObject<UNoContactRule>(FoodCargo);
			const FOrderId Id = AddCarryingOrder(FoodCargo);

			Fly(3.f);
			FlightShip->OnContact.Broadcast(FFlightContactEvent());
			TestEqual(TEXT("nothing before the next advance"), CountFacts(DeliveryTags::OrderRuleFailed), 0);
			Fly(0.25f);
			TestEqual(TEXT("one failure"), CountFacts(DeliveryTags::OrderRuleFailed), 1);
			Fly(2.f);
			TestEqual(TEXT("still one failure"), CountFacts(DeliveryTags::OrderRuleFailed), 1);

			Round.Router->ReportShipArrival(Ship, Id, DropoffPlace);
			if (const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered); TestNotNull(TEXT("delivered fact"), Delivered))
			{
				TestEqual(TEXT("failed result on the fact"), static_cast<int32>(Delivered->RuleResult),
					static_cast<int32>(ECargoRuleResult::Failed));
			}
		});

		It("delivers as failed when the delivery comes before the next advance", [this]()
		{
			UCargoTypeDefinition* FoodCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			FoodCargo->RuleTemplate = NewObject<UNoContactRule>(FoodCargo);
			const FOrderId Id = AddCarryingOrder(FoodCargo);

			Fly(3.f);
			FlightShip->OnContact.Broadcast(FFlightContactEvent());
			Round.Router->ReportShipArrival(Ship, Id, DropoffPlace);
			if (const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered); TestNotNull(TEXT("delivered fact"), Delivered))
			{
				TestEqual(TEXT("failed result on the fact"), static_cast<int32>(Delivered->RuleResult),
					static_cast<int32>(ECargoRuleResult::Failed));
			}
		});

		It("ignores a contact during the arm delay", [this]()
		{
			UCargoTypeDefinition* FoodCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			FoodCargo->RuleTemplate = NewObject<UNoContactRule>(FoodCargo);
			AddCarryingOrder(FoodCargo);

			Fly(1.f);
			FlightShip->OnContact.Broadcast(FFlightContactEvent());
			Fly(10.f);
			TestEqual(TEXT("no failure"), CountFacts(DeliveryTags::OrderRuleFailed), 0);
		});

		It("does not fail a carried frozen order that keeps its speed", [this]()
		{
			UMinSpeedRule* Template = NewObject<UMinSpeedRule>(FrozenCargo);
			Template->MinSpeedMs = 0.f;
			FrozenCargo->RuleTemplate = Template;
			AddCarryingOrder(FrozenCargo);

			Fly(5.f);
			FlightShip->OnContact.Broadcast(FFlightContactEvent());
			Fly(10.f);
			TestEqual(TEXT("no failure"), CountFacts(DeliveryTags::OrderRuleFailed), 0);
		});

		It("does not judge a contact after the carried order left the ship", [this]()
		{
			UCargoTypeDefinition* FoodCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
			FoodCargo->RuleTemplate = NewObject<UNoContactRule>(FoodCargo);
			const FOrderId Id = AddCarryingOrder(FoodCargo);

			Fly(3.f);
			Round.Board->ReturnToOffered(Id, Ship);
			FlightShip->OnContact.Broadcast(FFlightContactEvent());
			Fly(1.f);
			const UDeliveryOrder* Order = Round.Board->FindOrder(Id);
			TestTrue(TEXT("the dropped order's rule did not fail"),
				Order && Order->GetRule() && !Order->GetRule()->HasFailed());
			TestEqual(TEXT("no failure"), CountFacts(DeliveryTags::OrderRuleFailed), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
