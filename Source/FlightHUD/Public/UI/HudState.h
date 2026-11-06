#pragma once

#include "CoreMinimal.h"
#include "UI/HudTypes.h"

/** Wrap to (-180, 180], the range the heading ruler and the compass index work in. */
namespace FHudMath
{
	float Wrap180(float Deg);
}

namespace FHudEase
{
	float CubicOut(float T);
}

/** Every string the HUD writes. Pure, so the eyeball rules stay testable without Slate. */
namespace FHudFormat
{
	FString Heading(float Deg);
	FString Speed(float Speed);
	FString Radius(float Distance);

	/** Floor, with thousands separators. */
	FString Score(float Value);

	FString Mult(float Value);
	FString Ghost(float Value);

	/** "納品 +200 ×3": chain only for a delivery of two or more. */
	FString EventLine(const FHudEventLine& Line);

	/** N NE E SE S SW W NW for a heading. */
	FString Compass(float Deg);
}

/** The energy bar's lagged fill. */
struct FHudInstrumentState
{
	float DisplayEnergy = 1.f;

	void Reset(float Ratio01) { DisplayEnergy = Ratio01; }

	/** One exponential step towards Ratio01; snaps once the gap is under 0.0005. */
	void Update(float Ratio01, float Dt);
};

/** One row of the score event list, with its own animation clock. */
struct FHudComboEvent
{
	FString Text;
	float Age = 0.f;

	/** Slot from the top, 0 = newest. Its y chases the slot so a shift glides. */
	int32 Index = 0;

	/** Layout of the event list, in design units; FHudComboState repeats them for its callers. */
	static constexpr float EventTop = 452.8f;
	static constexpr float EventStep = 12.f;

	float Y = EventTop;
};

/** A number shown counting from its previous value to a new one, easing out over Duration. */
struct FHudCountUp
{
	float Duration = 0.5f;
	float From = 0.f;
	float To = 0.f;
	float Age = 0.f;

	float Value() const;

	/** Counts up to a larger target from the value shown now; a smaller one is shown at once. */
	void Retarget(float Target);
	void Snap(float Target);
};

/** The score layer: the counted pool and total, the combo row's punch, the event list, the settle ghost. */
struct FHudComboState
{
	/** Layout of the event list, in design units. */
	static constexpr float EventTop = FHudComboEvent::EventTop;
	static constexpr float EventStep = FHudComboEvent::EventStep;

	/** Where the combo row and the ghost start, in design units. */
	static constexpr float RowX = 474.75f;
	static constexpr float RowY = 426.1f;

	/** Caps the demo and preview mults; the game's cap arrives as FHudFrameInput::MultMax. */
	static constexpr float MultCap = 5.f;

	/** The ghost counts from the pool to the settled score, holds, then flies to the total, which counts up after it lands. */
	FHudComboTuning Tuning;

	FHudCountUp Pool;
	FHudCountUp Total;
	FHudCountUp GhostCount;
	float TotalHold = 0.f;
	float Punch = 0.f;
	float Blink = 0.f;
	float LastMult = 1.f;

	TArray<FHudComboEvent> Events;
	TArray<FHudEventLine> PendingEvents;
	float EventCooldown = 0.f;

	bool bGhost = false;
	float GhostAge = 0.f;
	bool bGhostInterrupt = false;

	void Reset();

	/**
	 * Queues the line; Update shows one queued line every EventInterval. A line pushed while a ghost is up is
	 * dropped: the next combo shows from its current state at the landing.
	 */
	void Push(const FHudEventLine& Line);

	/** Stops the shown rows at the end of their entry, so the designer can hold them still. */
	void HoldEventsEntered();

	/**
	 * Clears the event rows, freezes the total until the ghost lands and sends a ghost counting from the pool's
	 * current display value, hidden or not, to InScore.
	 */
	void Settle(float InScore, bool bInterrupt);

	void Update(float Dt, float TotalScore, float InPool, float Mult);

	float DisplayTotal() const { return Total.Value(); }
	float DisplayPool() const { return Pool.Value(); }
	float GhostValue() const { return GhostCount.Value(); }

	/** A row's entry and fade, combined with its slot on the ladder. */
	float EventScale(const FHudComboEvent& Event) const;
	float EventOffset(const FHudComboEvent& Event) const;
	float EventOpacity(const FHudComboEvent& Event) const;

	float PunchScale() const { return 1.f + Tuning.PunchScale * Punch; }

	/** Alpha of the timer bar's fill: dimmed on the off beats once the time left is short. */
	float TimerAlpha(float TimeLeft) const;

	/** 0 before GhostFlyStart, 1 at GhostLife. */
	float GhostFly() const;
	/** 1 while the ghost is drawn and fading as it lands; 0 when no ghost is up. */
	float GhostOpacity() const;

	/** Horizontal design-unit jitter of an interrupt ghost during its first InterruptShakeTime. */
	float GhostShake() const;

private:
	/** Newest first; the fourth one pushes the oldest out without a fade. */
	void ShowEvent(const FHudEventLine& Line);
	void ShowNextPendingEvent(float Dt);
};

/** The target rings and their acquisition animation. */
struct FHudAimState
{
	TArray<FHudAimRing> Rings;

	void Reset() { Rings.Reset(); }

	/** Shows the feed as it is: the feed owns every ring's age. */
	void Update(TConstArrayView<FHudAimRing> Feed) { Rings = TArray<FHudAimRing>(Feed); }

	/** Screen-pixel radius drawn for a projected target, SizeRatio times its size; a non-finite one gets the floor. */
	static float Radius(float ProjectedRadiusPx, float SizeRatio)
	{
		return FMath::IsFinite(ProjectedRadiusPx) ? FMath::Max(12.f, ProjectedRadiusPx * SizeRatio + 6.f) : 12.f;
	}

	static float Scale(float Age);
	static float Opacity(float Age);
	static float Spin(float Age);
	static bool IsLocked(float Age);
};

/** A new session starts from nothing: the combo row, its rows and ghost, and the rings go; the energy bar starts at Energy01. */
void HudResetForNewSession(FHudComboState& Combo, FHudAimState& Aim, FHudInstrumentState& Instrument, float Energy01);
