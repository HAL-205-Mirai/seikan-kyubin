#include "Misc/AutomationTest.h"

#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Presentation/DeliveryHudBanner.h"
#include "Delivery/Round/DeliveryFact.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDeliveryHudBannerSpec, "SKKB.Delivery.HudBanner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	APawn* PlayerShip = nullptr;
	APawn* OtherShip = nullptr;

	TOptional<FHudBannerRequest> BannerFor(const FGameplayTag& Type, APawn* Ship) const
	{
		return DeliveryHudBanner::ForFact(MakeDeliveryFact(World, Type, Ship, FOrderId{ 1 }, nullptr, {}), PlayerShip);
	}

END_DEFINE_SPEC(FDeliveryHudBannerSpec)

void FDeliveryHudBannerSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		PlayerShip = World ? World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity) : nullptr;
		OtherShip = World ? World->SpawnActor<ADefaultPawn>(ADefaultPawn::StaticClass(), FTransform::Identity) : nullptr;
		TestNotNull(TEXT("player ship"), PlayerShip);
		TestNotNull(TEXT("other ship"), OtherShip);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		PlayerShip = nullptr;
		OtherShip = nullptr;
	});

	It("shows the pickup banner for the player's pickup", [this]()
	{
		const TOptional<FHudBannerRequest> Banner = BannerFor(DeliveryTags::CargoPickedUp, PlayerShip);
		TestTrue(TEXT("pickup"), Banner.IsSet() && Banner->Kind == EHudBannerKind::Pickup);
	});

	It("shows the delivery banner for the player's delivery", [this]()
	{
		const TOptional<FHudBannerRequest> Banner = BannerFor(DeliveryTags::CargoDelivered, PlayerShip);
		TestTrue(TEXT("delivery"), Banner.IsSet() && Banner->Kind == EHudBannerKind::Delivery);
	});

	It("shows the rule pickup banner for cargo with a requirement", [this]()
	{
		UCargoTypeDefinition* Frozen = NewObject<UCargoTypeDefinition>();
		Frozen->RuleTemplate = NewObject<UMinSpeedRule>(Frozen);
		const TOptional<FHudBannerRequest> Banner = DeliveryHudBanner::ForFact(
			MakeDeliveryFact(World, DeliveryTags::CargoPickedUp, PlayerShip, FOrderId{ 1 }, Frozen, {}), PlayerShip);
		TestTrue(TEXT("rule pickup"), Banner.IsSet() && Banner->Kind == EHudBannerKind::RulePickup);
	});

	It("shows the time limit pickup banner for express cargo", [this]()
	{
		UCargoTypeDefinition* Express = NewObject<UCargoTypeDefinition>();
		Express->RuleTemplate = NewObject<UTimeLimitRule>(Express);
		const TOptional<FHudBannerRequest> Banner = DeliveryHudBanner::ForFact(
			MakeDeliveryFact(World, DeliveryTags::CargoPickedUp, PlayerShip, FOrderId{ 1 }, Express, {}), PlayerShip);
		TestTrue(TEXT("time limit pickup"), Banner.IsSet() && Banner->Kind == EHudBannerKind::TimeLimitPickup);
	});

	It("shows the failed delivery banner for an express delivery over the limit", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.RuleResult = ECargoRuleResult::Failed;
		const TOptional<FHudBannerRequest> Banner = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("failed delivery"), Banner.IsSet() && Banner->Kind == EHudBannerKind::RuleFailedDelivery);
	});

	It("shows the perfect delivery banner for a successful gate shot", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.DeliveryMethod = EDestinationKind::GateShot;
		// The router marks an impact perfect; the method alone no longer decides the banner.
		Fact.bPerfect = true;
		const TOptional<FHudBannerRequest> NoRule = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("gate shot with no requirement"), NoRule.IsSet() && NoRule->Kind == EHudBannerKind::PerfectDelivery);
		Fact.RuleResult = ECargoRuleResult::Achieved;
		const TOptional<FHudBannerRequest> Achieved = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("gate shot with an achieved requirement"),
			Achieved.IsSet() && Achieved->Kind == EHudBannerKind::PerfectDelivery);
	});

	It("shows the perfect delivery banner for a Max Speed delivery marked perfect", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.bPerfect = true;
		const TOptional<FHudBannerRequest> Banner = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("perfect"), Banner.IsSet() && Banner->Kind == EHudBannerKind::PerfectDelivery);
		TestEqual(TEXT("ordinary route"), static_cast<int32>(Fact.DeliveryMethod), static_cast<int32>(EDestinationKind::ShipArrival));
	});

	It("keeps an ordinary delivery without the perfect mark", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.DeliveryMethod = EDestinationKind::GateShot;
		const TOptional<FHudBannerRequest> Banner = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("the method alone is not perfect"), Banner.IsSet() && Banner->Kind == EHudBannerKind::Delivery);
	});

	It("gives a failed requirement priority over the delivery method", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.RuleResult = ECargoRuleResult::Achieved;
		const TOptional<FHudBannerRequest> Achieved = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("an achieved requirement is a delivery"), Achieved.IsSet() && Achieved->Kind == EHudBannerKind::Delivery);
		Fact.RuleResult = ECargoRuleResult::Failed;
		const TOptional<FHudBannerRequest> Failed = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("ship arrival with a failed requirement"),
			Failed.IsSet() && Failed->Kind == EHudBannerKind::RuleFailedDelivery);
		Fact.DeliveryMethod = EDestinationKind::GateShot;
		const TOptional<FHudBannerRequest> FailedGateShot = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("gate shot with a failed requirement"),
			FailedGateShot.IsSet() && FailedGateShot->Kind == EHudBannerKind::RuleFailedDelivery);
	});

	It("carries the rule's own words for the pickup and for the failed delivery", [this]()
	{
		UCargoTypeDefinition* Express = NewObject<UCargoTypeDefinition>();
		UTimeLimitRule* Rule = NewObject<UTimeLimitRule>(Express);
		Rule->Hud.PickupBannerText = FText::FromString(TEXT("Rush"));
		Rule->Hud.FailedDeliveryBannerText = FText::FromString(TEXT("Late"));
		Express->RuleTemplate = Rule;

		const TOptional<FHudBannerRequest> Pickup = DeliveryHudBanner::ForFact(
			MakeDeliveryFact(World, DeliveryTags::CargoPickedUp, PlayerShip, FOrderId{ 1 }, Express, {}), PlayerShip);
		TestTrue(TEXT("pickup word"), Pickup.IsSet() && Pickup->Text.ToString() == TEXT("Rush"));

		FDeliveryFact Delivered = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, Express, {});
		Delivered.RuleResult = ECargoRuleResult::Achieved;
		const TOptional<FHudBannerRequest> Achieved = DeliveryHudBanner::ForFact(Delivered, PlayerShip);
		TestTrue(TEXT("a met rule keeps the delivery's own word"), Achieved.IsSet() && Achieved->Text.IsEmpty());

		Delivered.RuleResult = ECargoRuleResult::Failed;
		const TOptional<FHudBannerRequest> Failed = DeliveryHudBanner::ForFact(Delivered, PlayerShip);
		TestTrue(TEXT("failed delivery word"), Failed.IsSet() && Failed->Text.ToString() == TEXT("Late"));
	});

	It("carries no word for cargo without a rule", [this]()
	{
		const TOptional<FHudBannerRequest> Pickup = BannerFor(DeliveryTags::CargoPickedUp, PlayerShip);
		TestTrue(TEXT("pickup"), Pickup.IsSet() && Pickup->Text.IsEmpty());
		FDeliveryFact Delivered = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Delivered.RuleResult = ECargoRuleResult::Failed;
		const TOptional<FHudBannerRequest> Failed = DeliveryHudBanner::ForFact(Delivered, PlayerShip);
		TestTrue(TEXT("failed delivery"), Failed.IsSet() && Failed->Text.IsEmpty());
	});

	It("shows nothing for another ship's pickup or delivery", [this]()
	{
		TestFalse(TEXT("other ship's pickup"), BannerFor(DeliveryTags::CargoPickedUp, OtherShip).IsSet());
		TestFalse(TEXT("other ship's delivery"), BannerFor(DeliveryTags::CargoDelivered, OtherShip).IsSet());
		TestFalse(TEXT("a fact without a ship"), BannerFor(DeliveryTags::CargoDelivered, nullptr).IsSet());
	});

	It("shows nothing for the other facts of the round", [this]()
	{
		for (const FGameplayTag& Type : { DeliveryTags::OrderOffered.GetTag(), DeliveryTags::OrderCompleted.GetTag(),
			DeliveryTags::CargoDropped.GetTag(), DeliveryTags::CargoLaunched.GetTag() })
		{
			TestFalse(Type.ToString(), BannerFor(Type, PlayerShip).IsSet());
		}
	});
}

#endif
