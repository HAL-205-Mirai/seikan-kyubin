#pragma once

#include "CoreMinimal.h"
#include "FlightControlTuning.h"
#include "SeikanShipTuning.generated.h"

class FProperty;

/**
 * The game's ship numbers: the flight plugin's tuning with the prototype's speed, view and model tilt, plus the
 * size of the visible model and of the collision sphere, plus the speed effects' numbers (Trail* and Dust*). The
 * values live in the constructor in SeikanShipTuning.cpp, one line per value in the form seikan.Tune prints; tune
 * them in PIE and paste the printed line back.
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

	/** Wing tip trails: at this ship speed a new point is fully transparent, and once the opacity has faded out the tips lay none, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float TrailMinSpeedMs;

	/** Wing tip trails: from this ship speed up a new point has all of TrailAlpha, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float TrailFullSpeedMs;

	/** Wing tip trails: how fast a new point's opacity follows the ship's speed, 1/s (0 = at once); a crash still fades out over a few frames. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float TrailFollowRate;

	/** Wing tip trails: how long a trail point lives at most, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0.01"))
	float TrailLifetimeS;

	/** Wing tip trails: how long a trail gets, m. A point's life is shortened so the trail stops about here at speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0.01"))
	float TrailMaxLengthM;

	/** Wing tip trails: a tip moving further than this in one step (a reset, a warp) drops the trail, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float TrailJumpResetM;

	/** Wing tip trails: the width where a trail leaves the tip, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float TrailStartWidthM;

	/** Wing tip trails: the width at a trail's far end, m; the ribbon's real width, which M_ShipTrail narrows toward the tip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0.01"))
	float TrailEndWidthM;

	/** Wing tip trails: the opacity where a trail leaves the tip, 0-1, at full strength. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float TrailAlpha;

	/** Speed lines: below this camera speed there are none, m/s; they are all lit at the afterburner's top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustMinSpeedMs;

	/** Speed lines: the fastest flow a line is drawn from, m/s; it caps a line's length and nothing else — the lines stay put in the world, so the camera passes them at its own speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustMaxFlowMs;

	/** Speed lines: how fast their strength follows the camera's speed, 1/s (0 = at once). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustFollowRate;

	/** Speed lines: new lines a second at full strength. About a third of the box they start in is in view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustMaxPerSecond;

	/** Speed lines: how long a line lives, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0.01"))
	float DustLifetimeS;

	/** Speed lines: where the box they start in begins ahead of the camera, m; M_SpeedDust fades them from here x 2.5 down to here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0.01"))
	float DustNearM;

	/** Speed lines: where that box ends, m; its width and height are the view's at 60 percent of here (a box as wide as the view out here would put most lines outside it where they show). M_SpeedDust fades them from here x 0.55 out to here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0.01"))
	float DustFarM;

	/** Speed lines: a line's length as the seconds of flow it covers, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustStreakS;

	/** Speed lines: the sprite a line is drawn in, m wide. M_SpeedDust draws the line a fixed number of pixels thin inside it, so this only has to stay wider than that out to where the lines fade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustLineWidthM;

	/** Speed lines: the opacity of the brightest line, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float DustAlpha;

	/** Speed lines: how white they are, 0-1: 0 is the prototype's blue-white, 1 is pure white. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0", ClampMax = "1"))
	float DustWhiteness;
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
