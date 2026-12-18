#include "Delivery/Ship/CarriedCargoVisualComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Presentation/CarriedCargoEffect.h"
#include "Delivery/Presentation/CarriedCargoMotion.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/CargoShotVisualComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "FlightShipPawn.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/StellarSystemActor.h"

namespace
{
	void EndEffect(const FCarriedCargoMesh& Carried)
	{
		if (Carried.Effect)
		{
			Carried.Effect->End();
		}
	}

	const UCargoRule* FindRuleOfOrder(const UWorld* World, FOrderId OrderId)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		const UOrderBoardComponent* Board = GameState ? GameState->FindComponentByClass<UOrderBoardComponent>() : nullptr;
		const UDeliveryOrder* Order = Board ? Board->FindOrder(OrderId) : nullptr;
		return Order ? Order->GetRule() : nullptr;
	}

	/** Children an effect added take the body's lighting channels, as the body takes the ship model's. */
	void ShareLightingChannels(const UStaticMeshComponent& Body)
	{
		TArray<USceneComponent*> Children;
		Body.GetChildrenComponents(true, Children);
		for (USceneComponent* Child : Children)
		{
			if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Child))
			{
				Primitive->SetLightingChannels(Body.LightingChannels.bChannel0, Body.LightingChannels.bChannel1, Body.LightingChannels.bChannel2);
			}
		}
	}
}

UCarriedCargoVisualComponent::UCarriedCargoVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// The ship's body moves in async physics; the lag reads it after that sync, or it trails a frame and jitters.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UCarriedCargoVisualComponent::BeginPlay()
{
	Super::BeginPlay();
	// The lag reads this frame's bank and pitch, so it ticks after the ship.
	AddTickPrerequisiteActor(GetOwner());
}

void UCarriedCargoVisualComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AdvanceCarryMotion(DeltaTime);
	AdvanceEffects(DeltaTime);
	AdvanceWithdrawals(DeltaTime);
}

void UCarriedCargoVisualComponent::AdvanceCarryMotion(const float DeltaSeconds)
{
	CarryElapsedS += DeltaSeconds;
	const AActor* Owner = GetOwner();
	const UCargoHandoverMotionComponent* Handover = Owner->FindComponentByClass<UCargoHandoverMotionComponent>();
	const bool bHandoverOwnsTheMeshes = Handover && Handover->IsPlaying();
	const float ShipSpeedCmS = Owner->GetVelocity().Size();
	const FQuat FlightDirection = Owner->GetRootComponent()->GetComponentQuat();
	for (TPair<int32, FCarriedCargoMesh>& Entry : CargoByItem)
	{
		FCarriedCargoMesh& Carried = Entry.Value;
		const UCarriedCargoMotion* Motion = Carried.Type ? Carried.Type->CarryMotion : nullptr;
		if (!Motion || !Carried.Mesh)
		{
			continue;
		}
		if (bHandoverOwnsTheMeshes)
		{
			Carried.RollDeg.Reset();
			continue;
		}
		const USceneComponent* Model = Carried.Mesh->GetAttachParent();
		const float FloatShare = CarriedCargoMotion::GetFloatShare(*Motion, ShipSpeedCmS);
		const FVector Centre = Model->GetComponentLocation();
		const FQuat FollowedModel = CarriedCargoMotion::FollowRoll(*Motion, Carried.RollDeg, FlightDirection, Model->GetComponentQuat(), DeltaSeconds);
		const FVector Place = Centre + FollowedModel.RotateVector(
			CarriedCargoMotion::GetPlaceOnShip(*Motion, Carried.Type->Look.RelativeOffset, FloatShare));
		const FVector Bob = (Place - Centre).GetSafeNormal() * CarriedCargoMotion::GetBobCm(*Motion, FloatShare, CarryElapsedS);
		const FVector2D SwayDeg = CarriedCargoMotion::GetSwayDeg(*Motion, FloatShare, CarryElapsedS);
		Carried.Mesh->SetWorldLocationAndRotation(Place + Bob, FollowedModel * FRotator(SwayDeg.X, 0.0, SwayDeg.Y).Quaternion());
	}
}

void UCarriedCargoVisualComponent::AdvanceEffects(const float DeltaSeconds)
{
	const AActor* Owner = GetOwner();
	const USceneComponent* Root = Owner->GetRootComponent();
	const FCarriedCargoEffectFrame Frame{ Root->GetComponentLocation(), Root->GetForwardVector(), static_cast<float>(Owner->GetVelocity().Size()) };
	for (const TPair<int32, FCarriedCargoMesh>& Entry : CargoByItem)
	{
		if (Entry.Value.Effect)
		{
			Entry.Value.Effect->Advance(DeltaSeconds, Frame);
		}
	}
}

void UCarriedCargoVisualComponent::AdvanceWithdrawals(const float DeltaSeconds)
{
	for (FWithdrawingCargoMesh& Entry : Withdrawing)
	{
		Entry.ElapsedS += DeltaSeconds;
		if (!Entry.Mesh)
		{
			continue;
		}
		const float LinearAlpha = WithdrawAbsorbS > 0.f ? FMath::Clamp(Entry.ElapsedS / WithdrawAbsorbS, 0.f, 1.f) : 1.f;
		const double Alpha = FMath::InterpEaseIn(0.0, 1.0, double(LinearAlpha), 2.0);
		Entry.Mesh->SetRelativeLocation(FMath::Lerp(Entry.FromRelativeLocation, FVector::ZeroVector, Alpha));
		Entry.Mesh->SetRelativeScale3D(FMath::Lerp(Entry.FromRelativeScale, FVector::ZeroVector, Alpha));
		if (LinearAlpha >= 1.f)
		{
			FCarriedCargoLook::DestroyMeshComponent(Entry.Mesh);
			Entry.Mesh = nullptr;
		}
	}
	Withdrawing.RemoveAll([](const FWithdrawingCargoMesh& Entry) { return !Entry.Mesh; });
}

void UCarriedCargoVisualComponent::BeginWithdrawal(FCargoItemId ItemId)
{
	FCarriedCargoMesh Carried;
	if (!CargoByItem.RemoveAndCopyValue(ItemId.Value, Carried) || !Carried.Mesh)
	{
		return;
	}
	EndEffect(Carried);
	Withdrawing.Add({ Carried.Mesh, Carried.Mesh->GetRelativeLocation(), Carried.Mesh->GetRelativeScale3D(), 0.f });
}

void UCarriedCargoVisualComponent::AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At)
{
	const UCargoTypeDefinition* CargoType = Item.Type;
	AActor* Owner = GetOwner();
	UStaticMeshComponent* Cargo = CargoType ? CargoType->Look.NewMeshComponent(*Owner) : nullptr;
	if (!Cargo)
	{
		return;
	}
	const FCarriedCargoLook& Look = CargoType->Look;
	const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(Owner);
	Cargo->SetupAttachment(Ship ? Ship->GetVisualRoot() : Owner->GetRootComponent());
	Cargo->SetRelativeLocation(Look.RelativeOffset);
	Cargo->SetRelativeScale3D(Look.Scale);
	if (const ASKKBShipPawn* LitShip = Cast<ASKKBShipPawn>(Owner))
	{
		// The ship's light rig lights a channel of its own; the cargo takes the model's channels to be lit like it.
		Cargo->LightingChannels = LitShip->GetShipModel()->LightingChannels;
	}
	Cargo->RegisterComponent();
	DestroyMeshOfItem(Item.Id);
	UCarriedCargoEffect* Effect = Look.Effect ? DuplicateObject(Look.Effect.Get(), this) : nullptr;
	if (Effect)
	{
		Effect->Begin(*Cargo, FindRuleOfOrder(GetWorld(), Item.OrderId));
		ShareLightingChannels(*Cargo);
	}
	CargoByItem.Add(Item.Id.Value, FCarriedCargoMesh{ Cargo, CargoType, Effect, Item.OrderId });
	PlayHandoverMotion(CargoType->PickupMotion, Cargo, At, CargoType->TypeId);
}

void UCarriedCargoVisualComponent::DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At)
{
	if (Reason == ECargoDetachReason::Dropped || Reason == ECargoDetachReason::Launched || Reason == ECargoDetachReason::Withdrawn)
	{
		if (UCargoHandoverMotionComponent* Motion = GetOwner()->FindComponentByClass<UCargoHandoverMotionComponent>())
		{
			Motion->Cancel();
		}
		if (Reason == ECargoDetachReason::Withdrawn)
		{
			BeginWithdrawal(ItemId);
		}
		else if (Reason == ECargoDetachReason::Dropped || !HandMeshToCargoShotVisual(ItemId))
		{
			DestroyMeshOfItem(ItemId);
		}
		return;
	}
	const FCarriedCargoMesh* Carried = CargoByItem.Find(ItemId.Value);
	if (Carried && Carried->Mesh && Carried->Type && PlayHandoverMotion(Carried->Type->DeliveryMotion, Carried->Mesh, At, Carried->Type->TypeId))
	{
		EndEffect(*Carried);
		CargoByItem.Remove(ItemId.Value);
		return;
	}
	DestroyMeshOfItem(ItemId);
}

void UCarriedCargoVisualComponent::DestroyMeshOfItem(FCargoItemId ItemId)
{
	FCarriedCargoMesh Carried;
	if (CargoByItem.RemoveAndCopyValue(ItemId.Value, Carried) && Carried.Mesh)
	{
		EndEffect(Carried);
		FCarriedCargoLook::DestroyMeshComponent(Carried.Mesh);
	}
}

bool UCarriedCargoVisualComponent::HandMeshToCargoShotVisual(FCargoItemId ItemId)
{
	const ASKKBGameState* GameState = GetWorld()->GetGameState<ASKKBGameState>();
	UCargoShotVisualComponent* ShotVisual = GameState ? GameState->GetCargoShotVisual() : nullptr;
	FCarriedCargoMesh Carried;
	if (!ShotVisual || !CargoByItem.RemoveAndCopyValue(ItemId.Value, Carried) || !Carried.Mesh)
	{
		return false;
	}
	EndEffect(Carried);
	ShotVisual->AdoptCargoMesh(Carried.OrderId, Carried.Mesh, GetOwner()->GetVelocity());
	return true;
}

bool UCarriedCargoVisualComponent::PlayHandoverMotion(const USpinHandoverMotion* Motion, UStaticMeshComponent* Mesh,
	const FDeliveryPlaceRef& At, FGameplayTag CargoTypeId) const
{
	UCargoHandoverMotionComponent* MotionComponent = GetOwner()->FindComponentByClass<UCargoHandoverMotionComponent>();
	APlanet* Planet = Motion && MotionComponent ? AStellarSystemActor::FindPlanetInWorld(GetWorld(), At.SystemId, At.PlanetId) : nullptr;
	if (!Planet)
	{
		return false;
	}
	MotionComponent->Play(*Motion, Mesh, Planet, CargoTypeId);
	return true;
}

void UCarriedCargoVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const TPair<int32, FCarriedCargoMesh>& Entry : CargoByItem)
	{
		EndEffect(Entry.Value);
		FCarriedCargoLook::DestroyMeshComponent(Entry.Value.Mesh);
	}
	CargoByItem.Reset();
	for (const FWithdrawingCargoMesh& Entry : Withdrawing)
	{
		FCarriedCargoLook::DestroyMeshComponent(Entry.Mesh);
	}
	Withdrawing.Reset();
	Super::EndPlay(EndPlayReason);
}
