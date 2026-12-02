#include "Misc/AutomationTest.h"

#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDeliveryEventsSpec, "SKKB.Delivery.Events",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FDeliveryEventsSpec)

void FDeliveryEventsSpec::Define()
{
	It("passes a published fact to a subscriber with its fields intact", [this]()
	{
		UDeliveryEventsComponent* Events = NewObject<UDeliveryEventsComponent>(GetTransientPackage());
		TArray<FDeliveryFact> Received;
		Events->OnFact.AddLambda([&Received](const FDeliveryFact& Fact) { Received.Add(Fact); });

		FDeliveryFact Sent;
		Sent.Type = DeliveryTags::CargoPickedUp;
		Sent.OrderId = FOrderId{ 3 };
		Sent.Place = FDeliveryPlaceRef{ TEXT("DA_StellarSystem_Test"), TEXT("PlanetA") };
		Sent.Location = FVector(1.0, 2.0, 3.0);
		Sent.TimeS = 4.5;
		Events->Publish(Sent);

		if (!TestEqual(TEXT("received"), Received.Num(), 1))
		{
			return;
		}
		const FDeliveryFact& Fact = Received[0];
		TestTrue(TEXT("type"), Fact.Type == DeliveryTags::CargoPickedUp);
		TestTrue(TEXT("type name"), Fact.Type.GetTagName() == FName(TEXT("Cargo.PickedUp")));
		TestFalse(TEXT("ship"), Fact.Ship.IsValid());
		TestEqual(TEXT("order"), Fact.OrderId.Value, 3);
		TestTrue(TEXT("place"), Fact.Place == Sent.Place);
		TestEqual(TEXT("location"), Fact.Location, Sent.Location);
		TestEqual(TEXT("time"), Fact.TimeS, 4.5);
	});
}

#endif
