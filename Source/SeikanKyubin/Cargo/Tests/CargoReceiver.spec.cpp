#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FCargoReceiverSpec, "SKKB.Cargo.Receiver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	AActor* Carrier = nullptr;
	UCargoReceiverComponent* Receiver = nullptr;
END_DEFINE_SPEC(FCargoReceiverSpec)

void FCargoReceiverSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Carrier = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("carrier"), Carrier))
		{
			USceneComponent* Root = NewObject<USceneComponent>(Carrier);
			Carrier->SetRootComponent(Root);
			Root->RegisterComponent();
			Receiver = NewObject<UCargoReceiverComponent>(Carrier);
			Receiver->RegisterComponent();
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
		Receiver = nullptr;
	});

	It("accepts until reserved and received cargo reach the target", [this]()
	{
		Receiver->Configure(EPlanetColour::Red, 2, 100.f);
		TestTrue(TEXT("first reserve"), Receiver->TryReserve());
		TestTrue(TEXT("second reserve"), Receiver->TryReserve());
		TestFalse(TEXT("third reserve"), Receiver->TryReserve());
		TestEqual(TEXT("in flight"), Receiver->InFlight, 2);
		Receiver->Receive(FVector::ForwardVector);
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("satisfaction"), Receiver->Satisfaction, 2);
		TestEqual(TEXT("in flight after"), Receiver->InFlight, 0);
		TestFalse(TEXT("accepts"), Receiver->AcceptsCargo());
	});

	It("ignores an extra cargo but still reports it", [this]()
	{
		Receiver->Configure(EPlanetColour::Green, 1, 100.f);
		int32 ReceivedCount = 0;
		Receiver->OnCargoReceived.AddLambda([&ReceivedCount](const FVector&) { ++ReceivedCount; });
		TestTrue(TEXT("reserve"), Receiver->TryReserve());
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("satisfaction at target"), Receiver->Satisfaction, 1);
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("satisfaction stays"), Receiver->Satisfaction, 1);
		TestEqual(TEXT("reported"), ReceivedCount, 2);
	});

	It("reports satisfied once when the target is reached, and again after a reset", [this]()
	{
		UCargoReceiverSubsystem* Subsystem = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!TestNotNull(TEXT("subsystem"), Subsystem)) return;
		Receiver->Configure(EPlanetColour::Red, 2, 100.f);
		int32 SatisfiedCount = 0;
		const UCargoReceiverComponent* Reported = nullptr;
		Subsystem->OnAnyReceiverSatisfied.AddLambda([&SatisfiedCount, &Reported](const UCargoReceiverComponent& Satisfied)
		{
			++SatisfiedCount;
			Reported = &Satisfied;
		});
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("below the target"), SatisfiedCount, 0);
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("at the target"), SatisfiedCount, 1);
		TestTrue(TEXT("the receiver"), Reported == Receiver);
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("an extra cargo"), SatisfiedCount, 1);
		Receiver->ResetSatisfaction();
		Receiver->Receive(FVector::ForwardVector);
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("after a reset"), SatisfiedCount, 2);
	});

	It("frees the reservation of a released cargo", [this]()
	{
		Receiver->Configure(EPlanetColour::Blue, 1, 100.f);
		TestTrue(TEXT("reserve"), Receiver->TryReserve());
		Receiver->Release();
		TestEqual(TEXT("in flight"), Receiver->InFlight, 0);
		TestTrue(TEXT("accepts again"), Receiver->AcceptsCargo());
	});

	It("accepts nothing without a colour", [this]()
	{
		Receiver->Configure(EPlanetColour::None, 5, 100.f);
		TestFalse(TEXT("accepts"), Receiver->AcceptsCargo());
		TestFalse(TEXT("reserve"), Receiver->TryReserve());
	});

	It("resets satisfaction but keeps cargo in flight", [this]()
	{
		Receiver->Configure(EPlanetColour::Red, 3, 100.f);
		TestTrue(TEXT("first reserve"), Receiver->TryReserve());
		TestTrue(TEXT("second reserve"), Receiver->TryReserve());
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("satisfaction"), Receiver->Satisfaction, 1);
		TestEqual(TEXT("in flight"), Receiver->InFlight, 1);
		Receiver->ResetSatisfaction();
		TestEqual(TEXT("satisfaction after reset"), Receiver->Satisfaction, 0);
		TestEqual(TEXT("in flight after reset"), Receiver->InFlight, 1);
	});

	It("lists the receivers of its world and resets them all", [this]()
	{
		UCargoReceiverSubsystem* Subsystem = World->GetSubsystem<UCargoReceiverSubsystem>();
		if (!TestNotNull(TEXT("subsystem"), Subsystem)) return;
		TestTrue(TEXT("listed"), Subsystem->GetReceivers().Contains(Receiver));

		Receiver->Configure(EPlanetColour::Red, 3, 100.f);
		TestTrue(TEXT("reserve"), Receiver->TryReserve());
		Receiver->Receive(FVector::ForwardVector);
		TestEqual(TEXT("satisfaction"), Receiver->Satisfaction, 1);
		Subsystem->ResetAllSatisfaction();
		TestEqual(TEXT("satisfaction after reset"), Receiver->Satisfaction, 0);

		Receiver->UnregisterComponent();
		TestFalse(TEXT("unlisted"), Subsystem->GetReceivers().Contains(Receiver));
	});
}

#endif
