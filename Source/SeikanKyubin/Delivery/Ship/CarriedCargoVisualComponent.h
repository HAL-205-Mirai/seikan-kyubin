#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Ship/CargoCarrierVisual.h"
#include "GameplayTagContainer.h"
#include "CarriedCargoVisualComponent.generated.h"

class UCargoTypeDefinition;
class UCarriedCargoEffect;
class UStaticMeshComponent;
class USpinHandoverMotion;

/** One carried item's mesh and the type it was built from. */
USTRUCT()
struct FCarriedCargoMesh
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<const UCargoTypeDefinition> Type;

	/** This item's copy of the type's Look.Effect; null when the type has none. */
	UPROPERTY(Transient)
	TObjectPtr<UCarriedCargoEffect> Effect;

	FOrderId OrderId;

	/** The ship model's roll as the cargo has followed it, in degrees; unset until its first step. */
	TOptional<float> RollDeg;
};

/** A withdrawn item's mesh on its way into the ship's centre, from where it was when the round took it. */
USTRUCT()
struct FWithdrawingCargoMesh
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector FromRelativeLocation = FVector::ZeroVector;
	FVector FromRelativeScale = FVector::OneVector;
	float ElapsedS = 0.f;
};

/**
 * Shows each carried item as a static mesh on the ship's visual root, from the item type's Look. A type with a
 * CarryMotion moves its mesh by it every frame, after the ship, except while a handover motion plays. When the type has a
 * pickup or delivery motion and the place's planet exists, the owner's UCargoHandoverMotionComponent plays it with
 * the mesh; a delivered mesh is handed over to it instead of being destroyed. A drop or a launch cancels a running
 * motion; a launched mesh is detached and handed over to the game state's UCargoShotVisualComponent, which flies it on.
 * A dropped mesh, or a launched one in a world without that component, is destroyed at once. A withdrawn mesh shrinks
 * into the ship's centre over WithdrawAbsorbS, slow first, then is destroyed.
 */
UCLASS(ClassGroup = (Delivery))
class SEIKANKYUBIN_API UCarriedCargoVisualComponent : public UActorComponent, public ICargoCarrierVisual
{
	GENERATED_BODY()

public:
	UCarriedCargoVisualComponent();

	virtual void AttachCargo(const FCargoItem& Item, const FDeliveryPlaceRef& At) override;
	virtual void DetachCargo(FCargoItemId ItemId, ECargoDetachReason Reason, const FDeliveryPlaceRef& At) override;

	/** Moves every mesh whose type has a CarryMotion one step; TickComponent calls it with the frame time. */
	void AdvanceCarryMotion(float DeltaSeconds);

	/** Draws every withdrawn mesh one step into the ship's centre and destroys it on arrival; TickComponent calls it. */
	void AdvanceWithdrawals(float DeltaSeconds);

	/** Advances the effect of every carried item with the ship's pose and speed; TickComponent calls it with the frame time. */
	void AdvanceEffects(float DeltaSeconds);

	int32 GetWithdrawingCount() const { return Withdrawing.Num(); }

	/** Game seconds a withdrawn mesh takes to shrink into the ship's centre. */
	UPROPERTY(EditAnywhere, Category = "Delivery", meta = (ClampMin = "0", Units = "s"))
	float WithdrawAbsorbS = 0.4f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void DestroyMeshOfItem(FCargoItemId ItemId);
	void BeginWithdrawal(FCargoItemId ItemId);

	/** Detaches the item's mesh and hands it to the game state's UCargoShotVisualComponent; false without either. */
	bool HandMeshToCargoShotVisual(FCargoItemId ItemId);

	/** Plays Motion on the owner's handover motion component; false without a motion, a planet or the component. */
	bool PlayHandoverMotion(const USpinHandoverMotion* Motion, UStaticMeshComponent* Mesh, const FDeliveryPlaceRef& At, FGameplayTag CargoTypeId) const;

	UPROPERTY(Transient)
	TMap<int32, FCarriedCargoMesh> CargoByItem;

	UPROPERTY(Transient)
	TArray<FWithdrawingCargoMesh> Withdrawing;

	float CarryElapsedS = 0.f;
};
