#include "UI/Hud/SKKBHudPlanetTagWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/PlayerCameraManager.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UI/Hud/SKKBHudPlanetTagCardWidget.h"
#include "UI/Hud/SKKBHudWaypointFrame.h"
#include "UI/Hud/SKKBHudWaypointLayerWidget.h"
#include "UI/Hud/SKKBHudWaypointRanges.h"

void USKKBHudPlanetTagWidget::SetAvoidedWidgets(TConstArrayView<UWidget*> Widgets)
{
	AvoidedWidgets.Reset();
	for (UWidget* Widget : Widgets)
	{
		AvoidedWidgets.Add(Widget);
	}
}

void USKKBHudPlanetTagWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2D LayerSize = MyGeometry.GetLocalSize();
	const TArray<FPlanetOnScreen> Planets = FindPlanets(LayerSize);
	const TArray<FBox2D> HudPanels = SKKBHudWaypoint::VisibleRectsInLayer(AvoidedWidgets, MyGeometry);

	struct FTarget
	{
		SKKBHudPlanetTag::FPlacement Spot;
		FVector2D Anchor;
		FVector2D CardSize;
	};
	TMap<int32, FTarget> TargetByCard;
	TArray<FBox2D> NearerCards;
	for (const FPlanetOnScreen& Tagged : Planets)
	{
		const int32 CardIndex = CardIndexFor(*Tagged.Planet);
		const FCard& Card = CardPool[CardIndex];
		Card.Widget->Show(*Tagged.Planet, Tagged.Name);
		Card.Widget->ForceLayoutPrepass();
		const FVector2D CardSize = Card.Widget->GetDesiredSize();

		TArray<FBox2D> Blockers(HudPanels);
		Blockers.Append(NearerCards);
		const FVector2D CurrentOffset = Card.State.bHasPosition ? Card.State.Offset : FVector2D::ZeroVector;
		const SKKBHudPlanetTag::FPlacement Spot = SKKBHudPlanetTag::Place(Tagged.Anchor, CardSize, LayerSize, Tuning, CurrentOffset, Blockers);
		NearerCards.Add(Spot.CardBounds);
		TargetByCard.Add(CardIndex, { Spot, Tagged.Anchor, CardSize });
	}

	const TOptional<FBox2D> ShipBox = FindShipBox();
	for (int32 CardIndex = 0; CardIndex < CardPool.Num(); ++CardIndex)
	{
		FCard& Card = CardPool[CardIndex];
		const FTarget* Target = TargetByCard.Find(CardIndex);
		const bool bOverShip = Target && SKKBHudPlanetTag::CoversShip(Target->Spot.IdealTopLeft + Target->Spot.Offset, Target->CardSize, ShipBox);
		Card.State = SKKBHudPlanetTag::StepCard(Card.State, Target ? TOptional<SKKBHudPlanetTag::FPlacement>(Target->Spot) : TOptional<SKKBHudPlanetTag::FPlacement>(), bOverShip, InDeltaTime, Tuning);
		const FVector2D TopLeft(FMath::RoundToDouble(Card.State.TopLeft.X), FMath::RoundToDouble(Card.State.TopLeft.Y));
		if (Target)
		{
			Card.Leader = SKKBHudPlanetTag::LeaderOf(Target->Anchor, TopLeft, Target->CardSize, LayerSize, Tuning);
		}
		Cast<UCanvasPanelSlot>(Card.Widget->Slot)->SetPosition(TopLeft);
		Card.Widget->SetRenderOpacity(Card.State.Opacity * Card.State.ShipDim);
		Card.Widget->SetVisibility(Card.State.Opacity > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (!Target && !Card.State.bHasPosition)
		{
			Card.Planet.Reset();
		}
	}
}

int32 USKKBHudPlanetTagWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 PaintLayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FSlateRoundedBoxBrush DotBrush(FLinearColor::White, LeaderDotRadius);
	const FVector2D DotSize(LeaderDotRadius * 2.f);
	for (const FCard& Card : CardPool)
	{
		if (Card.State.Opacity <= 0.f || !Card.Leader)
		{
			continue;
		}
		const SKKBHudPlanetTag::FLeader& Leader = *Card.Leader;
		const float PaintOpacity = Card.State.Opacity * Card.State.ShipDim * InWidgetStyle.GetColorAndOpacityTint().A;
		for (const auto& [Offset, Colour] : { TPair<FVector2D, FLinearColor>(LeaderShadowOffset, LeaderShadowColour), TPair<FVector2D, FLinearColor>(FVector2D::ZeroVector, LeaderColour) })
		{
			const FLinearColor Faded = Colour.CopyWithNewOpacity(Colour.A * PaintOpacity);
			const TArray<FVector2f> Points = { FVector2f(Leader.Start + Offset), FVector2f(Leader.End + Offset) };
			FSlateDrawElement::MakeLines(OutDrawElements, PaintLayerId, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Faded, true, LeaderThickness);
			FSlateDrawElement::MakeBox(OutDrawElements, PaintLayerId,
				AllottedGeometry.ToPaintGeometry(DotSize, FSlateLayoutTransform(Leader.Start + Offset - DotSize * 0.5)), &DotBrush, ESlateDrawEffect::None, Faded);
		}
	}
	return PaintLayerId;
}

TArray<USKKBHudPlanetTagWidget::FPlanetOnScreen> USKKBHudPlanetTagWidget::FindPlanets(const FVector2D& LayerSize) const
{
	TArray<FPlanetOnScreen> Planets;
	APlayerController* Player = GetOwningPlayer();
	const APawn* Ship = Player ? Player->GetPawn() : nullptr;
	if (!Ranges || !Ship || !Player->PlayerCameraManager)
	{
		return Planets;
	}
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	const FRotator ViewRotation = Player->PlayerCameraManager->GetCameraRotation();
	const FSKKBHudWaypointBands Bands = Ranges->GetBands();
	using SKKBHudPlanetTag::ESide;

	for (const AStellarSystemActor* System : TActorRange<AStellarSystemActor>(GetWorld()))
	{
		if (!System->Definition)
		{
			continue;
		}
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : System->GetPlanets())
		{
			const APlanet* Planet = Entry.Value;
			if (!Planet)
			{
				continue;
			}
			const FVector Centre = Planet->GetActorLocation();
			const double RadiusCm = Planet->GetBodyRadiusCm();
			if (FVector::Distance(Eye, Centre) <= RadiusCm + GNearClippingPlane)
			{
				continue;
			}
			FPlanetOnScreen OnScreen;
			OnScreen.Planet = Planet;
			OnScreen.DistanceCm = FMath::Max(0.0, FVector::Distance(Ship->GetActorLocation(), Centre) - RadiusCm);
			if (!Planet->GetCargoReceiver() || !System->FindPlanetAttributes(Entry.Key)
				|| SKKBHudWaypoint::RangeOf(OnScreen.DistanceCm / 100.0, Bands) != ESKKBHudWaypointRange::Close)
			{
				continue;
			}
			const auto ProjectRim = [&](ESide Side, double AngleDeg, FVector2D& OutPosition)
			{
				const FVector Rim = SKKBHudPlanetTag::RimPoint(Centre, RadiusCm, Eye, ViewRotation, Side, AngleDeg);
				return UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Player, Rim, OutPosition, true);
			};
			// ponytail: the box of the four axis points of the outline, a little inside the projected ellipse's true box off the screen centre.
			FVector2D OutlinePoints[4];
			if (ProjectRim(ESide::Right, 0.0, OutlinePoints[0]) && ProjectRim(ESide::Left, 0.0, OutlinePoints[1])
				&& ProjectRim(ESide::Right, 90.0, OutlinePoints[2]) && ProjectRim(ESide::Right, -90.0, OutlinePoints[3]))
			{
				OnScreen.Outline = FBox2D(OutlinePoints, 4);
				if (!OnScreen.Outline.Intersect(FBox2D(FVector2D::ZeroVector, LayerSize)))
				{
					continue;
				}
				OnScreen.Anchor = OutlinePoints[3];
			}
			else
			{
				FVector2D CentreOnLayer;
				if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Player, Centre, CentreOnLayer, true))
				{
					continue;
				}
				OnScreen.Anchor = FVector2D(CentreOnLayer.X, LayerSize.Y);
			}
			OnScreen.Name = AStellarSystemActor::FindPlanetDisplayNameInWorld(GetWorld(), System->Definition->GetFName(), Entry.Key);
			Planets.Add(MoveTemp(OnScreen));
		}
	}
	Planets.Sort([](const FPlanetOnScreen& A, const FPlanetOnScreen& B) { return A.DistanceCm < B.DistanceCm; });
	return Planets;
}

TOptional<FBox2D> USKKBHudPlanetTagWidget::FindShipBox() const
{
	APlayerController* Player = GetOwningPlayer();
	const ASKKBShipPawn* Ship = Player ? Cast<ASKKBShipPawn>(Player->GetPawn()) : nullptr;
	if (!Ship)
	{
		return {};
	}
	// Each part's own box, turned with the part: the world-aligned box of a turned ship reaches well past its wing tips.
	FBox2D ShipBox(ForceInit);
	for (int32 PartIndex = 0; PartIndex < static_cast<int32>(ESKKBShipPart::Count); ++PartIndex)
	{
		const UStaticMeshComponent* Part = Ship->GetPartComponent(static_cast<ESKKBShipPart>(PartIndex));
		if (!Part || !Part->GetStaticMesh())
		{
			continue;
		}
		const FBox MeshBox = Part->GetStaticMesh()->GetBoundingBox();
		const FVector Origin = MeshBox.GetCenter();
		const FVector Extent = MeshBox.GetExtent();
		for (int32 CornerIndex = 0; CornerIndex < 8; ++CornerIndex)
		{
			const FVector Corner = Origin + Extent * FVector((CornerIndex & 1) ? 1.0 : -1.0, (CornerIndex & 2) ? 1.0 : -1.0, (CornerIndex & 4) ? 1.0 : -1.0);
			FVector2D OnLayer;
			if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Player, Part->GetComponentTransform().TransformPosition(Corner), OnLayer, true))
			{
				return {};
			}
			ShipBox += OnLayer;
		}
	}
	return ShipBox.bIsValid ? TOptional<FBox2D>(ShipBox) : TOptional<FBox2D>();
}

int32 USKKBHudPlanetTagWidget::CardIndexFor(const APlanet& Planet)
{
	const int32 Existing = CardPool.IndexOfByPredicate([&Planet](const FCard& Card) { return Card.Planet.Get() == &Planet; });
	if (Existing != INDEX_NONE)
	{
		return Existing;
	}
	const int32 Free = CardPool.IndexOfByPredicate([](const FCard& Card) { return !Card.Planet.IsValid() && Card.State.Opacity <= 0.f; });
	if (Free != INDEX_NONE)
	{
		CardPool[Free].Planet = &Planet;
		return Free;
	}
	USKKBHudPlanetTagCardWidget* Widget = CreateWidget<USKKBHudPlanetTagCardWidget>(this, CardClass);
	TagCanvas->AddChildToCanvas(Widget)->SetAutoSize(true);
	Widget->SetRenderOpacity(0.f);
	Widget->SetVisibility(ESlateVisibility::Hidden);
	FCard& Card = CardPool.AddDefaulted_GetRef();
	Card.Planet = &Planet;
	Card.Widget = Widget;
	return CardPool.Num() - 1;
}
