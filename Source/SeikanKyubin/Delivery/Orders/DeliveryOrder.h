#pragma once

#include "CoreMinimal.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/DeliveryTypes.h"
#include "UObject/Object.h"
#include "DeliveryOrder.generated.h"

class UCargoTypeDefinition;

/** One delivery order: Offered -> Carrying -> Completed, and Carrying -> Offered on a drop. Knows no actor. */
UCLASS()
class SEIKANKYUBIN_API UDeliveryOrder : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(FOrderId InId, const UCargoTypeDefinition* InCargoType, const FDeliveryPlaceRef& InPickupPlace,
		const FDeliveryDestination& InDestination, EOrderObjective InObjective = EOrderObjective::None,
		float InTargetSpeedMs = 0.f);

	bool TryPickUp();
	bool TryReturnToOffered();
	bool TryMarkDestinationServed(EDestinationKind Method, const FDeliveryPlaceRef& Place);
	bool TryComplete();

	bool HasUnservedDestination(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const;
	bool AreAllDestinationsServed() const;
	/** The first unserved destination that supports Kind, at any place; null when there is none. */
	const FDeliveryDestination* FindUnservedDestination(EDestinationKind Kind) const;
	uint64 GetActiveShotId() const { return ActiveShotId; }

	FOrderId GetId() const { return Id; }
	EOrderState GetState() const { return State; }
	const UCargoTypeDefinition* GetCargoType() const { return CargoType; }
	const FDeliveryPlaceRef& GetPickupPlace() const { return PickupPlace; }
	const TArray<FDeliveryDestination>& GetDestinations() const { return Destinations; }
	/** This order's own copy of its cargo type's rule; null for cargo without one. */
	UCargoRule* GetRule() const { return Rule; }
	ECargoRuleResult GetRuleResult() const;

	/** The objective drawn with this order's route. */
	EOrderObjective GetObjective() const { return Objective; }

	/** Speed objective target in m/s. Zero for objectives without a speed target. */
	float GetTargetSpeedMs() const { return TargetSpeedMs; }

	/** The fastest eligible sample since the pickup, m/s; 0 before the first one. */
	float GetSpeedRecordMs() const { return SpeedRecordMs; }

	/** The time-weighted speed since pickup, in m/s; zero before the first eligible sample. */
	double GetAverageSpeedMs() const;

	/** True when this order's speed objective currently meets its target. */
	bool IsObjectiveAchieved() const;

	/** One sample of the carrier's flight this frame: an eligible one raises the record, never lowers it. */
	void SampleMaxSpeed(float SpeedMs);

	/** Accumulates eligible speed weighted by the sample's elapsed game time. */
	void SampleAverageSpeed(float SpeedMs, float DeltaS);

	/** Forgets the record: the next pickup, drop or completion starts again. */
	void ResetSpeedRecord();

private:
	friend class UDeliveryRouterComponent;

	bool TryMarkDestinationServed(EDestinationKind Method, const FDeliveryPlaceRef& Place, uint64 ShotId);
	uint64 ActiveShotId = 0;

	int32 FindUnservedDestinationIndex(EDestinationKind Kind, const FDeliveryPlaceRef& Place) const;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FOrderId Id;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	EOrderState State = EOrderState::Offered;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<const UCargoTypeDefinition> CargoType;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	FDeliveryPlaceRef PickupPlace;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TArray<FDeliveryDestination> Destinations;

	UPROPERTY(VisibleAnywhere, Instanced, Category = "Delivery")
	TObjectPtr<UCargoRule> Rule;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	EOrderObjective Objective = EOrderObjective::None;

	/** The target of a speed objective, in m/s. */
	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	float TargetSpeedMs = 0.f;

	/** The fastest eligible sample since the pickup, m/s: the HUD shows it and the objective judges it. */
	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	float SpeedRecordMs = 0.f;

	double AverageSpeedDistanceM = 0.0;
	double AverageSpeedElapsedS = 0.0;
};
