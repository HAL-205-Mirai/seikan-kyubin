#pragma once

#include "CoreMinimal.h"
#include "FlightControlTuning.h"
#include "SeikanShipTuning.generated.h"

class FProperty;

/**
 * The game's ship numbers: the flight plugin's tuning with the prototype's speed, view and model tilt, plus the
 * size of the visible model and of the collision sphere. The values live in the constructor in SeikanShipTuning.cpp,
 * one line per value in the form seikan.Tune prints; tune them in PIE and paste the printed line back.
 */
UCLASS()
class SEIKANKYUBIN_API USeikanShipTuning : public UFlightControlTuning
{
	GENERATED_BODY()

public:
	USeikanShipTuning();

	/** The visible model's bounding-sphere radius, m: ShipModel is scaled until its bounds have this radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0.01"))
	float ModelRadiusM;

	/** Yaw from the control frame (+X forward) to the model's own frame, deg: -90 turns the transport's +Y nose to +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	float ModelYawDeg;

	/**
	 * The collision sphere's radius, m: the body is scaled so its collision mesh's sphere has this radius. Only the
	 * ship's built-in tuning derives Body.GroundClearance from it (ApplyShipTuning); a `USeikanShipTuning` asset
	 * authors its own GroundClearance, so edit the two together there (README, "Tuning the ship").
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0.01"))
	float CollisionRadiusM;
};

/** The numbers in the form seikan.Tune prints them: a constructor line to paste into SeikanShipTuning.cpp. */
namespace SeikanShipTuningConsole
{
	/**
	 * Property's value, read from Container (the instance that holds it), as a line a constructor can use:
	 * "Path = value;". Floats print as 60.f, 121.28f or 1.666667f (six decimals at most, trailing zeros trimmed,
	 * negative zero as 0.f); doubles alike without the f; ints plain; bools true/false.
	 */
	SEIKANKYUBIN_API FString FormatLine(const FString& Path, const FProperty& Property, const void* Container);
}
