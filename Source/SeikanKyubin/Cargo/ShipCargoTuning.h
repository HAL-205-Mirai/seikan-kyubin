#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ShipCargoTuning.generated.h"

/** The ship's cargo gameplay numbers: what it holds, how far it picks up, and when it launches. The cargo ring references one; a ring without one uses these class defaults. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UShipCargoTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "1", ClampMax = "60"))
	int32 Capacity = 5;

	/** The share of the capacity one cargo colour may fill, rounded down and at least 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0.01", ClampMax = "1"))
	float MaxColourShare = 0.4f;

	/** Clamped to 0..Capacity when play begins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0", ClampMax = "60"))
	int32 InitialCount = 0;

	/** The radius of the ship's pickup sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0", Units = "cm"))
	float PickupRadiusCm = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch")
	bool bShootOnButton = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch")
	bool bAutoSendNearby = true;

	/** Farthest distance from the ship to a receiver's surface that a shot may aim at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "0", ForceUnits = "m"))
	float ShootRangeM = 300.f;

	/** Farthest distance from the ship to a receiver's surface that auto send launches at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "0", ForceUnits = "m"))
	float AutoSendRangeM = 30.f;

	/** Seconds after a launch before the next one; shared by both launch modes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch", meta = (ClampMin = "0", Units = "s"))
	float LaunchCooldownS = 0.25f;

	/** The shoot area's half width as a share of the viewport width, and its half height as a share of the viewport height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch|Shoot Area", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	FVector2D ShootAreaHalfSize = FVector2D(0.25, 0.25);

	/** The shoot area's corner radius as a share of the viewport height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Launch|Shoot Area", meta = (ClampMin = "0"))
	float ShootAreaCornerRatio = 0.04f;
};
