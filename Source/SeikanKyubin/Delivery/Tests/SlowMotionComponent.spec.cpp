#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/SlowMotionComponent.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Ship/SKKBShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSlowMotionComponentSpec, "SKKB.Delivery.SlowMotionComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	DeliveryTest::FRound Round;
	USlowMotionComponent* SlowMotion = nullptr;
	APlayerController* Controller = nullptr;
	APawn* PlayerShip = nullptr;
	APawn* OtherShip = nullptr;
	UCargoTypeDefinition* SpecialCargo = nullptr;
	USlowMotionPreset* PickupPreset = nullptr;
	USlowMotionPreset* DeliveryPreset = nullptr;

	USlowMotionPreset* MakePreset(float TimeScale, float HoldS) const
	{
		USlowMotionPreset* Preset = NewObject<USlowMotionPreset>(GetTransientPackage());
		Preset->TimeScale = TimeScale;
		Preset->EaseInS = 0.1f;
		Preset->HoldS = HoldS;
		Preset->EaseOutS = 0.4f;
		Preset->EaseInFunc = EEasingFunc::Linear;
		Preset->EaseOutFunc = EEasingFunc::Linear;
		return Preset;
	}

	void PublishFact(const FGameplayTag& Type, APawn* Ship, const UCargoTypeDefinition* CargoType) const
	{
		Round.Events->Publish(MakeDeliveryFact(World, Type, Ship, FOrderId{ 1 }, CargoType,
			DeliveryTest::MakePlace(TEXT("PlanetA"))));
	}

	float TimeDilation() const
	{
		return World->GetWorldSettings()->TimeDilation;
	}

END_DEFINE_SPEC(FSlowMotionComponentSpec)

void FSlowMotionComponentSpec::Define()
{
	BeforeEach([this]()
	{
		PickupPreset = MakePreset(0.25f, 0.3f);
		DeliveryPreset = MakePreset(0.15f, 0.5f);
		SpecialCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		SpecialCargo->PickupSlowMotion = PickupPreset;
		SpecialCargo->DeliverySlowMotion = DeliveryPreset;

		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		Round = DeliveryTest::SpawnRound(World);
		if (!TestNotNull(TEXT("events"), Round.Events))
		{
			return;
		}
		AActor* Holder = Round.Events->GetOwner();
		SlowMotion = DeliveryTest::AddComponent<USlowMotionComponent>(*Holder);
		Holder->DispatchBeginPlay();

		PlayerShip = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
		OtherShip = World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity);
		Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity);
		if (TestNotNull(TEXT("controller"), Controller) && TestNotNull(TEXT("player ship"), PlayerShip))
		{
			Controller->Possess(PlayerShip);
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
		SlowMotion = nullptr;
		Controller = nullptr;
		PlayerShip = nullptr;
		OtherShip = nullptr;
		SpecialCargo = nullptr;
		PickupPreset = nullptr;
		DeliveryPreset = nullptr;
	});

	It("plays the pickup preset on the player's Cargo.PickedUp fact", [this]()
	{
		PublishFact(DeliveryTags::CargoPickedUp, PlayerShip, SpecialCargo);
		TestTrue(TEXT("playing"), SlowMotion->IsPlaying());
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("time dilation"), TimeDilation(), PickupPreset->TimeScale, KINDA_SMALL_NUMBER);
	});

	It("plays the delivery preset on the player's Cargo.Delivered fact", [this]()
	{
		PublishFact(DeliveryTags::CargoDelivered, PlayerShip, SpecialCargo);
		TestTrue(TEXT("playing"), SlowMotion->IsPlaying());
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("time dilation"), TimeDilation(), DeliveryPreset->TimeScale, KINDA_SMALL_NUMBER);
	});

	It("plays no delivery preset when the cargo landed through the gate", [this]()
	{
		FDeliveryFact Landed = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, SpecialCargo,
			DeliveryTest::MakePlace(TEXT("PlanetA")));
		Landed.DeliveryMethod = EDestinationKind::GateShot;
		Round.Events->Publish(Landed);
		TestFalse(TEXT("playing"), SlowMotion->IsPlaying());
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
	});

	It("plays the launch preset on the player's Cargo.Launched fact", [this]()
	{
		USlowMotionPreset* LaunchPreset = MakePreset(0.3f, 0.5f);
		SpecialCargo->LaunchSlowMotion = LaunchPreset;
		PublishFact(DeliveryTags::CargoLaunched, PlayerShip, SpecialCargo);
		TestTrue(TEXT("playing"), SlowMotion->IsPlaying());
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("time dilation"), TimeDilation(), LaunchPreset->TimeScale, KINDA_SMALL_NUMBER);
	});

	It("leaves the time dilation alone for a cargo type without a preset", [this]()
	{
		const UCargoTypeDefinition* PlainCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		PublishFact(DeliveryTags::CargoPickedUp, PlayerShip, PlainCargo);
		PublishFact(DeliveryTags::CargoDelivered, PlayerShip, PlainCargo);
		SlowMotion->Advance(0.2f);
		TestFalse(TEXT("playing"), SlowMotion->IsPlaying());
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
	});

	It("ignores the facts of a ship no player controls", [this]()
	{
		PublishFact(DeliveryTags::CargoPickedUp, OtherShip, SpecialCargo);
		SlowMotion->Advance(0.2f);
		TestFalse(TEXT("playing"), SlowMotion->IsPlaying());
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
	});

	It("holds the preset's TimeScale during the hold", [this]()
	{
		SlowMotion->Play(PickupPreset);
		SlowMotion->Advance(0.15f);
		TestEqual(TEXT("hold start"), TimeDilation(), PickupPreset->TimeScale, KINDA_SMALL_NUMBER);
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("hold end"), TimeDilation(), PickupPreset->TimeScale, KINDA_SMALL_NUMBER);
	});

	It("ends at 1 after the total duration", [this]()
	{
		SlowMotion->Play(PickupPreset);
		SlowMotion->Advance(0.5f);
		TestTrue(TEXT("slowed during the ease out"), TimeDilation() < 1.f);
		SlowMotion->Advance(PickupPreset->GetTotalDurationS());
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
		TestFalse(TEXT("playing"), SlowMotion->IsPlaying());
	});

	It("starts a new trigger from the current scale", [this]()
	{
		PublishFact(DeliveryTags::CargoPickedUp, PlayerShip, SpecialCargo);
		SlowMotion->Advance(0.2f);
		PublishFact(DeliveryTags::CargoDelivered, PlayerShip, SpecialCargo);
		SlowMotion->Advance(0.05f);
		TestEqual(TEXT("half way from 0.25 to 0.15"), TimeDilation(), 0.2f, KINDA_SMALL_NUMBER);
		TestTrue(TEXT("playing"), SlowMotion->IsPlaying());
	});

	It("sets the time dilation back to 1 at once on the player's Cargo.Dropped fact", [this]()
	{
		PublishFact(DeliveryTags::CargoPickedUp, PlayerShip, SpecialCargo);
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("slowed before the drop"), TimeDilation(), PickupPreset->TimeScale, KINDA_SMALL_NUMBER);
		PublishFact(DeliveryTags::CargoDropped, PlayerShip, SpecialCargo);
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
		TestFalse(TEXT("playing"), SlowMotion->IsPlaying());
	});

	It("sets the time dilation back to 1 on EndPlay", [this]()
	{
		SlowMotion->Play(PickupPreset);
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("slowed before EndPlay"), TimeDilation(), PickupPreset->TimeScale, KINDA_SMALL_NUMBER);
		SlowMotion->DestroyComponent();
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
	});

	It("sets the time dilation back to 1 at once on the player ship's reset", [this]()
	{
		ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		Controller->Possess(Ship);
		PublishFact(DeliveryTags::CargoDelivered, Ship, SpecialCargo);
		SlowMotion->Advance(0.2f);
		TestEqual(TEXT("slowed before the reset"), TimeDilation(), DeliveryPreset->TimeScale, KINDA_SMALL_NUMBER);
		Ship->OnReset.Broadcast();
		TestEqual(TEXT("time dilation"), TimeDilation(), 1.f, KINDA_SMALL_NUMBER);
		TestFalse(TEXT("playing"), SlowMotion->IsPlaying());
	});
}

#endif
