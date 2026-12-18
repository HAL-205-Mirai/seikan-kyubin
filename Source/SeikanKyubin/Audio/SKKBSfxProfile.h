#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Sound/SoundBase.h"
#include "SKKBSfxProfile.generated.h"

class USoundAttenuation;
class USoundClass;

/** One one-shot sound. An empty Sound means silence; the request is still made. A looping sound is refused. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx") TObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0")) float Volume = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0.1")) float Pitch = 1.f;

	float PlaybackPitch(float Multiplier) const { return (Pitch > 0.f ? Pitch : 1.f) * Multiplier; }
	/** A sound that this one-shot slot plays: set and not looping. */
	bool CanPlayOneShot() const;
};

/** One looping sound that may follow a value from 0 to 1. The defaults make a plain loop. A non-looping sound is refused. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBSfxLoop
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx") TObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0")) float Volume = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0", Units="s")) float FadeSeconds = 0.15f;
	/** Volume multiplier while the followed value is 0; it is 1 at the value 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0")) float VolumeAtZero = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0.1")) float PitchAtZero = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx", meta=(ClampMin="0.1")) float PitchAtOne = 1.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBShipSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfxLoop EngineLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfxLoop WindLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx AfterburnerOn;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfxLoop AfterburnerLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx AfterburnerOff;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx EnergyEmpty;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx EnergyFull;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx DriftStart;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfxLoop DriftLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx DriftBoost;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx DriftChargeStart;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfxLoop DriftChargeLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx DriftChargeLevelUp;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx DriftChargeMax;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx DriftChargeEnd;

	FSKKBShipSfx() { DriftChargeLoop.PitchAtOne = 1.2f; }
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship", meta=(ClampMin="0")) float DriftBoostSemitonesPerLevel = 1.f;

	float BoostPitch(int32 Level) const
	{
		return FMath::Pow(2.f, (FMath::Clamp(Level, 1, 3) - 1) * DriftBoostSemitonesPerLevel / 12.f);
	}
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx SharpTurn;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfxLoop BrakeLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx Reset;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBSfx TopSpeed;

	/** The top speed sound plays when the speed share rises to this value; it re-arms once the share falls 0.05 below it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship", meta=(ClampMin="0", ClampMax="1")) float TopSpeedFraction = 0.98f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBContactSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBSfx ImpactLight;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBSfx ImpactHeavy;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBSfxLoop SlideLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBSfx PlanetImpact;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBSfx BoundaryImpact;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBSfxLoop BoundaryWarningLoop;

	/** An impact at or above this approach speed is heavy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact", meta=(ClampMin="0", Units="m/s")) float HeavyImpactSpeedMs = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact", meta=(ClampMin="0", Units="m")) float BoundaryWarningDistanceM = 150.f;
	/** The slide loop stays on this long after the last continuing contact. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact", meta=(ClampMin="0", Units="s")) float SlideReleaseSeconds = 0.15f;
};

/** General cargo sounds; they are also the fallback of every cargo type. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBCargoSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx SiteEnter;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx Pickup;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx SpacePickup;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx SlowMotionIn;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx SlowMotionOut;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx Delivered;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo", meta=(ClampMin="0", Units="s")) float DeliveredAfterContactS = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx SeedGrow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx SeedFullGrown;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx FoodSpill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfxLoop FoodLeakLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfxLoop FrozenFrostLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx ExpressExpired;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx Dropped;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx HoldFull;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfxLoop AbsorbLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBSfx Received;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBGateShotSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx SnapEnter;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx GatePass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx GateFlash;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfxLoop GateHumLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx BubbleForm;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx BubblePop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx Capture;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBSfx Impact;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBOrderSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Order") FSKKBSfx Offered;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Order") FSKKBSfx Completed;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Order") FSKKBSfx RuleFailed;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Order") FSKKBSfx Withdrawn;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Order") FSKKBSfx GuideTargetChanged;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBScoreSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx NearMiss;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx Tick;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx DriftTick;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx Delivery;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx MultiplierUp;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx MultiplierMax;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfxLoop ComboLowLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx Payout;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx Interrupted;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBSfx MatchEnd;

	/** The Tick pitch rises by this much per event of the chain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score", meta=(ClampMin="0")) float TickPitchPerChain = 0.05f;
	/** The combo-low loop plays while the combo window has less than this share left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score", meta=(ClampMin="0", ClampMax="1")) float ComboLowFraction = 0.25f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBRoundSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx CountdownBeep;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx Start;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx TimeWarning;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx FinalCountdownTick;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx End;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx Pause;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBSfx Resume;

	/** Time left at which a time warning plays, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round", meta=(ClampMin="0")) TArray<float> TimeWarningsS = {60.f, 30.f};
	/** The final countdown ticks once per second from this time left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round", meta=(ClampMin="0", Units="s")) float FinalCountdownS = 10.f;
	/** The countdown beep plays once per whole second of the round intro's last this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round", meta=(ClampMin="0")) int32 IntroCountdownBeats = 3;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBExpresswaySfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBSfx Captured;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBSfx Enter;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBSfxLoop RideLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBSfx ExitGate;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBSfx ExitSide;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBSfxLoop GateHumLoop;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBEnvironmentSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfxLoop PlanetRingLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfxLoop StarLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfx FogEnter;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfxLoop FogLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfx FogExit;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfxLoop SiteLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBSfx SiteDismissed;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudSfx
{
	GENERATED_BODY()

	/** Plays for a ...SlamStart slot that has no sound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx SlamStart;
	/** Plays for a ...SlamLand slot that has no sound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx SlamLand;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx RoundIntroTitleSlamStart;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx RoundIntroTitleSlamLand;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx RoundEndTitleSlamStart;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx RoundEndTitleSlamLand;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx SettleGhostLand;
	/** A toast starts its fade in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx ToastShow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx RoundEndCardLand;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBSfx RoundEndStampLand;
};

/** The sounds of one cargo type. They replace the general cargo sounds for that type. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBCargoTypeSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx Pickup;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfxLoop CarryLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx RuleArmed;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx WarningStart;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx WarningTick;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx WarningClear;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx Failed;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx Delivered;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx Launched;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfxLoop ShotFlightLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx ShotHit;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type") FSKKBSfx ShotMissed;

	/** Time between warning ticks when the grace has just begun to run out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type", meta=(ClampMin="0", Units="s")) float WarningTickIntervalMaxS = 1.f;
	/** Time between warning ticks when no grace is left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type", meta=(ClampMin="0", Units="s")) float WarningTickIntervalMinS = 0.25f;
	/** Only a time-limit rule uses this: the warning begins when this much time is left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Type", meta=(ClampMin="0", Units="s")) float WarningLeadSeconds = 10.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHandoverSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBSfx PickupPopOut;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBSfxLoop PickupSpinLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBSfx PickupMount;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBSfx DeliveryRelease;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBSfxLoop DeliverySpinLoop;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBSfx DeliveryContact;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBRewardSfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reward") FSKKBSfx Burst;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reward") FSKKBSfx OrbArrive;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reward") FSKKBSfx Upgrade;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reward") FSKKBSfx Unlock;
};

/** Every gameplay sound of the game. A slot with no sound is silent; the request for it is still made. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBSfxProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Gameplay sounds are requested only while the view flow's target view is this one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx") FName GameplayView = TEXT("gameplay");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sfx") TObjectPtr<USoundAttenuation> Attenuation3D;
	/** The sound class that the sound effect volume setting drives; every sound of this profile and of the UI sound profile belongs to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sound") TObjectPtr<USoundClass> SoundClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ship") FSKKBShipSfx Ship;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Contact") FSKKBContactSfx Contact;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FSKKBCargoSfx Cargo;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handover") FSKKBHandoverSfx Handover;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Reward") FSKKBRewardSfx Reward;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gate Shot") FSKKBGateShotSfx GateShot;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Order") FSKKBOrderSfx Order;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score") FSKKBScoreSfx Score;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Round") FSKKBRoundSfx Round;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Expressway") FSKKBExpresswaySfx Expressway;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Environment") FSKKBEnvironmentSfx Environment;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") FSKKBHudSfx Hud;

	/** Cargo type tag -> its sounds. Empty slots inherit Normal before general pickup and delivery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo Types", meta=(Categories="Cargo.Type")) TMap<FGameplayTag, FSKKBCargoTypeSfx> CargoTypes;

	/** The profile of the project settings; without one, the defaults of this class (silence). */
	static const USKKBSfxProfile& Get();
	TOptional<FSKKBCargoTypeSfx> ResolveCargoSounds(FGameplayTag Type) const;
	/** Whether the seed-ready cue is heard for Type: the slot has a sound and the carry rules resolve an entry for the type. */
	bool HasSeedFullGrownCue(FGameplayTag Type) const;

#if WITH_EDITOR
	/** Reports a looping sound in a one-shot slot and a non-looping sound in a loop slot, by slot. */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
