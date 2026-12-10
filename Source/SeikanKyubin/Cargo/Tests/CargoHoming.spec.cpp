#include "Misc/AutomationTest.h"

#include "Algo/Count.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Score/Tests/ScoreTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoHomingSpec, "SKKB.Cargo.Homing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** A receiver that is the root of its own actor, so moving the actor moves the receiver. */
	UCargoReceiverComponent* SpawnReceiver(const FVector& Location, const float SurfaceRadiusCm, const int32 SatisfactionTarget = 5)
	{
		AActor* Carrier = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(Carrier);
		Carrier->SetRootComponent(Receiver);
		Receiver->RegisterComponent();
		Carrier->SetActorLocation(Location);
		Receiver->Configure(EPlanetColour::Red, SatisfactionTarget, SurfaceRadiusCm);
		return Receiver;
	}

	/** Reserves a place the way the ring does, then launches a cargo at Receiver; null, with a failure, when it does not launch. */
	ACargoActor* LaunchCargoAt(UCargoReceiverComponent& Receiver, const FVector& From)
	{
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(ACargoActor::StaticClass(), FTransform(From));
		TestTrue(TEXT("reserved"), Receiver.TryReserve());
		TestTrue(TEXT("launched"), Cargo->Launch(Receiver));
		return Cargo;
	}

	/** A test world's real delta is 0, so the tests step the cargo by hand. */
	void TickCargo(ACargoActor* Cargo, const float DeltaSeconds)
	{
		static_cast<AActor*>(Cargo)->Tick(DeltaSeconds);
	}

	float GetLaunchSpeed() const
	{
		return GetDefault<UCargoDefinition>()->LaunchSpeed;
	}

END_DEFINE_SPEC(FCargoHomingSpec)

void FCargoHomingSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("moves at LaunchSpeed straight towards its receiver", [this]()
	{
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(60000.0, 80000.0, 0.0), 100.f);
		ACargoActor* Cargo = LaunchCargoAt(*Receiver, FVector::ZeroVector);
		TestTrue(TEXT("flying"), Cargo->GetState() == ECargoState::Flying);

		TickCargo(Cargo, 0.1f);
		const FVector Expected = FVector(0.6, 0.8, 0.0) * GetLaunchSpeed() * 0.1;
		TestTrue(FString::Printf(TEXT("moved to %s"), *Cargo->GetActorLocation().ToString()), Cargo->GetActorLocation().Equals(Expected, 0.5));
		TestEqual(TEXT("still in flight"), Receiver->InFlight, 1);
	});

	It("reports its flight velocity, so the fog clears ahead of it", [this]()
	{
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(60000.0, 80000.0, 0.0), 100.f);
		ACargoActor* Cargo = LaunchCargoAt(*Receiver, FVector::ZeroVector);
		TickCargo(Cargo, 0.1f);
		const FVector Expected = FVector(0.6, 0.8, 0.0) * GetLaunchSpeed();
		TestTrue(FString::Printf(TEXT("velocity %s"), *Cargo->GetVelocity().ToString()), Cargo->GetVelocity().Equals(Expected, 0.5));
	});

	It("reaches a receiver that moves sideways every tick", [this]()
	{
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(20000.0, 0.0, 0.0), 100.f);
		ACargoActor* Cargo = LaunchCargoAt(*Receiver, FVector::ZeroVector);
		TWeakObjectPtr<ACargoActor> WeakCargo(Cargo);
		AActor* Carrier = Receiver->GetOwner();

		for (int32 Tick = 0; Tick < 200 && WeakCargo.IsValid(); ++Tick)
		{
			Carrier->AddActorWorldOffset(FVector(0.0, 300.0, 0.0));
			TickCargo(WeakCargo.Get(), 0.1f);
		}
		TestFalse(TEXT("the cargo arrived and is gone"), WeakCargo.IsValid());
		TestEqual(TEXT("satisfaction"), Receiver->Satisfaction, 1);
		TestEqual(TEXT("in flight"), Receiver->InFlight, 0);
	});

	It("is received on the surface, not the centre", [this]()
	{
		const float Step = GetLaunchSpeed() * 0.1f;
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(10000.0, 0.0, 0.0), 500.f);
		ACargoActor* Cargo = LaunchCargoAt(*Receiver, FVector(10000.0 - (500.0 + Step) - 1.0, 0.0, 0.0));

		TickCargo(Cargo, 0.1f);
		TestEqual(TEXT("one step from outside the reach: not received"), Receiver->Satisfaction, 0);
		TestEqual(TEXT("moved one step"), Cargo->GetActorLocation().X, 10000.0 - 500.0 - 1.0, 0.5);

		TickCargo(Cargo, 0.1f);
		TestEqual(TEXT("received within the surface radius plus a step"), Receiver->Satisfaction, 1);
		TestFalse(TEXT("destroyed on arrival"), IsValid(Cargo));
	});

	It("releases its reservation when destroyed before arriving", [this]()
	{
		// Without initialised actors and a begun play, a destroyed actor never reaches EndPlay.
		World->InitializeActorsForPlay(FURL());
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(100000.0, 0.0, 0.0), 100.f);
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(ACargoActor::StaticClass(), FTransform::Identity);
		Cargo->DispatchBeginPlay();
		TestTrue(TEXT("reserved"), Receiver->TryReserve());
		TestTrue(TEXT("launched"), Cargo->Launch(*Receiver));
		TestEqual(TEXT("in flight"), Receiver->InFlight, 1);

		Cargo->Destroy();
		TestEqual(TEXT("in flight after the destroy"), Receiver->InFlight, 0);
		TestEqual(TEXT("nothing was received"), Receiver->Satisfaction, 0);
	});

	It("shrinks inside the last tenth of the surface radius", [this]()
	{
		// A 20000 cm surface makes the band 2000 cm, wider than one 800 cm step.
		UCargoReceiverComponent* Near = SpawnReceiver(FVector(21000.0, 0.0, 0.0), 20000.f);
		ACargoActor* NearCargo = World->SpawnActor<ACargoActor>(ACargoActor::StaticClass(), FTransform::Identity);
		const FVector LaunchScale = NearCargo->GetMesh()->GetRelativeScale3D();
		TestTrue(TEXT("reserved"), Near->TryReserve());
		TestTrue(TEXT("launched"), NearCargo->Launch(*Near));
		TickCargo(NearCargo, 0.1f);
		TestTrue(FString::Printf(TEXT("half the launch scale: %s"), *NearCargo->GetMesh()->GetRelativeScale3D().ToString()),
			NearCargo->GetMesh()->GetRelativeScale3D().Equals(LaunchScale * 0.5, 1.e-4));

		UCargoReceiverComponent* Far = SpawnReceiver(FVector(60000.0, 0.0, 0.0), 20000.f);
		ACargoActor* FarCargo = World->SpawnActor<ACargoActor>(ACargoActor::StaticClass(), FTransform::Identity);
		TestTrue(TEXT("reserved far"), Far->TryReserve());
		TestTrue(TEXT("launched far"), FarCargo->Launch(*Far));
		TickCargo(FarCargo, 0.1f);
		TestTrue(TEXT("launch scale far from the surface"), FarCargo->GetMesh()->GetRelativeScale3D().Equals(LaunchScale, 1.e-4));
	});

	It("counts one delivery on the launching pawn's score when it arrives", [this]()
	{
		ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(FVector(100000.0, 0.0, 0.0), FRotator::ZeroRotator);
		USKKBScoreComponent* Score = Ship->GetScoreComponent();
		Score->SetTuningForTest(SKKBScoreTest::MakeTestTuning(Ship));
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(1000.0, 0.0, 0.0), 100.f);
		ACargoActor* Cargo = World->SpawnActor<ACargoActor>(ACargoActor::StaticClass(), FTransform::Identity);
		Cargo->SetInstigator(Ship);
		TestTrue(TEXT("reserved"), Receiver->TryReserve());
		TestTrue(TEXT("launched"), Cargo->Launch(*Receiver));

		TickCargo(Cargo, 1.f);
		TestFalse(TEXT("destroyed on arrival"), IsValid(Cargo));

		Score->StepForTest(SKKBScoreTest::MakeSample(Ship->GetActorLocation()), 0.1f);
		const FSKKBScoreDrain Drain = Score->TakeNotices();
		const int32 Deliveries = Algo::CountIf(Drain.Notices, [](const FSKKBScoreNotice& Notice)
		{
			return Notice.Type == FSKKBScoreNotice::EType::Event && Notice.Event.Kind == ESKKBScoreEventKind::Delivery;
		});
		TestEqual(TEXT("one delivery"), Deliveries, 1);
	});

	It("refuses a second launch", [this]()
	{
		UCargoReceiverComponent* Receiver = SpawnReceiver(FVector(100000.0, 0.0, 0.0), 100.f);
		ACargoActor* Cargo = LaunchCargoAt(*Receiver, FVector::ZeroVector);
		TestFalse(TEXT("second launch"), Cargo->Launch(*Receiver));
		TestTrue(TEXT("still flying"), Cargo->GetState() == ECargoState::Flying);
	});
}

#endif
