#include "Misc/AutomationTest.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/SpecialCargoRun.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Delivery/World/DeliverySite.h"
#include "EngineUtils.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSpecialCargoRunSpec, "SKKB.Delivery.SpecialCargoRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FSpecialCargoSphere PickupSphere{ FVector(1000.0, 0.0, 0.0), 100.0 };

END_DEFINE_SPEC(FSpecialCargoRunSpec)

void FSpecialCargoRunSpec::Define()
{
	Describe("SegmentHitsSphere", [this]()
	{
		It("hits a sphere the segment passes through while both ends are outside", [this]()
		{
			TestTrue(TEXT("through"), SpecialCargoRun::SegmentHitsSphere(FVector(800.0, 0.0, 0.0), FVector(1200.0, 0.0, 0.0), PickupSphere));
		});

		It("misses a sphere the segment passes beside", [this]()
		{
			TestFalse(TEXT("beside"), SpecialCargoRun::SegmentHitsSphere(FVector(800.0, 200.0, 0.0), FVector(1200.0, 200.0, 0.0), PickupSphere));
		});

		It("misses a sphere beyond the segment's end", [this]()
		{
			TestFalse(TEXT("short"), SpecialCargoRun::SegmentHitsSphere(FVector(0.0, 0.0, 0.0), FVector(800.0, 0.0, 0.0), PickupSphere));
		});

		It("hits when a zero-length segment sits inside the sphere", [this]()
		{
			TestTrue(TEXT("inside"), SpecialCargoRun::SegmentHitsSphere(FVector(1050.0, 0.0, 0.0), FVector(1050.0, 0.0, 0.0), PickupSphere));
		});
	});
}

BEGIN_DEFINE_SPEC(FSpecialCargoRunSitesSpec, "SKKB.Delivery.SpecialCargoRun.Sites",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBGameState* GameState = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	const FDeliveryPlaceRef PickupPlace = DeliveryTest::MakePlace(TEXT("PlanetA"));
	const FDeliveryPlaceRef TargetPlace = DeliveryTest::MakePlace(TEXT("planet-0"));

	void SpawnTargetPlanet() const
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(World, TargetPlace.SystemId);
		Definition->Orbits.AddDefaulted();
		Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		Definition->AssignMissingIds();
		const FTransform Where(FVector(0.0, 0.0, -5000.0));
		AStellarSystemActor* System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), Where);
		System->Definition = Definition;
		System->FinishSpawning(Where);
	}

	FOrderId AddCarryingOrder(const UCargoTypeDefinition* CargoType)
	{
		const FOrderId Id = GameState->GetOrderBoard()->Add(CargoType, PickupPlace, DeliveryTest::MakeShipArrival(TargetPlace.PlanetId));
		TestTrue(TEXT("picked up"), GameState->GetOrderBoard()->TryPickup(Id, Ship));
		return Id;
	}

	int32 CountDropoffSites(FOrderId Id) const
	{
		int32 Count = 0;
		for (TActorIterator<ADeliverySite> It(World); It; ++It)
		{
			Count += It->GetOrderId() == Id && It->GetPurpose() == EDeliverySitePurpose::Dropoff && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Count;
	}

END_DEFINE_SPEC(FSpecialCargoRunSitesSpec)

void FSpecialCargoRunSitesSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		GameState = World->SpawnActor<ASKKBGameState>(ASKKBGameState::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("game state"), GameState))
		{
			return;
		}
		World->SetGameState(GameState);
		SpawnTargetPlanet();
		// A bare ship has no collision sphere, so planet contact logs this; the spec does not use contact.
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		if (TestNotNull(TEXT("ship"), Ship))
		{
			Ship->DispatchBeginPlay();
		}
		GameState->DispatchBeginPlay();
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
	});

	It("spawns the dropoff site of a seed order only once its rule can deliver", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		USeedRule* Template = NewObject<USeedRule>(SeedCargo);
		Template->RequiredCargoCount = 2;
		SeedCargo->RuleTemplate = Template;
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!Ship || !TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}

		const FOrderId Id = AddCarryingOrder(SeedCargo);
		TestEqual(TEXT("no dropoff at the pickup"), CountDropoffSites(Id), 0);

		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("no dropoff one short"), CountDropoffSites(Id), 0);
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("one dropoff once met"), CountDropoffSites(Id), 1);
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("still one dropoff"), CountDropoffSites(Id), 1);
	});

	It("hides the dropoff site again when a met seed order is dropped and picked up again", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		USeedRule* Template = NewObject<USeedRule>(SeedCargo);
		Template->RequiredCargoCount = 1;
		SeedCargo->RuleTemplate = Template;
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!Ship || !TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}
		const FOrderId Id = AddCarryingOrder(SeedCargo);
		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		TestEqual(TEXT("one dropoff once met"), CountDropoffSites(Id), 1);

		TestTrue(TEXT("dropped"), GameState->GetOrderBoard()->ReturnToOffered(Id, Ship));
		TestTrue(TEXT("picked up again"), GameState->GetOrderBoard()->TryPickup(Id, Ship));
		TestEqual(TEXT("no dropoff after the second pickup"), CountDropoffSites(Id), 0);
	});

	It("spawns the dropoff site of a special cargo without a rule at the pickup", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCargoTypeDefinition* PlainCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		const FOrderId Id = AddCarryingOrder(PlainCargo);
		TestEqual(TEXT("one dropoff at the pickup"), CountDropoffSites(Id), 1);
	});

	It("spawns the dropoff site of a special cargo with a time limit rule at the pickup", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCargoTypeDefinition* TimedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		TimedCargo->RuleTemplate = NewObject<UTimeLimitRule>(TimedCargo);
		const FOrderId Id = AddCarryingOrder(TimedCargo);
		TestEqual(TEXT("one dropoff at the pickup"), CountDropoffSites(Id), 1);
	});

	It("spawns no dropoff site for a seed order one cargo short", [this]()
	{
		UCargoTypeDefinition* SeedCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		USeedRule* Template = NewObject<USeedRule>(SeedCargo);
		Template->RequiredCargoCount = 5;
		SeedCargo->RuleTemplate = Template;
		UCargoReceiverSubsystem* Receivers = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!Ship || !TestNotNull(TEXT("receivers"), Receivers))
		{
			return;
		}
		const FOrderId Id = AddCarryingOrder(SeedCargo);
		const UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(GetTransientPackage());
		for (int32 Index = 0; Index < Template->RequiredCargoCount - 1; ++Index)
		{
			Receivers->OnAnyCargoReceived.Broadcast(*Receiver, FVector::ForwardVector);
		}
		TestEqual(TEXT("no dropoff one short"), CountDropoffSites(Id), 0);
	});
}

#endif
