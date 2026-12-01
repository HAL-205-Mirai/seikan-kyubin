#include "Misc/AutomationTest.h"

#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/DeliveryHudObjective.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDeliveryHudObjectiveSpec, "SKKB.Delivery.HudObjective",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UDeliveryOrder* MakeOrder(EOrderObjective Objective, float TargetSpeedMs = 0.f) const
	{
		FDeliveryDestination Destination;
		Destination.Kind = EDestinationKind::ShipArrival;
		Destination.Place = { TEXT("DA_StellarSystem_Test"), TEXT("PlanetB") };
		UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
		Order->Initialize(FOrderId{ 1 }, nullptr, { TEXT("DA_StellarSystem_Test"), TEXT("PlanetA") }, Destination,
			Objective, TargetSpeedMs);
		return Order;
	}

END_DEFINE_SPEC(FDeliveryHudObjectiveSpec)

void FDeliveryHudObjectiveSpec::Define()
{
	It("hides the lines of an order without an objective", [this]()
	{
		const FHudObjectiveText Text = DeliveryHudObjective::ForOrder(*MakeOrder(EOrderObjective::None));
		TestFalse(TEXT("hidden"), Text.bVisible);
		TestTrue(TEXT("no title"), Text.Title.IsEmpty());
		TestTrue(TEXT("no detail"), Text.Detail.IsEmpty());
	});

	It("shows the Max Speed target with the record floored", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(EOrderObjective::MaxSpeed, 115.f);
		Order->SampleMaxSpeed(114.9f);
		const FHudObjectiveText Text = DeliveryHudObjective::ForOrder(*Order);
		TestTrue(TEXT("shown"), Text.bVisible);
		TestEqual(TEXT("title"), Text.Title.ToString(), FString(TEXT("パーフェクト要件")));
		TestEqual(TEXT("detail"), Text.Detail.ToString(), FString(TEXT("最高速度 114/ 115")));
	});

	It("shows the reached record, not the target, once the target is met", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(EOrderObjective::MaxSpeed, 115.f);
		Order->SampleMaxSpeed(116.8f);
		const FHudObjectiveText Text = DeliveryHudObjective::ForOrder(*Order);
		TestEqual(TEXT("detail"), Text.Detail.ToString(), FString(TEXT("最高速度 116/ 115")));
	});

	It("shows the current Average Speed floored against the configured target", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(EOrderObjective::AverageSpeed, 60.f);
		Order->SampleAverageSpeed(80.f, 1.f);
		Order->SampleAverageSpeed(49.f, 2.f);
		const FHudObjectiveText Text = DeliveryHudObjective::ForOrder(*Order);
		TestTrue(TEXT("shown"), Text.bVisible);
		TestEqual(TEXT("title"), Text.Title.ToString(), FString(TEXT("パーフェクト要件")));
		TestEqual(TEXT("detail"), Text.Detail.ToString(), FString(TEXT("平均速度 59/ 60")));
	});

	It("shows the gate line for a Shooting Gate order", [this]()
	{
		const FHudObjectiveText Text = DeliveryHudObjective::ForOrder(*MakeOrder(EOrderObjective::ShootingGate));
		TestTrue(TEXT("shown"), Text.bVisible);
		TestEqual(TEXT("title"), Text.Title.ToString(), FString(TEXT("パーフェクト要件")));
		TestEqual(TEXT("detail"), Text.Detail.ToString(), FString(TEXT("ゲート射出")));
	});
}

#endif
