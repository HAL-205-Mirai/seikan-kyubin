#include "UI/Hud/SKKBHudDestinationArrowWidget.h"

#include "Camera/PlayerCameraManager.h"
#include "Delivery/Presentation/DestinationGuide.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Flight/Game/SKKBGameState.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Styling/CoreStyle.h"

void USKKBHudDestinationArrowWidget::Refresh(float DeltaSeconds)
{
	const APlayerController* Player = GetOwningPlayer();
	const TOptional<FVector> TargetDirection = Player && Player->PlayerCameraManager ? FindDirectionInWorld() : TOptional<FVector>();
	if (TargetDirection)
	{
		ShownDirectionInWorld = ShownDirectionInWorld
			? SKKBHudDestinationArrow::TurnedToward(*ShownDirectionInWorld, *TargetDirection, View.TurnInterpSpeed, DeltaSeconds)
			: *TargetDirection;
		DirectionInCameraSpace = Player->PlayerCameraManager->GetCameraRotation().UnrotateVector(*ShownDirectionInWorld);
	}
	else
	{
		ShownDirectionInWorld.Reset();
		DirectionInCameraSpace.Reset();
	}
	SetVisibility(DirectionInCameraSpace.IsSet() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
}

int32 USKKBHudDestinationArrowWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 ChildrenLayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const FSlateBrush* const WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	if (!DirectionInCameraSpace || !WhiteBrush)
	{
		return ChildrenLayerId;
	}

	const TArray<FSKKBHudDestinationArrowFace> Faces = SKKBHudDestinationArrow::Build(*DirectionInCameraSpace, Shape, View, Stroke, AllottedGeometry.GetLocalSize());
	if (Faces.IsEmpty())
	{
		return ChildrenLayerId;
	}
	const float WidgetOpacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();

	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indexes;
	const auto AppendTriangles = [&](TConstArrayView<FVector2D> Points, FLinearColor Colour)
	{
		Colour.A *= WidgetOpacity;
		for (const FVector2D& Point : Points)
		{
			Indexes.Add(static_cast<SlateIndex>(Vertices.Num()));
			Vertices.Add(FSlateVertex::Make(Transform, FVector2f(Point), FVector2f(0.5f, 0.5f), Colour.ToFColor(true)));
		}
	};
	for (const FSKKBHudDestinationArrowFace& Face : Faces)
	{
		AppendTriangles(TConstArrayView<FVector2D>(Face.Fill.GetData(), 3), ColorOf(Face.Face));
		AppendTriangles(Face.Outline, LineColor);
	}

	const int32 ArrowLayerId = ChildrenLayerId + 1;
	// Fetched per call: the renderer owns the handle, so a cached one dangles after a device loss or renderer re-init.
	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*WhiteBrush);
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, ArrowLayerId, White, Vertices, Indexes, nullptr, 0, 0);
	return ArrowLayerId;
}

FLinearColor USKKBHudDestinationArrowWidget::ColorOf(ESKKBHudDestinationArrowFace Face) const
{
	switch (Face)
	{
	case ESKKBHudDestinationArrowFace::LeftWing:
		return LeftWingColor;
	case ESKKBHudDestinationArrowFace::RightWing:
		return RightWingColor;
	default:
		return KeelColor;
	}
}

TOptional<FVector> USKKBHudDestinationArrowWidget::FindDirectionInWorld() const
{
	const UWorld* World = GetWorld();
	const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	const ASKKBGameState* GameState = World ? World->GetGameState<ASKKBGameState>() : nullptr;
	if (!Ship || !GameState)
	{
		return {};
	}
	TArray<FOrderId> OrdersInFlight;
	for (const FCargoShot& Shot : GameState->GetCargoShot()->GetShots())
	{
		OrdersInFlight.Add(Shot.OrderId);
	}
	TArray<FVector> StopLocations;
	for (const DestinationGuide::FStop& Stop : DestinationGuide::CurrentStops(GameState->GetOrderBoard()->GetOrders(), OrdersInFlight))
	{
		if (Stop.Kind == DestinationGuide::EStopKind::ShootingGate)
		{
			StopLocations.Append(GameState->GetDeliveryRouter()->GetShootingGateLocations());
		}
		else if (const APlanet* Planet = AStellarSystemActor::FindPlanetInWorld(World, Stop.Place.SystemId, Stop.Place.PlanetId))
		{
			StopLocations.Add(Planet->GetActorLocation());
		}
	}
	TArray<FVector> PlanetLocations;
	for (const APlanet* Planet : TActorRange<APlanet>(World))
	{
		PlanetLocations.Add(Planet->GetActorLocation());
	}
	TArray<DestinationGuide::FExpresswayEnds> Expressways;
	for (const ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(World))
	{
		const SKKBExpresswayMath::FShape ExpresswayShape = Expressway->GetShape();
		Expressways.Add({ ExpresswayShape.GateACm, ExpresswayShape.GateBCm });
	}
	const FVector ShipLocation = Ship->GetActorLocation();
	const TOptional<FVector> Destination = DestinationGuide::NextWaypoint(ShipLocation, SKKBHudDestinationArrow::Destinations(StopLocations, PlanetLocations), Expressways);
	const FVector Direction = Destination ? (*Destination - ShipLocation).GetSafeNormal() : FVector::ZeroVector;
	return Direction.IsZero() ? TOptional<FVector>() : Direction;
}
