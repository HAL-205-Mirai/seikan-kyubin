#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Delivery/Orders/NoContactRule.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Expressway/Tests/SKKBExpresswayTestWorld.h"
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

	FOrderId AddCarryingMaxSpeedOrder(const UCargoTypeDefinition* CargoType, float TargetSpeedMs)
	{
		const FOrderId Id = Round.Board->Add(CargoType, PickupPlace,
			DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId), EOrderObjective::MaxSpeed, TargetSpeedMs);
		TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, Ship));
		return Id;
	}

	const UDeliveryOrder* FindOrder(FOrderId Id) const
	{
		return Round.Board->FindOrder(Id);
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

	It("counts a received normal cargo on the carried seed rule and publishes Order.RuleSatisfied once at the last one", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		SeedCargo->RuleTemplate = NewObject<USeedRule>(SeedCargo);
		const FOrderId Id = AddCarryingOrder(SeedCargo);
		const USeedRule* Rule = Cast<USeedRule>(FindOrder(Id)->GetRule());
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!TestNotNull(TEXT("rule"), Rule) || !TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}
		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		const int32 Required = Rule->RequiredCargoCount;
		for (int32 Index = 0; Index < Required - 1; ++Index)
		{
			Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		}
		TestEqual(TEXT("counted"), Rule->GetDeliveredCount(), Required - 1);
		TestEqual(TEXT("not satisfied yet"), CountFacts(DeliveryTags::OrderRuleSatisfied), 0);
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("satisfied at the last"), CountFacts(DeliveryTags::OrderRuleSatisfied), 1);
		if (const FDeliveryFact* Satisfied = FindFact(DeliveryTags::OrderRuleSatisfied); TestNotNull(TEXT("fact"), Satisfied))
		{
			TestEqual(TEXT("order id"), Satisfied->OrderId, Id);
			TestEqual(TEXT("ship"), Satisfied->Ship.Get(), Ship);
		}
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("not published again"), CountFacts(DeliveryTags::OrderRuleSatisfied), 1);
	});

	It("ignores a received normal cargo while no order is carried", [this]()
	{
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}
		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("no fact"), CountFacts(DeliveryTags::OrderRuleSatisfied), 0);
	});

	It("does not count a normal cargo received before the seed order's pickup", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		SeedCargo->RuleTemplate = NewObject<USeedRule>(SeedCargo);
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}
		const FOrderId Id = Round.Board->Add(SeedCargo, PickupPlace, DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId));
		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, Ship));
		const USeedRule* Rule = Cast<USeedRule>(FindOrder(Id)->GetRule());
		if (TestNotNull(TEXT("rule"), Rule))
		{
			TestEqual(TEXT("counted from the pickup"), Rule->GetDeliveredCount(), 0);
		}
	});

	It("does not count a normal cargo while the seed order is dropped and counts from zero after the next pickup", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		SeedCargo->RuleTemplate = NewObject<USeedRule>(SeedCargo);
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}
		const FOrderId Id = AddCarryingOrder(SeedCargo);
		const USeedRule* Rule = Cast<USeedRule>(FindOrder(Id)->GetRule());
		if (!TestNotNull(TEXT("rule"), Rule))
		{
			return;
		}
		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("counted while carried"), Rule->GetDeliveredCount(), 1);

		TestTrue(TEXT("dropped"), Round.Board->ReturnToOffered(Id, Ship));
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("not counted while dropped"), Rule->GetDeliveredCount(), 1);

		TestTrue(TEXT("picked up again"), Round.Board->TryPickup(Id, Ship));
		TestEqual(TEXT("from zero after the pickup"), Rule->GetDeliveredCount(), 0);
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("counted again"), Rule->GetDeliveredCount(), 1);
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

	Describe("max speed record", [this]()
	{
		It("records the fastest eligible speed of the carried order and keeps it after slowing down", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(nullptr, 115.f);
			SetShipSpeedMs(120.f);
			Fly(0.5f);
			SetShipSpeedMs(70.f);
			Fly(1.f);
			const UDeliveryOrder* Order = FindOrder(Id);
			if (TestNotNull(TEXT("order"), Order))
			{
				TestEqual(TEXT("peak kept"), Order->GetSpeedRecordMs(), 120.f);
				TestTrue(TEXT("achieved"), Order->IsObjectiveAchieved());
			}
		});

		It("records an order whose cargo has no rule", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(nullptr, 115.f);
			TestNull(TEXT("no rule"), FindOrder(Id) ? FindOrder(Id)->GetRule() : nullptr);
			SetShipSpeedMs(116.f);
			Fly(0.25f);
			TestEqual(TEXT("record"), FindOrder(Id) ? FindOrder(Id)->GetSpeedRecordMs() : 0.f, 116.f);
		});

		It("judges the cargo's own rule beside the record", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(FrozenCargo, 100.f);
			SetShipSpeedMs(60.f);
			Fly(3.f + 5.25f);
			TestEqual(TEXT("the cargo rule failed"), CountFacts(DeliveryTags::OrderRuleFailed), 1);
			const UDeliveryOrder* Order = FindOrder(Id);
			TestTrue(TEXT("the record is judged on its own"), Order && !Order->IsObjectiveAchieved());
			TestEqual(TEXT("its own peak"), Order ? Order->GetSpeedRecordMs() : 0.f, 60.f);
		});

		It("starts the record over on the next pickup after a drop", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(nullptr, 115.f);
			SetShipSpeedMs(120.f);
			Fly(0.25f);
			Round.Board->ReturnToOffered(Id, Ship);
			Fly(0.25f);
			TestEqual(TEXT("dropped record"), FindOrder(Id) ? FindOrder(Id)->GetSpeedRecordMs() : -1.f, 0.f);
			Round.Board->TryPickup(Id, Ship);
			TestEqual(TEXT("fresh record"), FindOrder(Id) ? FindOrder(Id)->GetSpeedRecordMs() : -1.f, 0.f);
		});

		It("reports the carried order of the ship", [this]()
		{
			const FOrderId Id = AddCarryingMaxSpeedOrder(nullptr, 115.f);
			const UDeliveryOrder* Carried = Rules->FindCarriedOrder(*Ship);
			TestTrue(TEXT("the carried order"), Carried && Carried->GetId() == Id);
			Round.Board->ReturnToOffered(Id, Ship);
			TestNull(TEXT("no order once it leaves the ship"), Rules->FindCarriedOrder(*Ship));
		});
	});

	It("weights average speed by flight time and judges the current average at delivery", [this]()
	{
		const FOrderId Id = Round.Board->Add(nullptr, PickupPlace,
			DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId), EOrderObjective::AverageSpeed, 60.f);
		if (!TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, Ship)))
		{
			return;
		}
		const UDeliveryOrder* Order = FindOrder(Id);
		if (!TestNotNull(TEXT("order"), Order))
		{
			return;
		}
		SetShipSpeedMs(120.f);
		Rules->Advance(1.f);
		TestTrue(TEXT("above target"), Order->IsObjectiveAchieved());
		SetShipSpeedMs(0.f);
		Rules->Advance(1.f);
		TestTrue(TEXT("exactly at target"), Order->IsObjectiveAchieved());
		Rules->Advance(0.25f);
		TestFalse(TEXT("below target after more time stopped"), Order->IsObjectiveAchieved());
		SetShipSpeedMs(120.f);
		TestTrue(TEXT("delivered normally"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
		const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered);
		TestTrue(TEXT("instantaneous delivery speed does not make it perfect"), Delivered && !Delivered->bPerfect);
	});

	It("clears Average Speed after a drop and reports a target average as perfect", [this]()
	{
		const FOrderId Id = Round.Board->Add(nullptr, PickupPlace,
			DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId), EOrderObjective::AverageSpeed, 60.f);
		if (!TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, Ship)))
		{
			return;
		}
		const UDeliveryOrder* Order = FindOrder(Id);
		if (!TestNotNull(TEXT("order"), Order))
		{
			return;
		}
		SetShipSpeedMs(120.f);
		Rules->Advance(1.f);
		Round.Board->ReturnToOffered(Id, Ship);
		TestEqual(TEXT("drop clears the average"), Order->GetAverageSpeedMs(), 0.0);
		if (!TestTrue(TEXT("picked up again"), Round.Board->TryPickup(Id, Ship)))
		{
			return;
		}
		SetShipSpeedMs(60.f);
		Rules->Advance(0.f);
		TestEqual(TEXT("no elapsed flight"), Order->GetAverageSpeedMs(), 0.0);
		Rules->Advance(1.f);
		TestEqual(TEXT("new average"), Order->GetAverageSpeedMs(), 60.0);
		SetShipSpeedMs(0.f);
		TestTrue(TEXT("delivered"), Round.Router->ReportShipArrival(Ship, Id, DropoffPlace));
		const FDeliveryFact* Delivered = FindFact(DeliveryTags::CargoDelivered);
		TestTrue(TEXT("perfect outcome at target"), Delivered && Delivered->bPerfect);
	});

	It("freezes Average Speed while riding an Expressway and resumes from the same record", [this]()
	{
		ASKKBShipPawn* RidingShip = SKKBExpresswayTest::SpawnShip(World);
		USKKBExpresswayRiderComponent* Rider = SKKBExpresswayTest::GetRider(RidingShip);
		if (!TestNotNull(TEXT("rider"), Rider))
		{
			return;
		}
		RidingShip->DispatchBeginPlay();
		TArray<TObjectPtr<USKKBExpresswayTuning>> Tunings;
		if (!TestNotNull(TEXT("expressway"), SKKBExpresswayTest::SpawnExpressway(World, FVector::ZeroVector,
			FVector(200000.0, 0.0, 0.0), SKKBExpresswayTest::MakeTuning(GetTransientPackage(), Tunings))))
		{
			return;
		}
		const FOrderId Id = Round.Board->Add(nullptr, PickupPlace,
			DeliveryTest::MakeShipArrival(DropoffPlace.PlanetId), EOrderObjective::AverageSpeed, 60.f);
		UDeliveryOrder* Order = Round.Board->FindOrder(Id);
		if (!TestNotNull(TEXT("order"), Order) || !TestTrue(TEXT("picked up"), Round.Board->TryPickup(Id, RidingShip)))
		{
			return;
		}
		Order->SampleAverageSpeed(80.f, 1.f);
		Rider->StepRide(SKKBExpresswayTest::MakeSample(FVector(100000.0, 0.0, 0.0), FVector(6000.0, 0.0, 0.0)));
		if (!TestEqual(TEXT("riding"), Rider->GetRide(), ESKKBExpresswayRide::Riding))
		{
			return;
		}
		Rules->Advance(10.f);
		TestEqual(TEXT("the ride leaves the average at its entry value"), Order->GetAverageSpeedMs(), 80.0);
		Rider->ResetRide();
		Rules->Advance(1.f);
		TestEqual(TEXT("one stopped second after exit counts"), Order->GetAverageSpeedMs(), 40.0);
	});

	Describe("flight assist", [this]()
	{
		It("counts a speed only without expressway help", [this]()
		{
			TestTrue(TEXT("free flight"), IsOrderFlightAssistFree(FOrderFlightAssist()));

			FOrderFlightAssist Riding;
			Riding.bRiding = true;
			TestFalse(TEXT("riding"), IsOrderFlightAssistFree(Riding));

			FOrderFlightAssist RideFlow;
			RideFlow.bRideFlow = true;
			TestFalse(TEXT("the flow still rides"), IsOrderFlightAssistFree(RideFlow));

			FOrderFlightAssist GateFade;
			GateFade.FlowCarryMs = FVector(0.0, 0.0, 6.0);
			TestFalse(TEXT("a gate exit's fade carries the ship"), IsOrderFlightAssistFree(GateFade));

			FOrderFlightAssist CapturePull;
			CapturePull.PullCarryMs = FVector(3.0, 0.0, 0.0);
			TestFalse(TEXT("the capture pull outlives the ride"), IsOrderFlightAssistFree(CapturePull));

			FOrderFlightAssist SideFade;
			SideFade.StrafeCarryMs = FVector(0.0, 4.0, 0.0);
			TestFalse(TEXT("a side exit's slide carries the ship"), IsOrderFlightAssistFree(SideFade));

			FOrderFlightAssist Spent;
			Spent.FlowCarryMs = FVector(0.0, 0.0, 0.4);
			TestTrue(TEXT("a spent carry is no help"), IsOrderFlightAssistFree(Spent));
		});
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
