#pragma once

#include "CoreMinimal.h"
#include "SeikanShipAttachPoints.generated.h"

/**
 * The ship's attach points: named places on the ship that gameplay reads, or attaches its effects to. Each one comes
 * from a row of the table in SeikanShipAttachPoints.cpp. To add one, add its name here (before Count) and its row
 * there; the ship builds a scene component per point, named after it.
 */
UENUM(BlueprintType)
enum class ESeikanAttachPoint : uint8
{
	/** Where cargo leaves the ship (#14). On the body: it follows the flight direction, not the model's bank. */
	CargoMuzzle,
	/** The visible wing tips, for trails (#18). On the visual root: they follow the model's bank and extra pitch. */
	WingTipLeft,
	WingTipRight,
	/** The centre of the held cargo ring. On the visual root: the ring follows the model's bank and extra pitch. */
	CargoRing,

	Count UMETA(Hidden)
};

/** What an attach point hangs on. */
UENUM()
enum class ESeikanAttachParent : uint8
{
	/** The physics body: follows the flight direction. */
	Body,
	/** The plugin's VisualRoot: also follows the model's bank and extra pitch. */
	Visual,
};

/**
 * A place on the visible model, taken from its bounding box in the ship's frame (X forward, Y right, Z up). Every
 * anchor lies on one of the ship's own axes, through the ship's origin; without a model mesh every anchor is the
 * origin.
 */
UENUM()
enum class ESeikanAttachAnchor : uint8
{
	/** The ship's origin: the collision sphere's centre. */
	Origin,
	/** The model's front end, on the X axis. */
	Nose,
	/** The model's back end, on the X axis. */
	Tail,
	/** The model's right side (+Y), on the Y axis: the right wing tip. */
	Right,
	/** The model's left side (-Y), on the Y axis. */
	Left,
	/** The model's top, on the Z axis. */
	Top,
	/** The model's bottom, on the Z axis. */
	Bottom,
};

/** One row of the attach point table. */
struct FSeikanAttachPointSpec
{
	ESeikanAttachPoint Point = ESeikanAttachPoint::Count;
	ESeikanAttachParent Parent = ESeikanAttachParent::Body;
	ESeikanAttachAnchor Anchor = ESeikanAttachAnchor::Origin;
	/** Metres from the anchor, in the ship's frame: X forward, Y right, Z up. */
	FVector OffsetM = FVector::ZeroVector;
	/** A second point this row also makes, mirrored across the ship's centre plane (Y negated); Count for none. */
	ESeikanAttachPoint Mirror = ESeikanAttachPoint::Count;
};

namespace SeikanAttachPoints
{
	/** The table: one row per point, or per mirrored pair. */
	SEIKANKYUBIN_API TConstArrayView<FSeikanAttachPointSpec> GetTable();

	/**
	 * The row that makes Point, as its own point or as its mirror; null when no row does. bOutMirrored, when given,
	 * says whether Point is the row's mirror, and is set to false when no row makes Point.
	 */
	SEIKANKYUBIN_API const FSeikanAttachPointSpec* FindSpec(ESeikanAttachPoint Point, bool* bOutMirrored = nullptr);

	/** Anchor's location (cm, ship's frame) on a model whose bounding box in the ship's frame is ModelBox. */
	SEIKANKYUBIN_API FVector GetAnchorLocation(ESeikanAttachAnchor Anchor, const FBox& ModelBox);

	/** Point's name: its component's name and the name seikan.NudgeAttachPoint takes. NAME_None for Count. */
	SEIKANKYUBIN_API FName GetPointName(ESeikanAttachPoint Point);

	/** The point called Name, ignoring case; false when there is none. */
	SEIKANKYUBIN_API bool FindPointByName(const FString& Name, ESeikanAttachPoint& OutPoint);

	/** Spec's row as the table spells it, with OffsetM (metres) as its offset. */
	SEIKANKYUBIN_API FString FormatRow(const FSeikanAttachPointSpec& Spec, const FVector& OffsetM);
}
