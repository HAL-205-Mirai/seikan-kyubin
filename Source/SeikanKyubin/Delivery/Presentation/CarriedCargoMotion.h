#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CarriedCargoMotion.generated.h"

/**
 * How carried cargo moves on the ship: it floats above a slow ship and is dragged behind a fast one, and it follows
 * the ship model's roll late. Speeds are metres per second, times are game seconds.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCarriedCargoMotion : public UDataAsset
{
	GENERATED_BODY()

public:
	/** At or below this ship speed the cargo floats fully. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float FloatBelowSpeedMs = 40.f;
	/** At or above this ship speed the cargo is dragged fully; between the two speeds the two blend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float DragAboveSpeedMs = 120.f;

	/** How far the floating cargo rises and sinks about its place, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Float", meta=(ClampMin="0"))
	float BobHeightCm = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Float", meta=(ClampMin="0.01"))
	float BobPeriodS = 2.4f;
	/** How far the floating cargo rolls to each side; it pitches half as far. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Float", meta=(ClampMin="0"))
	float SwayDeg = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Float", meta=(ClampMin="0.01"))
	float SwayPeriodS = 3.7f;

	/** Added to the cargo type's Look.RelativeOffset while the cargo is dragged, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Drag")
	FVector DragOffset = FVector(-60.0, 0.0, -40.0);

	/** How late the cargo turns about the ship's centre with the ship model's roll, as the cargo ring does; 0 turns at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lag", meta=(ClampMin="0"))
	float RollLagS = 0.5f;
};

namespace CarriedCargoMotion
{
	/** 1 while the cargo floats, 0 while it is dragged. */
	SEIKANKYUBIN_API float GetFloatShare(const UCarriedCargoMotion& Motion, float ShipSpeedCmS);

	/** The cargo's place relative to the ship model, from its Look offset; the bob is not in it. */
	SEIKANKYUBIN_API FVector GetPlaceOnShip(const UCarriedCargoMotion& Motion, const FVector& LookOffset, float FloatShare);

	/** How much further from the ship the floating cargo is at ElapsedS, in cm; it is added after the lag, which would flatten it. */
	SEIKANKYUBIN_API float GetBobCm(const UCarriedCargoMotion& Motion, float FloatShare, float ElapsedS);

	/** The floating cargo's pitch (X) and roll (Y) in degrees at ElapsedS. */
	SEIKANKYUBIN_API FVector2D GetSwayDeg(const UCarriedCargoMotion& Motion, float FloatShare, float ElapsedS);

	/**
	 * Moves RollDeg one step toward the ship model's roll and returns the model's rotation as the cargo has followed it:
	 * its pitch and yaw at once, its roll late. The cargo's place and rotation are built on it, so the cargo turns about
	 * the ship's centre with its place. RollDeg is unset until the first step, which starts on the model's roll.
	 */
	SEIKANKYUBIN_API FQuat FollowRoll(const UCarriedCargoMotion& Motion, TOptional<float>& RollDeg, const FQuat& FlightDirection,
		const FQuat& ModelRotation, float DeltaSeconds);
}
