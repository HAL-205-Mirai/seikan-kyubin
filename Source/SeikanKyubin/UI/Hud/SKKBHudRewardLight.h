#pragma once

#include "CoreMinimal.h"
#include "SKKBHudRewardLight.generated.h"

class UWorld;
class USKKBHudSideSlotWidget;
struct FPlanetReward;

/** A slot whose light waits for its flash, and the time left until that flash. */
struct FSKKBHudWaitingSlot
{
	USKKBHudSideSlotWidget* Slot = nullptr;
	float FlashDelayS = 0.f;
};

/** A gained slot's light: a soft fade at the gain, a charge while it waits, then two hard flashes when the reward effect ends. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudRewardLightTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = "0.01", Units = "s"))
	float FadeInS = 24.f / 60.f;

	/** The slot's scale at the middle of the fade; back to 1 at its end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fade")
	float FadeScale = 1.06f;

	/** The light at the end of the fade; it charges up to HoldTo by the flash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0", ClampMax = "1"))
	float HoldFrom = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0", ClampMax = "1"))
	float HoldTo = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0"))
	float PulseAmount = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hold", meta = (ClampMin = "0"))
	float PulseHz = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float Flash1S = 3.f / 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float DarkS = 3.f / 60.f;

	/** The disabled ink over the slot in the dark frame between the flashes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0", ClampMax = "1"))
	float DarkInk = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float Flash2S = 5.f / 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash")
	float Flash1Scale = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash")
	float Flash2Scale = 1.3f;

	/** From Flash2Scale back to 1, with an overshoot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float SettleS = 8.f / 60.f;

	/** The level number's scale at flash 1, when it changes; back to 1 over LevelPunchS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash")
	float LevelPunch = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float LevelPunchS = 8.f / 60.f;

	/** The ring leaves the slot's edge at flash 2 and grows to RingToScale slot sizes as it fades. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float RingS = 12.f / 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "1"))
	float RingToScale = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flash", meta = (ClampMin = "0.01", Units = "s"))
	float StarS = 10.f / 60.f;

	float GetFlash2StartS() const { return Flash1S + DarkS; }
	float GetSettleStartS() const { return GetFlash2StartS() + Flash2S; }
	float GetFlashEndS() const;
};

/** The mote that flies from the ship to the waiting slot and lands on it at the flash. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudRewardMoteTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mote", meta = (ClampMin = "0.01", Units = "s"))
	float FlightS = 12.f / 60.f;

	/** How far the path's middle rises above the higher end, as a share of the screen height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mote", meta = (ClampMin = "0"))
	float ArcHeight = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mote", meta = (ClampMin = "1"))
	float HeadPx = 12.f;

	/** The streak reaches back to where the head was this long ago. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mote", meta = (ClampMin = "0", Units = "s"))
	float TailS = 4.f / 60.f;
};

/** What a slot draws at one moment. The defaults are the plain slot. */
struct SEIKANKYUBIN_API FSKKBHudRewardLightLook
{
	/** 0 - 1: the light over the plate. */
	float Light = 0.f;
	/** 0 - 1: from gold towards the flash's white. */
	float White = 0.f;
	/** 0 - 1: how far a new slot's disabled look has faded out. */
	float FadeIn = 1.f;
	/** The disabled ink the dark frame adds; 0 at other times. */
	float Ink = 0.f;
	float Scale = 1.f;
	float LevelScale = 1.f;
	/** In slot sizes. */
	float RingScale = 1.f;
	float RingOpacity = 0.f;
	/** 0 - 1 of the star's full size. */
	float StarScale = 0.f;
	/** The level number changes at flash 1. */
	bool bShowNewLevel = true;
};

/** One slot's light from its gain to the end of its flashes. */
struct SEIKANKYUBIN_API FSKKBHudRewardLight
{
	void Start();

	/** FlashDelayS is the time left until the reward effect ends: the flashes start once the fade is done and it is 0 or less. */
	void Advance(float DeltaS, float FlashDelayS, const FSKKBHudRewardLightTuning& Tuning);

	bool IsActive() const { return bActive; }
	bool IsWaitingForFlash() const { return bActive && !SinceFlashS.IsSet(); }
	FSKKBHudRewardLightLook GetLook(const FSKKBHudRewardLightTuning& Tuning) const;

private:
	bool bActive = false;
	float SinceGainS = 0.f;
	float FlashDelayS = 0.f;
	TOptional<float> SinceFlashS;
};

namespace SKKBHudRewardLight
{
	/**
	 * The look SinceGainS after the gain. Before the flash (SinceFlashS unset) the charge ramps towards the flash that is
	 * FlashDelayS away; a far delay holds it at the start.
	 */
	SEIKANKYUBIN_API FSKKBHudRewardLightLook LookAt(float SinceGainS, float FlashDelayS, TOptional<float> SinceFlashS,
		const FSKKBHudRewardLightTuning& Tuning);

	/** Time left until the helix ends, for the latest reward effect whose reward IsSlotReward accepts; 0 without one. */
	SEIKANKYUBIN_API float FlashDelayS(const UWorld* World, TFunctionRef<bool(const FPlanetReward&)> IsSlotReward);

	/** The world's frame time, 0 while paused: UMG ticks while the game is paused and ignores time dilation. */
	SEIKANKYUBIN_API float WorldDeltaS(const UWorld* World);
}

namespace SKKBHudRewardMote
{
	/** A quadratic curve from Start (U 0) to End (U 1) whose control point is ArcPx above the higher end, halfway across. */
	SEIKANKYUBIN_API FVector2D PointAt(const FVector2D& Start, const FVector2D& End, float ArcPx, float U);

	SEIKANKYUBIN_API float EaseInOutCubic(float T);
}
