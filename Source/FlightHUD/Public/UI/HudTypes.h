#pragma once

#include "CoreMinimal.h"
#include "Layout/Geometry.h"

/** What the camera and the ship are doing; decides which HUD layers draw. */
enum class EHudMode : uint8
{
	Flight,
	Aiming,
	FreeCam,
};

/** Flavour of a score event: only a delivery shows its chain count, and an interrupt tints the settle ghost. */
enum class EHudEventKind : uint8
{
	Delivery,
	NearMiss,
	Interrupt,
};

/** One score event as handed to the HUD. The HUD only formats it; it never scores. */
struct FHudEventLine
{
	FString Label;
	float Base = 0.f;
	EHudEventKind Kind = EHudEventKind::Delivery;
	int32 Chain = 1;
};

/** A settle worth showing: the score that arrived, and whether it was a failed delivery. */
struct FHudSettle
{
	float Score = 0.f;
	bool bInterrupt = false;
};

/** A tracked target already projected to screen pixels by the feeding system. */
struct FHudAimRing
{
	int32 Id = 0;
	FVector2f ScreenPos = FVector2f::ZeroVector;
	float ProjectedRadiusPx = 0.f;

	/** A new ring starts at 0; a feed may start it later so the demo can show an already locked target. */
	float Age = 0.f;
};

/**
 * Everything the HUD reads for one frame. Values the game does not have yet keep these defaults: the HUD shows
 * them as they are and never invents its own.
 */
struct FHudFrameInput
{
	EHudMode Mode = EHudMode::Flight;
	float HeadingDeg = 0.f;
	float Speed = 0.f;
	float Distance = 18.f;
	float Energy01 = 1.f;
	int32 CargoCount = 5;
	int32 CargoMax = 5;

	/** Loaded is not count >= max: the stub shows 5 of 5 while nothing is loaded. A real cargo system sets this. */
	bool bCargoFull = false;

	float Score = 0.f;
	int32 Pool = 0;
	float Mult = 1.f;
	float ComboTimeLeft = 0.f;
	bool bComboActive = false;
	FString Status;

	TArray<FHudEventLine> NewEvents;
	bool bSettle = false;
	FHudSettle Settle;
	TArray<FHudAimRing> Rings;
};

/**
 * The HUD's three coordinate spaces and the conversions between them.
 *
 * design   960 x 540, origin top left; scaled by S and letterboxed by Offset.
 * screen   viewport pixels; S is not involved.
 * local    what Slate's MakeText / MakeLines / vertices actually take.
 */
struct FHudMetrics
{
	static constexpr float DesignW = 960.f;
	static constexpr float DesignH = 540.f;

	/** Absolute pixels. */
	FVector2f ViewportPx = FVector2f::ZeroVector;

	/** AllottedGeometry.Scale: the project sets no UIScaleRule, so this is not 1. */
	float SlateScale = 1.f;

	/** min(w / 960, h / 540). */
	float S = 1.f;

	FVector2f Offset = FVector2f::ZeroVector;

	void Update(const FGeometry& Geo)
	{
		const FVector2f Size(Geo.GetAbsoluteSize());
		ViewportPx = Size;
		SlateScale = FMath::Max(Geo.GetAccumulatedLayoutTransform().GetScale(), KINDA_SMALL_NUMBER);
		S = FMath::Min(Size.X / DesignW, Size.Y / DesignH);
		Offset = (Size - FVector2f(DesignW, DesignH) * S) * 0.5f;
	}

	FVector2f FromDesign(float X, float Y) const { return (Offset + FVector2f(X, Y) * S) / SlateScale; }
	FVector2f FromScreen(float X, float Y) const { return FVector2f(X, Y) / SlateScale; }
	float DesignLen(float Units) const { return Units * S / SlateScale; }
	float ScreenLen(float Px) const { return Px / SlateScale; }
	float FontSize(float DesignPx) const { return DesignPx * S / SlateScale; }
};
