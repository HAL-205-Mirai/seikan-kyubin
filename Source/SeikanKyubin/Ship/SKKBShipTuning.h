#pragma once

#include "CoreMinimal.h"
#include "FlightControlTuning.h"
#include "SKKBShipTuning.generated.h"

class FProperty;
#if WITH_EDITOR
struct FPropertyChangedEvent;
#endif

/**
 * The game's ship numbers: the flight plugin's tuning with the prototype's speed, view and model tilt, plus the
 * size of the visible model and of the collision sphere, the speed effects' numbers (Trail* and Dust*), the
 * scout model's motion and glow (WingSwing*, Dish* and Glow*) and the engine exhaust (#74, Exhaust*).
 *
 * A USKKBShipTuning asset is where the numbers are edited. The constructor assigns the game's own values; the rest
 * of Body and Control follow the plugin structs' member initialisers. These class defaults are what the asset's
 * unedited fields follow: Unreal saves only the fields that differ from them. Changing one therefore changes every
 * asset that leaves that field unedited, so update the table in SKKBShipTuningDefaults.spec.cpp in the same change.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBShipTuning : public UFlightControlTuning
{
	GENERATED_BODY()

public:
	USKKBShipTuning();

	/** How many edits this tuning has had; ships re-apply when it changes. Transient: not saved, 0 on every load. */
	uint32 GetEditVersion() const;

	/**
	 * Records an edit: restores the derived values, then bumps the edit version. Every writer outside the editor's
	 * property system calls this (skkb.Tune); the property system reaches PostEditChangeProperty instead.
	 */
	void NotifyEdited();

	/** Restores the derived values on load, without counting an edit: an asset saved out of step is corrected. */
	virtual void PostLoad() override;

#if WITH_EDITOR
	/** A details-panel edit, including a nested one (which arrives through PostEditChangeChainProperty). */
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	/** Undo or redo: the base call dispatches to PostEditChangeProperty, which normalizes and counts one edit. */
	virtual void PostEditUndo() override;
#endif

	/** The visible model's bounding-sphere radius, m: the whole model (hull and parts at rest) is scaled until its bounds have this radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0.01"))
	float ModelRadiusM;

	/** Yaw from the control frame (+X forward) to the model's own frame, deg: -90 turns the model's +Y nose to +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	float ModelYawDeg;

	/**
	 * The collision sphere's radius, m: the body is scaled so its collision mesh's sphere has this radius.
	 * Body.GroundClearance always follows it.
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

	/** Speed lines: below this ship speed there are none, m/s; they are all lit at the afterburner's top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustMinSpeedMs;

	/** Speed lines: the fastest flow a line is drawn from, m/s; it caps a line's length and nothing else - the lines stay put in the world, so the camera passes them at its own speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Speed Effects", meta = (ClampMin = "0"))
	float DustMaxFlowMs;

	/** Speed lines: how fast their strength follows the ship's speed, 1/s (0 = at once). */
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

	/** Wing swing: the largest angle from rest, deg. + is tip up; accelerating up swings the tips down (they lag behind). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0", ClampMax = "15"))
	float WingSwingMaxDeg;

	/** Wing swing: the target angle per 1 m/s^2 of the model's up/down acceleration, deg. + is tip up; accelerating up swings the tips down (they lag behind). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0"))
	float WingSwingGainDegPerMs2;

	/** Wing swing: how fast the swing springs back, 0.1 to 10 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0.1", ClampMax = "10", UIMax = "10"))
	float WingSwingFrequencyHz;

	/** Wing swing: how quickly the swing dies away, 0.05 to 3 (1 = no overshoot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0.05", ClampMax = "3", UIMax = "3"))
	float WingSwingDampingRatio;

	/** Radar: how fast the dish turns about the vertical axis, deg/s; + is clockwise seen from above, negative counterclockwise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion")
	float DishYawSpeedDegS;

	/** Radar: the lowest angle of the dish's up/down sweep, deg above horizontal (0 = level). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0", ClampMax = "68"))
	float DishPitchMinDeg;

	/** Radar: the highest angle of the dish's up/down sweep, deg above horizontal (0 = level); above 68 the dish hits the yoke. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0", ClampMax = "68"))
	float DishPitchMaxDeg;

	/** Radar: how long the dish's up/down sweep takes, lowest to highest and back, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Model Motion", meta = (ClampMin = "0.1"))
	float DishPitchPeriodS;

	/** Glow: the nozzle's brightness at full thrust; at rest it idles at ExhaustNozzleIdleIntensity, and the afterburner uses ExhaustNozzleBurnerIntensity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Glow", meta = (ClampMin = "0"))
	float GlowThrusterIntensity;

	/** Glow: the nose light's brightness. In play it is written into the material instance's Intensity (the instance's own Intensity is only the editor preview). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Glow", meta = (ClampMin = "0"))
	float GlowNoseLensIntensity;

	/** Glow: the canopy glass's brightness. In play it is written into the material instance's Intensity (the instance's own Intensity is only the editor preview). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Glow", meta = (ClampMin = "0"))
	float GlowCanopyIntensity;

	/** Glow: the radar tip's (feed ball's) brightness. In play it is written into the material instance's Intensity (the instance's own Intensity is only the editor preview). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Glow", meta = (ClampMin = "0"))
	float GlowFeedBallIntensity;

	/** Exhaust: how long the motes, the haze and the plume take to grow from off to full, s; 0 = at once. The nozzle uses ExhaustNozzleRiseS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustRiseS;

	/** Exhaust: how long the motes and the haze take to fade from full to off, s; 0 = at once. The plume uses ExhaustPlumeFallS, the nozzle ExhaustNozzleFallS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustFallS;

	/** Exhaust: how long the plume (the long beam and its outer glow) takes to shrink and fade from full to off, s; 0 = at once. It grows at ExhaustRiseS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustPlumeFallS;

	/** Exhaust: the nozzle's brightness at rest (throttle 0, no afterburner, no boost). Full thrust and full burner are meant to be brighter; if GlowThrusterIntensity or ExhaustNozzleBurnerIntensity is set below this, the nozzle dims when you thrust. 0 = dark at rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustNozzleIdleIntensity;

	/** Exhaust: how long the nozzle's glow takes to brighten from idle to full, s; 0 = at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustNozzleRiseS;

	/** Exhaust: how long the nozzle's glow takes to cool down from full to idle, s; 0 = at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustNozzleFallS;

	/** Exhaust: the nozzle's brightness at full burner; at full thrust the nozzle uses GlowThrusterIntensity instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustNozzleBurnerIntensity;

	/** Exhaust: the brightness of the glowing ring around the nozzle, as a share of the nozzle's brightness, 0-1; 0 = no ring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustHaloShare;

	/** Exhaust: the full diameter of the glowing ring around the nozzle, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustHaloSizeM;

	/** Exhaust: how strongly the air behind the nozzle wobbles at full thrust, 0-1; 0 is still (no haze sprites spawn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustHazeStrength;

	/** Exhaust: how strongly the air behind the nozzle wobbles at full burner, 0-1; 0 is still (no haze sprites spawn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustHazeBurnerStrength;

	/** Exhaust: how far the haze drifts back from the nozzle before it fades at full thrust, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustHazeLengthM;

	/** Exhaust: how far the haze drifts back from the nozzle before it fades at full burner, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustHazeBurnerLengthM;

	/** Exhaust: the diameter each haze sprite grows to at full thrust, m; it starts at half that size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustHazeWidthM;

	/** Exhaust: the diameter each haze sprite grows to at full burner, m; it starts at half that size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustHazeBurnerWidthM;

	/** Exhaust: how many motes a second at full thrust; the rate is capped so that about 900 are alive in steady flight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustMotesPerSecond;

	/** Exhaust: how many motes a second at full burner; the same cap applies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustMotesBurnerPerSecond;

	/** Exhaust: how long a mote lives, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0.1"))
	float ExhaustMoteLifetimeS;

	/** Exhaust: how fast a mote leaves the nozzle, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustMoteEjectSpeedMs;

	/** Exhaust: a mote's random speed away from the nozzle's direction, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustMoteSpreadMs;

	/** Exhaust: a mote's size, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustMoteSizeM;

	/** Exhaust: the share of the ship's velocity the motes and the haze sprites keep, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustMoteInheritShare;

	/** Exhaust: how long the glowing beam out of the nozzle is at full thrust, m; 0 = no beam. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustPlumeLengthM;

	/** Exhaust: how long the glowing beam out of the nozzle is at full burner, m. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustPlumeBurnerLengthM;

	/** Exhaust: the glowing beam's brightness at full thrust. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustPlumeIntensity;

	/** Exhaust: the glowing beam's brightness at full burner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustPlumeBurnerIntensity;

	/** Exhaust: the glowing beam's diameter at the nozzle, m; it narrows toward its tip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0.01"))
	float ExhaustPlumeWidthM;

	/** Exhaust: the brightness of the soft glow around the beam, as a share of the beam's brightness, 0-1; 0 = no glow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustPlumeGlowShare;

	/** Exhaust: the diameter of the soft glow around the beam, as a multiple of the beam's diameter (x). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0.01"))
	float ExhaustPlumeGlowWidthScale;

	/** Exhaust: the length of the soft glow around the beam, as a multiple of the beam's length (x). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0.01"))
	float ExhaustPlumeGlowLengthScale;
private:
	/** Keeps the derived values in step: Body.GroundClearance = CollisionRadiusM. */
	void NormalizeGroundClearance();

	/** Edit count; transient, so it is not a UPROPERTY and never saves. */
	uint32 EditVersion = 0;
};

/** The numbers in the form skkb.Tune prints them: "Path = value", with no f suffix and no semicolon. */
namespace SKKBShipTuningConsole
{
	/**
	 * Property's value, read from Container (the instance that holds it), as skkb.Tune prints it: "Path = value".
	 * Floats print as 60, 121.28 or 1.666667 (six decimals at most, trailing zeros trimmed, negative zero as 0);
	 * doubles alike, ints plain, bools true/false.
	 */
	SEIKANKYUBIN_API FString FormatLine(const FString& Path, const FProperty& Property, const void* Container);
}
