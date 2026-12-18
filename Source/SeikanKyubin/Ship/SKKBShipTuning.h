#pragma once

#include "CoreMinimal.h"
#include "FlightControlTuning.h"
#include "SKKBShipTuning.generated.h"

namespace PlanetContactMath { struct FParams; }

class FProperty;
#if WITH_EDITOR
struct FPropertyChangedEvent;
#endif

/**
 * The game's ship numbers: the flight plugin's tuning with the prototype's speed, view and model tilt, plus the
 * size of the visible model and of the collision sphere, the speed effects' numbers (Trail* and Dust*) and the
 * scout model's motion and glow (WingSwing*, Dish* and Glow*), planet collision (Planet*) and the exhaust flame
 * (Exhaust*).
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

	/** Converts planet collision speeds from m/s to cm/s. */
	PlanetContactMath::FParams GetPlanetContactParams() const;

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

	/** The fraction of the approach speed along the surface normal sent back outward, for planets and stars. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Planet Collision", meta = (ClampMin = "0", ClampMax = "1"))
	float PlanetBounce;

	/** The fraction of surface-parallel speed kept when the ship bounces off a planet or a star. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Planet Collision", meta = (ClampMin = "0", ClampMax = "1"))
	float PlanetSlideKeep;

	/** Below this approach speed, m/s, the ship slides along a planet or a star instead of bouncing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Planet Collision", meta = (ClampMin = "0"))
	float PlanetMinBounceSpeedMs;

	/** The maximum bounce speed off a planet or a star, m/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Planet Collision", meta = (ClampMin = "0"))
	float PlanetMaxBounceSpeedMs;

	/** After a bounce, contacts with the same planet or star slide without bouncing for this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Planet Collision", meta = (ClampMin = "0"))
	float PlanetBounceCooldownSeconds;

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

	/** Glow: the thruster's brightness at full throttle; just above rest and at afterburner it follows ExhaustThrusterIdleIntensity and ExhaustThrusterBurnerIntensity, and at full rest the preheat fields. In play it is written into the material instance's Intensity (the instance's own Intensity is only the editor preview). 0 = off. */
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

	/** Exhaust: how fast the flame's throttle level rises toward a higher throttle, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustThrottleRiseRate;

	/** Exhaust: how fast the flame's throttle level falls toward a lower throttle, 1/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustThrottleFallRate;

	/** Exhaust: how long the afterburner takes to ramp in or out, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustBurnerRampS;

	/** Exhaust: how long the rainbow fades in or out, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustWarpFadeS;

	/** Exhaust: how long the rainbow takes to cycle once, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustWarpCycleS;

	/** Exhaust: the lowest speed that shows the rainbow, m/s; it only counts inside an expressway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustWarpMinSpeedMs;

	/** Exhaust: how often the burner sparkles are re-rolled, Hz, 1-120. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "1", ClampMax = "120"))
	float ExhaustRerollHz;

	/** Exhaust: the flame's length at full throttle, in nozzle units: lengths where the nozzle's outer diameter is 2.12. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustLengthFull;

	/** Exhaust: the central flame's length multiplier, x. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustCentralLenMult;

	/** Exhaust: the flame's length multiplier at afterburner, x. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustBurnerLenMult;

	/** Exhaust: the flame's flare multiplier at afterburner, x. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustBurnerFlareMult;

	/** Exhaust: how steeply the flame flares outward from the nozzle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustFlareSlope;

	/** Exhaust: the flare multiplier of the outer flame pieces in normal flight, x. It returns to 1 as the burner or the warp rainbow comes in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustNormalFlareMult;

	/** Exhaust: the flame's radial wall thickness at the root, in nozzle units: lengths where the nozzle's outer diameter is 2.12. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustRootThick;

	/** Exhaust: the minimum radial thickness along the teeth, in nozzle units, so no tooth becomes an edge-on sliver. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustMinTipThick;

	/** Exhaust: the short skirt group's length fraction, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustShortFrac;

	/** Exhaust: the mid skirt group's length fraction, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustMidFrac;

	/** Exhaust: how far a narrow long tooth is stretched, x. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustSpikeBoost;

	/** Exhaust: the thickness above which the flame shows the core colour, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustThickWhiteThresh;

	/** Exhaust: how deep the flame's hem teeth are cut. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustTeethAmp;

	/** Exhaust: how soft the flame's silhouette edge is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustEdgeSoftness;

	/** Exhaust: the opacity of the flame's thin coloured hem and teeth, 0-1 (the core stays near-opaque). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustTailOpacity;

	/** Exhaust: the flame's brightness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustIntensity;

	/** Exhaust: the brightness of the glow in the nozzle's throat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustRootGlow;

	/** Exhaust: whether the four-point sparkles show at afterburner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	bool bExhaustBurnerSparkles;

	/** Exhaust: the throttle up to which the flame stays in the low (blue) family, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustLowEndThrottle;

	/** Exhaust: the throttle at which the flame is fully the full (yellow) family, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustFullThrottle;

	/** Exhaust: the rainbow's colour cycles from root to tip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustWarpBandFreq;

	/** Exhaust: how saturated the rainbow is, 0-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustWarpSaturation;

	/** Exhaust: the low-throttle flame's core colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustLowCoreColour;

	/** Exhaust: the colour of the flame's hem and teeth at low throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustLowTeethColour;

	/** Exhaust: the darker shade mixed into the thinnest hem at low throttle; strongest on the short skirts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustLowDeepColour;

	/** Exhaust: the full-throttle flame's core colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustFullCoreColour;

	/** Exhaust: the colour of the flame's hem and teeth at full throttle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustFullTeethColour;

	/** Exhaust: the darker shade mixed into the thinnest hem at full throttle; strongest on the short skirts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustFullDeepColour;

	/** Exhaust: the afterburner flame's core colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustBurnerCoreColour;

	/** Exhaust: the colour of the flame's hem and teeth at afterburner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustBurnerTeethColour;

	/** Exhaust: the darker shade mixed into the thinnest hem at afterburner; strongest on the short skirts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustBurnerDeepColour;

	/** Exhaust: the strength of the glow around the nozzle, matched to the approved look in the game view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustNozzleGlowStrength;

	/** Exhaust: the nozzle glow's radius as a multiple of the nozzle's outer radius, x. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustNozzleGlowRadius;

	/** Exhaust: the thruster plate's colour just above rest; it fades to the flame colour as the flame grows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustThrusterIdleColour;

	/** Exhaust: the thruster plate's brightness just above rest; full throttle uses GlowThrusterIntensity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustThrusterIdleIntensity;

	/** Exhaust: the thruster plate's brightness at afterburner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustThrusterBurnerIntensity;

	/** Exhaust: the thruster plate's colour while the engine is fully at rest (no throttle, burner or warp); it pulses between ExhaustThrusterPreheatIntensityMin and ExhaustThrusterPreheatIntensityMax. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust")
	FLinearColor ExhaustThrusterPreheatColour;

	/** Exhaust: the thruster plate's lowest brightness in the preheat pulse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustThrusterPreheatIntensityMin;

	/** Exhaust: the thruster plate's highest brightness in the preheat pulse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustThrusterPreheatIntensityMax;

	/** Exhaust: how long the preheat pulse takes to cycle once, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0.1"))
	float ExhaustThrusterPreheatPeriodS;

	/** Exhaust: the exhaust light's brightness at full thrust, cd, matched to the approved look in the game view; 0 turns the light off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustLightIntensity;

	/** Exhaust: how far the exhaust light reaches, in nozzle units: lengths where the nozzle's outer diameter is 2.12. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustLightRadius;

	/** Exhaust: the largest bend in a turn, deg; 0 turns the bend off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0", ClampMax = "45"))
	float ExhaustTurnBendMaxDeg;

	/** Exhaust: the nozzle's turn rate that gives the largest bend, deg/s (90 = the drift turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "1"))
	float ExhaustTurnBendFullRateDegS;

	/** Exhaust: how long the bend lags behind the turn, s; 0 follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|Exhaust", meta = (ClampMin = "0"))
	float ExhaustTurnBendLagS;

	/** Drift boost: the flame's body colour after a level 1 release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost")
	FLinearColor DriftBoostBlueBodyColour;

	/** Drift boost: the flame's edge colour after a level 1 release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost")
	FLinearColor DriftBoostBlueEdgeColour;

	/** Drift boost: the flame's body colour after a level 2 release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost")
	FLinearColor DriftBoostYellowBodyColour;

	/** Drift boost: the flame's edge colour after a level 2 release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost")
	FLinearColor DriftBoostYellowEdgeColour;

	/** Drift boost: the flame's body colour after a level 3 release, and the root colour of its rainbow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost")
	FLinearColor DriftBoostRedBodyColour;

	/** Drift boost: the flame's edge colour after a level 3 release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost")
	FLinearColor DriftBoostRedEdgeColour;

	/** Drift boost: the strength of the white flash as the level 1 blue comes in, 0..1; 0 turns the flash off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost", meta = (ClampMin = "0", ClampMax = "1"))
	float DriftBoostFlashStrength;

	/** Drift boost: the size of the burst at the nozzle, x. 1 is the exhaust prototype's full size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost", meta = (ClampMin = "0.3333", ClampMax = "1"))
	float DriftBoostBurstScale;

	/** Drift boost: the time from the release to the burst's widest spread, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost", meta = (ClampMin = "0.0667", ClampMax = "0.3333"))
	float DriftBoostBurstPeakS;

	/** Drift boost: the time the burst takes to fade out after its widest spread, s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost", meta = (ClampMin = "0.05", ClampMax = "0.3333"))
	float DriftBoostBurstDecayS;

	/** Drift boost: how far the camera moves back at a level 3 release, m; level 2 uses 45 % of it and level 1 none. 0 turns the pullback off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost", meta = (ClampMin = "0", ClampMax = "0.8"))
	float DriftBoostCameraPullbackM;

	/** Drift boost: how far the burst's ripple pushes the picture behind the nozzle, px at 1280x720 for level 3; 0 turns the ripple off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftBoost", meta = (ClampMin = "0", ClampMax = "5"))
	float DriftBoostRefractionPx;

	/** Drift charge: the colour of the sphere and its airflow while level 0 is charging, the first third of the charge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge")
	FLinearColor DriftChargeBlueColour;

	/** Drift charge: the colour of the sphere and its airflow while level 1 is charging, the second third of the charge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge")
	FLinearColor DriftChargeYellowColour;

	/** Drift charge: the colour of the sphere and its airflow while level 2 is charging, the last third of the charge; level 3 is the rainbow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge")
	FLinearColor DriftChargeRedColour;

	/** Drift charge: the sphere's diameter, x the longest side of the hull's bounding box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge", meta = (ClampMin = "1", ClampMax = "1.6"))
	float DriftChargeShellDiameter;

	/** Drift charge: the strongest the airflow over the sphere gets, 0..1 of opacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge", meta = (ClampMin = "0", ClampMax = "1"))
	float DriftChargeAirflowOpacity;

	/** Drift charge: how opaque and bright the sphere's burst is at a level up and at a release; 0 turns the burst off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge", meta = (ClampMin = "0", ClampMax = "2"))
	float DriftChargeExplosionStrength;

	/** Drift charge: the opacity at the folded centre of each shard that flies into the ship, 0..1; 0 hides the shards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge", meta = (ClampMin = "0", ClampMax = "1"))
	float DriftChargeIntakeOpacity;

	/** Drift charge: how brightly the hull flashes in the charge colour at each pulse while charging, 0..1; 0 turns the flash off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge", meta = (ClampMin = "0", ClampMax = "1"))
	float DriftChargeHullFlashStrength;

	/** Drift charge: the time between two pulses of the hull flash, s of charge; each pulse lasts one frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship|DriftCharge", meta = (ClampMin = "0.05"))
	float DriftChargeHullFlashPeriodS;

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
