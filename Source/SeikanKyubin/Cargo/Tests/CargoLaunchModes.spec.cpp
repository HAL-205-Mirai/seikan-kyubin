#include "Misc/AutomationTest.h"

#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoLaunchModule.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoRing.h"
#include "Cargo/ShipCargoTuning.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoLaunchModesSpec, "SKKB.Cargo.LaunchModes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ACargoRing* Ring = nullptr;
	ASKKBShipPawn* Ship = nullptr;

	/** The ship is at the origin; ranges are 30 m. */
	const FVector ShipLocation = FVector::ZeroVector;
	const double RangeCm = 3000.0;
	const FVector2f ViewportCentre = FVector2f(800.f, 450.f);

	/** A ring settled on one red cargo. */
	ACargoRing* SpawnRedRing()
	{
		ACargoRing* NewRing = World->SpawnActor<ACargoRing>();
		NewRing->OrbitSpeedDegS = 0.f;
		NewRing->DispatchBeginPlay();
		UCargoDefinition* Red = NewObject<UCargoDefinition>();
		Red->PlanetColour = EPlanetColour::Red;
		NewRing->PickUp(FCargoPickup{ Red, FTransform(FVector(3000.0, 0.0, 0.0)) });
		NewRing->StepRing(NewRing->PickupBlendS + NewRing->RespaceS + 0.1f);
		return NewRing;
	}

	/** A receiver of Colour on a bare actor at X cm along the world X axis, with a 100 cm surface. */
	UCargoReceiverComponent* SpawnReceiver(const double X, const EPlanetColour Colour = EPlanetColour::Red, const int32 SatisfactionTarget = 5)
	{
		const FVector Location(X, 0.0, 0.0);
		AActor* Carrier = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Location));
		USceneComponent* Root = NewObject<USceneComponent>(Carrier);
		Carrier->SetRootComponent(Root);
		Root->RegisterComponent();
		// The actor had no root when it spawned, so the spawn transform was dropped.
		Carrier->SetActorLocation(Location);
		UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(Carrier);
		Receiver->SetupAttachment(Root);
		Receiver->RegisterComponent();
		Receiver->Configure(Colour, SatisfactionTarget, 100.f);
		return Receiver;
	}

	UCargoReceiverComponent* SpawnFullReceiver(const double X)
	{
		UCargoReceiverComponent* Receiver = SpawnReceiver(X, EPlanetColour::Red, 1);
		Receiver->TryReserve();
		return Receiver;
	}

	/** The ship at the origin with its begun ring, possessed by a spawned player controller; null on failure. */
	ASKKBShipPawn* SpawnShipWithRing()
	{
		World->InitializeActorsForPlay(FURL());
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("ship"), Ship))
		{
			return nullptr;
		}
		Ship->CargoRingClass = ACargoRing::StaticClass();
		World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity)->Possess(Ship);
		Ship->DispatchBeginPlay();
		if (ACargoRing* ShipRing = Ship->GetCargoRing())
		{
			ShipRing->DispatchBeginPlay();
		}
		return Ship;
	}

	/** One red cargo on the ring, settled at its place. */
	void GiveRedCargo(ACargoRing& CargoRing)
	{
		UCargoDefinition* Red = NewObject<UCargoDefinition>();
		Red->PlanetColour = EPlanetColour::Red;
		CargoRing.PickUp(FCargoPickup{ Red, FTransform(FVector(3000.0, 0.0, 0.0)) });
		CargoRing.StepRing(CargoRing.PickupBlendS + CargoRing.RespaceS + 0.1f);
	}

	/** The launch module on the ship, registered, so the test can tick it once. */
	UCargoLaunchModule* MakeLaunchModule()
	{
		UCargoLaunchModule* Module = NewObject<UCargoLaunchModule>(Ship);
		Module->RegisterComponent();
		return Module;
	}

	UCargoReceiverComponent* PickAuto(const TArray<UCargoReceiverComponent*>& Receivers) const
	{
		return CargoLaunchTargets::PickAutoSendTarget(ShipLocation, Receivers, *Ring, RangeCm);
	}

	UCargoReceiverComponent* PickShoot(const TArray<FShootCandidate>& Candidates) const
	{
		return CargoLaunchTargets::PickShootTarget(ShipLocation, Candidates, ViewportCentre, *Ring, RangeCm);
	}

END_DEFINE_SPEC(FCargoLaunchModesSpec)

void FCargoLaunchModesSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		Ring = SpawnRedRing();
		TestTrue(TEXT("the ring holds red"), Ring->HasCargoOf(EPlanetColour::Red));
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ring = nullptr;
		Ship = nullptr;
	});

	Describe("auto send", [this]()
	{
		It("picks the receiver with the nearest surface within range", [this]()
		{
			UCargoReceiverComponent* Far = SpawnReceiver(2500.0);
			UCargoReceiverComponent* Near = SpawnReceiver(2000.0);
			TestTrue(TEXT("the nearer one"), PickAuto({ Far, Near }) == Near);
		});

		It("ignores a receiver beyond range", [this]()
		{
			UCargoReceiverComponent* InRange = SpawnReceiver(2500.0);
			TestTrue(TEXT("the one in range"), PickAuto({ SpawnReceiver(5000.0), InRange }) == InRange);
		});

		It("ignores a full receiver", [this]()
		{
			UCargoReceiverComponent* Open = SpawnReceiver(2500.0);
			TestTrue(TEXT("the open one"), PickAuto({ SpawnFullReceiver(2000.0), Open }) == Open);
		});

		It("ignores a colour the ring does not hold", [this]()
		{
			UCargoReceiverComponent* Red = SpawnReceiver(2500.0);
			TestTrue(TEXT("the red one"), PickAuto({ SpawnReceiver(2000.0, EPlanetColour::Blue), Red }) == Red);
		});

		It("ignores a receiver without colour", [this]()
		{
			UCargoReceiverComponent* Red = SpawnReceiver(2500.0);
			TestTrue(TEXT("the red one"), PickAuto({ SpawnReceiver(2000.0, EPlanetColour::None), Red }) == Red);
		});

		It("returns null when there is no receiver", [this]()
		{
			TestNull(TEXT("none"), PickAuto({}));
		});
	});

	Describe("shoot on button", [this]()
	{
		It("picks the candidate nearest the viewport centre", [this]()
		{
			UCargoReceiverComponent* Off = SpawnReceiver(1000.0);
			UCargoReceiverComponent* Central = SpawnReceiver(2000.0);
			TestTrue(TEXT("the central one"),
				PickShoot({ { Off, FVector2f(700.f, 450.f) }, { Central, FVector2f(810.f, 450.f) } }) == Central);
		});

		It("ignores a candidate beyond range even if central", [this]()
		{
			UCargoReceiverComponent* Off = SpawnReceiver(1000.0);
			TestTrue(TEXT("the one in range"),
				PickShoot({ { SpawnReceiver(5000.0), ViewportCentre }, { Off, FVector2f(900.f, 450.f) } }) == Off);
		});

		It("ignores a full receiver", [this]()
		{
			UCargoReceiverComponent* Open = SpawnReceiver(1000.0);
			TestTrue(TEXT("the open one"),
				PickShoot({ { SpawnFullReceiver(1000.0), ViewportCentre }, { Open, FVector2f(900.f, 450.f) } }) == Open);
		});

		It("ignores a colour the ring does not hold", [this]()
		{
			UCargoReceiverComponent* Red = SpawnReceiver(1000.0);
			TestTrue(TEXT("the red one"),
				PickShoot({ { SpawnReceiver(1000.0, EPlanetColour::Blue), ViewportCentre }, { Red, FVector2f(900.f, 450.f) } }) == Red);
		});

		It("returns null when there is no candidate", [this]()
		{
			TestNull(TEXT("none"), PickShoot({}));
		});
	});

	Describe("driver", [this]()
	{
		It("launches at the receiver within auto send range when the component ticks", [this]()
		{
			if (!SpawnShipWithRing()) return;
			ACargoRing* ShipRing = Ship->GetCargoRing();
			if (!TestNotNull(TEXT("the ship's ring"), ShipRing)) return;
			GiveRedCargo(*ShipRing);
			UCargoReceiverComponent* Receiver = SpawnReceiver(1000.0);
			if (!TestEqual(TEXT("the ring holds one red cargo"), ShipRing->GetHeldCount(), 1)) return;

			MakeLaunchModule()->TickComponent(1.0f / 60.0f, LEVELTICK_All, nullptr);

			TestEqual(TEXT("the receiver has the cargo in flight"), Receiver->InFlight, 1);
			TestEqual(TEXT("the ring lost its cargo"), ShipRing->GetHeldCount(), 0);
		});

		It("launches nothing when the ring's tuning turns auto send off", [this]()
		{
			if (!SpawnShipWithRing()) return;
			ACargoRing* ShipRing = Ship->GetCargoRing();
			if (!TestNotNull(TEXT("the ship's ring"), ShipRing)) return;
			UShipCargoTuning* NoAutoSend = NewObject<UShipCargoTuning>(ShipRing);
			NoAutoSend->bAutoSendNearby = false;
			ShipRing->Tuning = NoAutoSend;
			GiveRedCargo(*ShipRing);
			UCargoReceiverComponent* Receiver = SpawnReceiver(1000.0);

			MakeLaunchModule()->TickComponent(1.0f / 60.0f, LEVELTICK_All, nullptr);

			TestEqual(TEXT("nothing in flight"), Receiver->InFlight, 0);
			TestEqual(TEXT("the ring keeps its cargo"), ShipRing->GetHeldCount(), 1);
		});
	});
}

#endif
