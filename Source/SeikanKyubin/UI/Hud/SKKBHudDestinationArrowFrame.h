#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "SKKBHudDestinationArrowFrame.generated.h"

/** The arrow's own space: Unreal frame, the nose points along +X, Y is right, Z is up. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudDestinationArrowShape
{
	GENERATED_BODY()

	/** Ahead of the centre, so the arrow keeps a length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "1"))
	float NoseX = 52.f;

	/** Behind the centre, so the arrow keeps a length. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMax = "-1"))
	float TailX = -50.f;

	/** Each wing tip is this far from the centre line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	float WingHalfSpan = 36.f;

	/** The wing tips sit this far above the tail centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	float WingLift = 8.f;

	/** The keel tip sits this far below the tail centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	float KeelDrop = 18.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudDestinationArrowView
{
	GENERATED_BODY()

	/** Negative looks down on the arrow: a target ahead points up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow")
	float ViewElevationDeg = -28.f;

	/** In shape units from the eye; lower gives a stronger perspective. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "1"))
	float PerspectiveDistance = 300.f;

	/** A level arrow pointing sideways covers this part of the slot width. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "0"))
	float LengthInSlot = 0.8f;

	/** Per second, the arrow covers 1 - exp(-this) of the angle to a new target; 0 turns at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "0"))
	float TurnInterpSpeed = 8.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudDestinationArrowStroke
{
	GENERATED_BODY()

	/** In slot-local units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "0"))
	float LineThickness = 4.f;

	/** A corner's point reaches at most this many half thicknesses, then it is cut flat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "1"))
	float MiterLimit = 3.f;
};

enum class ESKKBHudDestinationArrowFace : uint8
{
	LeftWing,
	RightWing,
	Keel,
};

/** One face in slot-local units, +Y down. */
struct SEIKANKYUBIN_API FSKKBHudDestinationArrowFace
{
	ESKKBHudDestinationArrowFace Face = ESKKBHudDestinationArrowFace::LeftWing;

	/** Nose first, then the two other corners. */
	TStaticArray<FVector2D, 3> Fill;

	/** A triangle list: the stroke centred on the three edges. */
	TArray<FVector2D> Outline;
};

namespace SKKBHudDestinationArrow
{
	/** The stops when there is any, else the planets. */
	SEIKANKYUBIN_API TArray<FVector> Destinations(TConstArrayView<FVector> StopLocations, TConstArrayView<FVector> PlanetLocations);

	/** Current turned toward Target along the shortest arc, eased out and independent of the frame rate. Both are unit vectors. */
	SEIKANKYUBIN_API FVector TurnedToward(const FVector& Current, const FVector& Target, float InterpSpeed, float DeltaSeconds);

	/** The three faces in draw order, far first; empty for a direction that is nearly zero or a slot that is not positive. The direction is in the camera's frame. */
	SEIKANKYUBIN_API TArray<FSKKBHudDestinationArrowFace> Build(const FVector& DirectionInCameraSpace, const FSKKBHudDestinationArrowShape& Shape,
		const FSKKBHudDestinationArrowView& View, const FSKKBHudDestinationArrowStroke& Stroke, const FVector2D& SlotSize);
}
