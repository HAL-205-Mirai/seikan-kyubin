#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OrderDirectorConfig.generated.h"

class UOrderStrategy;
class UStellarSystemDefinition;

/** One strategy the director may pick, and how often. */
USTRUCT(BlueprintType)
struct FWeightedOrderStrategy
{
	GENERATED_BODY()

	/** Makes an order from the candidate planets. */
	UPROPERTY(EditAnywhere, Instanced, Category="Orders")
	TObjectPtr<UOrderStrategy> Strategy;

	/** Chance of being picked among this system's entries with the same cargo and objective; cargo and objective are drawn uniformly first, so a higher weight does not make a cargo appear more often. 0 is never picked by chance. */
	UPROPERTY(EditAnywhere, Category="Orders", meta=(ClampMin="0"))
	float Weight = 1.f;
};

/** The orders picked up in one system: how many wait at least, and how they are made. */
USTRUCT(BlueprintType)
struct FSystemOrderSettings
{
	GENERATED_BODY()

	/** Every order of this entry is picked up at a capturable planet of the systems built from this definition. */
	UPROPERTY(EditAnywhere, Category="Orders")
	TObjectPtr<UStellarSystemDefinition> System;

	/** While no order is carried, the director tops the offered orders picked up in System up to this number. */
	UPROPERTY(EditAnywhere, Category="Orders", meta=(ClampMin="0"))
	int32 MinOfferedOrders = 1;

	/** On: an order picked up in System may ask for a shooting gate delivery to another system, when its cargo allows it. */
	UPROPERTY(EditAnywhere, Category="Orders")
	bool bOffersShootingGate = false;

	/** The cargos of System and their ship routes; when the picked entry makes no order, the others are tried. */
	UPROPERTY(EditAnywhere, Category="Orders")
	TArray<FWeightedOrderStrategy> Strategies;
};

/** Where the order director offers orders and how it makes them. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UOrderDirectorConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** One entry per pickup system; a system without an entry has no pickup. */
	UPROPERTY(EditAnywhere, Category="Orders")
	TArray<FSystemOrderSettings> Systems;

	/**
	 * 0 turns the objective off. Every objective that is on and that the order can serve has the same chance; Normal
	 * asks for nothing beyond the delivery.
	 */
	UPROPERTY(EditAnywhere, Category="Special Delivery", meta=(ClampMin="0"))
	float NormalWeight = 1.f;

	/** 0 turns it off; the order must reach TargetSpeedMs in eligible flight before the delivery. */
	UPROPERTY(EditAnywhere, Category="Special Delivery", meta=(ClampMin="0"))
	float MaxSpeedWeight = 1.f;

	/** 0 turns it off; the order may be served by the world's shooting gate. Needs a system that offers it and a cargo that allows it. */
	UPROPERTY(EditAnywhere, Category="Special Delivery", meta=(ClampMin="0"))
	float ShootingGateWeight = 1.f;

	/** The speed a Max Speed order must reach, m/s; the HUD floors the record it shows. */
	UPROPERTY(EditAnywhere, Category="Special Delivery", meta=(ClampMin="0", Units="m/s"))
	float TargetSpeedMs = 115.f;

	/** 0 turns it off; otherwise the objective is eligible in the same draw as the other enabled objectives. */
	UPROPERTY(EditAnywhere, Category="Special Delivery", meta=(ClampMin="0"))
	float AverageSpeedWeight = 1.f;

	/** The time-weighted speed an Average Speed order must maintain through delivery, in m/s. */
	UPROPERTY(EditAnywhere, Category="Special Delivery", meta=(ClampMin="0", Units="m/s"))
	float TargetAverageSpeedMs = 60.f;

	/** The system of the first order below; empty is off. Temporary: to be removed. */
	UPROPERTY(EditAnywhere, Category="Debug")
	TObjectPtr<UStellarSystemDefinition> FirstOrderSystem;

	/**
	 * When it is an index of FirstOrderSystem's Strategies, the first order of that system in a play session comes from
	 * that entry, whatever its weight; -1 is off. Temporary: to be removed.
	 */
	UPROPERTY(EditAnywhere, Category="Debug", meta=(ClampMin="-1"))
	int32 FirstOrderStrategyIndex = INDEX_NONE;
};
