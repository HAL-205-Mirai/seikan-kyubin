#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "Engine/DataAsset.h"
#include "Math/Interval.h"
#include "CargoSourceList.generated.h"

class AActor;
class UCargoDefinition;
class ULineBatchComponent;
class UStellarSystemDefinition;
struct FRandomStream;

/** One generated cargo: where it floats, how it tumbles, and its size as a multiple of the source's CargoScale. */
struct FFieldCargo
{
	FCargoOrbit Orbit;
	FCargoSpin Spin;
	float Scale = 1.f;
};

/** What ACargoField resolves from the world for one source before it generates. */
struct FCargoSourceContext
{
	FVector CentreCm = FVector::ZeroVector;
	TWeakObjectPtr<AActor> CentreActor;
	/** Every body and player start the cargo must not start inside; the source adds its own clearance. */
	TArray<FSphere> Obstacles;
	/** The distances from the centre that each moving or sweeping body passes through, grown by its radius only. */
	TArray<TInterval<double>> SweptRadii;
	/** The field's seed plus the item's index in the list. */
	int32 Seed = 0;
};

/** One item of a cargo source list: which system it belongs to, which cargo it makes, and the look of that cargo. */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class SEIKANKYUBIN_API UCargoSource : public UObject
{
	GENERATED_BODY()

public:
	/** The system whose actor in the level is this item's centre. An item with no actor in the level is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UStellarSystemDefinition> System;

	/** Unset keeps ACargoActor's default look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TObjectPtr<UCargoDefinition> Cargo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	int32 Count = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0.01"))
	float CargoScale = 1.f;

	/** Each cargo's size is CargoScale times a value in this range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FFloatInterval ScaleRange = FFloatInterval(0.7f, 1.5f);

	/** The main spin's speed about a random axis; the direction is random too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FFloatInterval SpinDegSRange = FFloatInterval(20.f, 120.f);

	/** How fast the spin axis itself turns about a second random axis; 0 to 0 spins about one axis only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FFloatInterval WobbleDegSRange = FFloatInterval(0.f, 30.f);

	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const PURE_VIRTUAL(UCargoSource::Generate, return {};);

	/** Draws this item's range into the editor line batch. */
	virtual void DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const {}

	FCargoSpin RollSpin(FRandomStream& Stream) const;

	static FVector GetAnyPerpendicular(const FVector& Axis);
};

/** Cargo scattered in a shell round the system's centre. Each cargo floats on its own great circle through its start point. */
UCLASS(DisplayName = "Scatter")
class SEIKANKYUBIN_API UScatterCargoSource : public UCargoSource
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm/s"))
	FFloatInterval SpeedRangeCmS = FFloatInterval(300.f, 1000.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float MinRadiusCm = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float MaxRadiusCm = 23200.f;

	/** The least gap between a start point and a planet's bounds or a player start, and between an orbit and a moving planet's path. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0", Units = "cm"))
	float ClearanceCm = 1000.f;

	/** Start points tried per cargo; a cargo with no free point is left out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "1"))
	int32 MaxPlacementTries = 200;

	/**
	 * Each cargo draws from its own seed made from Context.Seed and its index, so a larger Count keeps the cargo before.
	 * Each start lies outside every obstacle grown by ClearanceCm and its orbit has a radius outside every swept interval.
	 * The look draws from its own stream, so a change to the look ranges never moves an orbit.
	 */
	virtual TArray<FFieldCargo> Generate(const FCargoSourceContext& Context) const override;

	virtual void DrawRange(ULineBatchComponent& Lines, const FCargoSourceContext& Context) const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};

UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoSourceList : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "Cargo")
	TArray<TObjectPtr<UCargoSource>> Sources;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
