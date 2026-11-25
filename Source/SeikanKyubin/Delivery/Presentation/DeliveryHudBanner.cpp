#include "Delivery/Presentation/DeliveryHudBanner.h"

#include "Delivery/Round/DeliveryFact.h"
#include "Delivery/Round/DeliveryTags.h"

namespace DeliveryHudBanner
{
	TOptional<EHudBannerKind> ForFact(const FDeliveryFact& Fact, const APawn* PlayerShip)
	{
		if (!PlayerShip || Fact.Ship.Get() != PlayerShip)
		{
			return {};
		}
		if (Fact.Type == DeliveryTags::CargoPickedUp)
		{
			const UCargoTypeDefinition* CargoType = Fact.CargoType.Get();
			return CargoType && CargoType->RuleTemplate ? EHudBannerKind::RulePickup : EHudBannerKind::Pickup;
		}
		if (Fact.Type == DeliveryTags::CargoDelivered)
		{
			return Fact.RuleResult == ECargoRuleResult::Failed ? EHudBannerKind::RuleFailedDelivery : EHudBannerKind::Delivery;
		}
		return {};
	}
}
