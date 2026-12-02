#include "Delivery/Presentation/DeliveryHudBanner.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Round/DeliveryFact.h"
#include "Delivery/Round/DeliveryTags.h"

namespace DeliveryHudBanner
{
	TOptional<FHudBannerRequest> ForFact(const FDeliveryFact& Fact, const APawn* PlayerShip)
	{
		if (!PlayerShip || Fact.Ship.Get() != PlayerShip)
		{
			return {};
		}
		const UCargoTypeDefinition* CargoType = Fact.CargoType.Get();
		const UCargoRule* Rule = CargoType ? CargoType->RuleTemplate.Get() : nullptr;
		if (Fact.Type == DeliveryTags::CargoPickedUp)
		{
			return Rule ? FHudBannerRequest(Rule->PickupBannerKind(), Rule->Hud.PickupBannerText)
						: FHudBannerRequest(EHudBannerKind::Pickup);
		}
		if (Fact.Type == DeliveryTags::CargoDelivered)
		{
			if (Fact.RuleResult == ECargoRuleResult::Failed)
			{
				return FHudBannerRequest(EHudBannerKind::RuleFailedDelivery, Rule ? Rule->Hud.FailedDeliveryBannerText : FText());
			}
			return FHudBannerRequest(
				Fact.DeliveryMethod == EDestinationKind::GateShot ? EHudBannerKind::PerfectDelivery : EHudBannerKind::Delivery);
		}
		return {};
	}
}
