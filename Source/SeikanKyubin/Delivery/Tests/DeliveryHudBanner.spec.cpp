#include "Misc/AutomationTest.h"

#include "Delivery/Orders/MinSpeedRule.h"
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

	TOptional<EHudBannerKind> BannerFor(const FGameplayTag& Type, APawn* Ship) const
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
		const TOptional<EHudBannerKind> Banner = BannerFor(DeliveryTags::CargoPickedUp, PlayerShip);
		TestTrue(TEXT("pickup"), Banner.IsSet() && *Banner == EHudBannerKind::Pickup);
	});

	It("shows the delivery banner for the player's delivery", [this]()
	{
		const TOptional<EHudBannerKind> Banner = BannerFor(DeliveryTags::CargoDelivered, PlayerShip);
		TestTrue(TEXT("delivery"), Banner.IsSet() && *Banner == EHudBannerKind::Delivery);
	});

	It("shows the rule pickup banner for cargo with a requirement", [this]()
	{
		UCargoTypeDefinition* Frozen = NewObject<UCargoTypeDefinition>();
		Frozen->RuleTemplate = NewObject<UMinSpeedRule>(Frozen);
		const TOptional<EHudBannerKind> Banner = DeliveryHudBanner::ForFact(
			MakeDeliveryFact(World, DeliveryTags::CargoPickedUp, PlayerShip, FOrderId{ 1 }, Frozen, {}), PlayerShip);
		TestTrue(TEXT("rule pickup"), Banner.IsSet() && *Banner == EHudBannerKind::RulePickup);
	});

	It("shows the perfect delivery banner for a successful gate shot", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.DeliveryMethod = EDestinationKind::GateShot;
		const TOptional<EHudBannerKind> NoRule = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("gate shot with no requirement"), NoRule.IsSet() && *NoRule == EHudBannerKind::PerfectDelivery);
		Fact.RuleResult = ECargoRuleResult::Achieved;
		const TOptional<EHudBannerKind> Achieved = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("gate shot with an achieved requirement"),
			Achieved.IsSet() && *Achieved == EHudBannerKind::PerfectDelivery);
	});

	It("gives a failed requirement priority over the delivery method", [this]()
	{
		FDeliveryFact Fact = MakeDeliveryFact(World, DeliveryTags::CargoDelivered, PlayerShip, FOrderId{ 1 }, nullptr, {});
		Fact.RuleResult = ECargoRuleResult::Achieved;
		const TOptional<EHudBannerKind> Achieved = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("an achieved requirement is a delivery"), Achieved.IsSet() && *Achieved == EHudBannerKind::Delivery);
		Fact.RuleResult = ECargoRuleResult::Failed;
		const TOptional<EHudBannerKind> Failed = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("ship arrival with a failed requirement"),
			Failed.IsSet() && *Failed == EHudBannerKind::RuleFailedDelivery);
		Fact.DeliveryMethod = EDestinationKind::GateShot;
		const TOptional<EHudBannerKind> FailedGateShot = DeliveryHudBanner::ForFact(Fact, PlayerShip);
		TestTrue(TEXT("gate shot with a failed requirement"),
			FailedGateShot.IsSet() && *FailedGateShot == EHudBannerKind::RuleFailedDelivery);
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
