#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Templates/SubclassOf.h"
#include "SKKBRewardFxSettings.generated.h"

class UCameraShakeBase;
class UMaterialInterface;
class UNiagaraSystem;

/** The planet's burst. Times count from the shot that satisfied the planet. */
USTRUCT(BlueprintType)
struct FSKKBRewardBurstSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Burst", meta = (ClampMin = "0", Units = "s"))
	float DelayS = 4.f / 60.f;

	/** A planet close to the camera bursts as a smaller sphere on its ship side, at most this share of the screen height in radius. */
	UPROPERTY(EditAnywhere, Category = "Burst", meta = (ClampMin = "0.01", ClampMax = "0.49"))
	float MaxRadiusScreenShare = 0.15f;

	/** The burst's light and rim scale with the smaller sphere, down to this share. */
	UPROPERTY(EditAnywhere, Category = "Burst", meta = (ClampMin = "0", ClampMax = "1"))
	float MinLightScale = 0.3f;
};

/** The reward orb's flight from the planet to the ship. Lengths are shares of the start-to-ship distance. */
USTRUCT(BlueprintType)
struct FSKKBRewardOrbSettings
{
	GENERATED_BODY()

	/** With the planet on screen at the shot; an off-screen planet launches at once. */
	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0", Units = "s"))
	float LaunchDelayS = 10.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "1", Units = "cm/s"))
	float SpeedCmS = 18000.f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0.01", Units = "s"))
	float MinFlightS = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0.01", Units = "s"))
	float MaxFlightS = 1.f;

	/** The orb leaves from this many planet radii from the centre, on the ship side. */
	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "1"))
	float StartRadiusScale = 1.05f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0"))
	float LaunchLength = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0"))
	float LaunchLift = 0.25f;

	/** The orb drops onto the ship from above and in front: the entry direction's length, up and forward parts. */
	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0"))
	float EntryLength = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0"))
	float EntryUp = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0"))
	float EntryForward = 0.6f;

	/** Caps each control point's lengths, so a far planet's orb does not swing wide of the ship. */
	UPROPERTY(EditAnywhere, Category = "Orb", meta = (ClampMin = "0", Units = "cm"))
	float MaxArcCm = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "1", Units = "cm"))
	float HeadWidthCm = 160.f;

	/** The head stays visible far away and does not cover the ship close up. */
	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "1"))
	float HeadMinPx = 14.f;

	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "1"))
	float HeadMaxPx = 30.f;

	/** The head streaks back along the path over this much flight time. */
	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "0", Units = "s"))
	float StreakS = 0.05f;

	/** The share of the flight after which the orb shrinks, and its size on arrival. */
	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float ShrinkFrom = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float ShrinkTo = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "0"))
	float TrailWidthScale = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "1"))
	float TrailMinPx = 3.f;

	UPROPERTY(EditAnywhere, Category = "Orb|Look", meta = (ClampMin = "1"))
	float TrailMaxPx = 16.f;
};

/**
 * The ship's part: the hull glow and the pop. Times count from the orb's arrival, except the cue's, which counts from
 * the shot. The collection's mote timing must match NS_RewardShip's motes.
 */
USTRUCT(BlueprintType)
struct FSKKBRewardShipSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Hit", meta = (ClampMin = "0"))
	float HitFlash = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Hit", meta = (ClampMin = "0.01", Units = "s"))
	float HitFlashDurationS = 8.f / 60.f;

	/** With the planet off screen at the shot, the hull answers the shot at once. */
	UPROPERTY(EditAnywhere, Category = "Cue", meta = (ClampMin = "0"))
	float CueRim = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Cue", meta = (ClampMin = "0"))
	float CueFlash = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Cue", meta = (ClampMin = "0.01", Units = "s"))
	float CueDurationS = 10.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0"))
	int32 MoteCount = 16;

	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0", Units = "s"))
	float PullStartS = 4.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0", Units = "s"))
	float MoteStaggerS = 1.f / 60.f;

	/** The average pull of one mote; NS_RewardShip spreads them around it. */
	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0.01", Units = "s"))
	float MotePullS = 8.5f / 60.f;

	/** Each mote that lands adds this much rim, fading over MoteRimFadeS. */
	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0"))
	float MoteRim = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0.01", Units = "s"))
	float MoteRimFadeS = 5.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0"))
	float MaxCharge = 0.6f;

	/** The rim stays at least this bright from the arrival to the end of the pop flash, so the glow never breaks. */
	UPROPERTY(EditAnywhere, Category = "Collection", meta = (ClampMin = "0"))
	float CollectionRimFloor = 0.25f;

	/** After the last mote lands. */
	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0", Units = "s"))
	float PopDelayS = 31.f / 60.f;

	/** The model's height at the pop's peak; width keeps the volume. Visual only, the collision is unchanged. */
	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "1"))
	float PopScale = 1.15f;

	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0.01", Units = "s"))
	float PopPeakS = 3.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0.01", Units = "s"))
	float PopDurationS = 12.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0"))
	float PopFlash = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0"))
	float PopRim = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0.01", Units = "s"))
	float PopFlashDurationS = 12.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0"))
	float ShakeScale = 1.f;

	/** The last helix particle of NS_RewardShip after the pop; keep it equal to the system's lifetimes. The HUD slot flashes then. */
	UPROPERTY(EditAnywhere, Category = "Pop", meta = (ClampMin = "0", Units = "s"))
	float HelixEndAfterPopS = 55.f / 60.f;
};

/** Everything outside a hole around the ship darkens and loses colour around the pop. Times count from the pop. */
USTRUCT(BlueprintType)
struct FSKKBRewardScreenDimSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Dim", meta = (Units = "s"))
	float StartS = -3.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Dim", meta = (Units = "s"))
	float PeakS = 0.f;

	UPROPERTY(EditAnywhere, Category = "Dim", meta = (Units = "s"))
	float EndS = 6.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Dim", meta = (ClampMin = "0", ClampMax = "1"))
	float Amount = 0.6f;
};

/** A refracting band that travels out from the ship and fades. Radii are shares of the screen height. */
USTRUCT(BlueprintType)
struct FSKKBRewardScreenWaveSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Wave", meta = (Units = "s"))
	float StartS = 1.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Wave", meta = (Units = "s"))
	float EndS = 22.f / 60.f;

	UPROPERTY(EditAnywhere, Category = "Wave", meta = (ClampMin = "0"))
	float FromRadius = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Wave", meta = (ClampMin = "0"))
	float ToRadius = 0.95f;
};

/**
 * The screen space layer at the pop, a post-process material on the player ship's camera. The material's own
 * parameters hold its shape; these hold its timing and strength. No material: no layer.
 */
USTRUCT(BlueprintType)
struct FSKKBRewardScreenSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Screen")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, Category = "Screen")
	FSKKBRewardScreenDimSettings Dim;

	UPROPERTY(EditAnywhere, Category = "Screen")
	FSKKBRewardScreenWaveSettings Wave;
};

/** The unlock and upgrade reward effect: planet burst, orb to the ship, collection and pop. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBRewardFxSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	USKKBRewardFxSettings();

	UPROPERTY(EditAnywhere, Category = "Systems")
	TObjectPtr<UNiagaraSystem> BurstSystem;

	UPROPERTY(EditAnywhere, Category = "Systems")
	TObjectPtr<UNiagaraSystem> OrbSystem;

	/** The hull's answer to the shot when the planet is off screen. */
	UPROPERTY(EditAnywhere, Category = "Systems")
	TObjectPtr<UNiagaraSystem> CueSystem;

	/** From the orb's arrival: contact, collection, pop and helix. */
	UPROPERTY(EditAnywhere, Category = "Systems")
	TObjectPtr<UNiagaraSystem> ShipSystem;

	UPROPERTY(EditAnywhere, Category = "Systems")
	TSubclassOf<UCameraShakeBase> PopShake;

	UPROPERTY(EditAnywhere, Category = "Timing")
	FSKKBRewardBurstSettings Burst;

	UPROPERTY(EditAnywhere, Category = "Timing")
	FSKKBRewardOrbSettings Orb;

	UPROPERTY(EditAnywhere, Category = "Timing")
	FSKKBRewardShipSettings Ship;

	UPROPERTY(EditAnywhere, Category = "Screen")
	FSKKBRewardScreenSettings Screen;
};
