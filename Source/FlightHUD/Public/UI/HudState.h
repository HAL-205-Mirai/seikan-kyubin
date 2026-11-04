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

	/** "納品 + ニアミス +400": labels joined, then the summed base. */
	FString MergeEvents(TConstArrayView<FHudEventLine> Lines);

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
	float Y = 452.8f;

	static float Scale(float Age);
	static float Offset(float Age);
	static float Opacity(float Age);
};

/** The score layer: the displayed total, the combo row's punch, the event list, the settle ghost. */
struct FHudComboState
{
	static constexpr int32 MaxEvents = 3;
	static constexpr float EventLife = 1.5f;
	static constexpr float EventTop = 452.8f;
	static constexpr float EventStep = 12.f;

	/** Where the combo row and the ghost start, in design units. */
	static constexpr float RowX = 474.75f;
	static constexpr float RowY = 426.1f;

	/** Right edge the ghost flies to, and the y it lands on. */
	static constexpr float ScoreRight = 777.2f;
	static constexpr float GhostLandY = 127.f;

	static constexpr float GhostFlyStart = 0.4f;
	static constexpr float GhostLife = 0.7f;
	static constexpr float SettleHold = 0.7f;
	static constexpr float PunchTime = 0.15f;
	static constexpr float MultCap = 5.f;

	float DisplayTotal = 0.f;
	float TotalHold = 0.f;
	float Punch = 0.f;
	float Blink = 0.f;
	float LastMult = 1.f;

	TArray<FHudComboEvent> Events;

	bool bGhost = false;
	float GhostAge = 0.f;
	float GhostScore = 0.f;
	bool bGhostInterrupt = false;

	void Reset();

	/** Newest first; the fourth one pushes the oldest out without a fade. */
	void Push(const FHudEventLine& Line);

	/** Freezes the total for SettleHold and sends a ghost to the score. */
	void Settle(float InScore, bool bInterrupt);

	void Update(float Dt, float TotalScore, float Mult);

	/** 0 before GhostFlyStart, 1 at GhostLife. */
	float GhostFly() const;
	float GhostOpacity() const;
	float GhostY() const;

	/** Design-space x of the ghost's left edge; HalfWidthDesign is the measured text width. */
	float GhostX(float HalfWidthDesign) const;
};

/** The target rings and their acquisition animation. */
struct FHudAimState
{
	TArray<FHudAimRing> Rings;

	void Reset() { Rings.Reset(); }

	/** Ages the rings still tracked, adds the new ones at their feed age, drops the rest. */
	void Update(float Dt, TConstArrayView<FHudAimRing> Feed);

	/** Screen-pixel radius drawn for a projected target. */
	static float Radius(float ProjectedRadiusPx) { return FMath::Max(12.f, ProjectedRadiusPx + 6.f); }

	static float Scale(float Age);
	static float Opacity(float Age);
	static float Spin(float Age);
	static bool IsLocked(float Age);
};
