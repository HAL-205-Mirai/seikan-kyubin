#include "Delivery/Presentation/DestinationGuideWorld.h"

#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"

namespace DestinationGuide
{
	TArray<FExpresswayEnds> CollectExpressways(const UWorld& World, const AActor& Ship)
	{
		const USKKBExpresswayRiderComponent* Rider = Ship.FindComponentByClass<USKKBExpresswayRiderComponent>();
		const ASKKBExpressway* RiddenExpressway = Rider && Rider->GetRide() == ESKKBExpresswayRide::Riding ? Rider->GetExpressway() : nullptr;
		TArray<FExpresswayEnds> Expressways;
		for (const ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(&World))
		{
			const SKKBExpresswayMath::FShape Shape = Expressway->GetShape();
			Expressways.Add({ Shape.GateACm, Shape.GateBCm, Expressway == RiddenExpressway });
		}
		return Expressways;
	}

	TOptional<FTarget> FindTarget(UWorld& World, const AActor& Ship,
		const UOrderBoardComponent& Board, const UCargoShotComponent* Shots, const UDeliveryRouterComponent* Router)
	{
		TArray<FOrderId> OrdersInFlight;
		for (const FCargoShot& Shot : Shots ? Shots->GetShots() : TConstArrayView<FCargoShot>())
		{
			OrdersInFlight.Add(Shot.OrderId);
		}
		TArray<FStopLocation> Candidates;
		for (const FStop& Stop : CurrentStops(Board.GetOrders(), OrdersInFlight))
		{
			if (Stop.Kind == EStopKind::ShootingGate)
			{
				for (const FVector& GateLocation : Router ? Router->GetShootingGateLocations() : TArray<FVector>())
				{
					Candidates.Add({ Stop, GateLocation });
				}
			}
			else if (const APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(&World, Stop.Place.SystemId, Stop.Place.PlanetId))
			{
				Candidates.Add({ Stop, Planet->GetActorLocation() });
			}
		}
		return ChooseTarget(Ship.GetActorLocation(), Candidates, CollectExpressways(World, Ship));
	}
}
