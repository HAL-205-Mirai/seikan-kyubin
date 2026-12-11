#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "SKKBHudWaypointFrame.generated.h"

class UTexture2D;

UENUM()
enum class ESKKBHudWaypointKind : uint8
{
	Pickup,
	Destination,
};

enum class ESKKBHudWaypointRange : uint8
{
	Close,
	Mid,
	Long,
	Ignore,
};

/** Values of the waypoint layer; lengths are in the layer's local units, the prototype's stage px. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudWaypointTuning
{
	GENERATED_BODY()

	/** Long markers closer than this on screen merge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float MergeRadius = 48.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float FadeInSeconds = 0.12f;

	/** The marker centre sits this far above the planet's top on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float Lift = 48.f;

	/** The reserved box stays this far inside the layer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float ScreenMargin = 32.f;

	/** Left, top, right, bottom around the marker centre; the label is on the left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint")
	FMargin ReservedBox = FMargin(104.f, 40.f, 40.f, 40.f);

	/** The leader line starts this far from the marker centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float LineStart = 20.f;

	/** The leader line ends this far short of the planet's top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float LineEnd = 4.f;

	/** The leader line is at most this far from the marker centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float LineMax = 96.f;

	/** A marker over a HUD panel looks for a free place within this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float AvoidSearchRadius = 420.f;

	/** A marker moved further than this from its place above the planet shows the chevron instead of the leader line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float AvoidArrowOffset = 45.f;

	/** A Close marker grows as the ship approaches, up to this scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "1"))
	float CloseMaxScale = 2.f;

	/** Per second rate at which a marker's position and scale follow their targets; 0 follows at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waypoint", meta = (ClampMin = "0"))
	float SmoothingSpeed = 12.f;
};

/** Ship-to-planet distance bands in metres: Close under CloseM, Mid under MidM, Long under LongM, none beyond. */
struct SEIKANKYUBIN_API FSKKBHudWaypointBands
{
	float CloseM = 200.f;
	float MidM = 1500.f;
	float LongM = 4000.f;
};

/** One planet; Centre and Radius are the planet's projected centre and radius in layer units. */
struct SEIKANKYUBIN_API FSKKBHudWaypointTarget
{
	uint32 Id = 0;
	ESKKBHudWaypointKind Kind = ESKKBHudWaypointKind::Destination;
	FVector2D Centre = FVector2D::ZeroVector;
	float Radius = 0.f;
	float DistanceM = 0.f;
	/** Behind the camera or outside the layer: Centre and Radius are unused. */
	bool bOffScreen = false;
	/** Unit direction from the layer centre towards an off-screen target, +Y down. */
	FVector2D EdgeDirection = FVector2D(0.0, 1.0);
	/** Pickup only: the cargo icon of the order at this place; unset shows the marker's own icon. */
	TWeakObjectPtr<UTexture2D> Icon;
};

/** Absolute in the layer, not relative to the marker. */
struct SEIKANKYUBIN_API FSKKBHudWaypointLine
{
	FVector2D Start = FVector2D::ZeroVector;
	FVector2D End = FVector2D::ZeroVector;
};

/** Identity of a marker across ticks: a marker whose key is new fades in. Id is the target's, or the lowest member Id of a merged marker. */
struct SEIKANKYUBIN_API FSKKBHudWaypointKey
{
	uint32 Id = 0;
	bool bLong = false;
	bool bMerged = false;

	bool operator==(const FSKKBHudWaypointKey& Other) const
	{
		return Id == Other.Id && bLong == Other.bLong && bMerged == Other.bMerged;
	}

	friend uint32 GetTypeHash(const FSKKBHudWaypointKey& Key)
	{
		return HashCombine(HashCombine(GetTypeHash(Key.Id), GetTypeHash(Key.bLong)), GetTypeHash(Key.bMerged));
	}
};

struct SEIKANKYUBIN_API FSKKBHudWaypointMarker
{
	FSKKBHudWaypointKey Key;
	ESKKBHudWaypointKind Kind = ESKKBHudWaypointKind::Destination;
	ESKKBHudWaypointRange Range = ESKKBHudWaypointRange::Ignore;
	/** Layer units; whole numbers from Build, smoothed after FSKKBHudWaypointMotion. */
	FVector2D Centre = FVector2D::ZeroVector;
	/** Close markers grow with the approach; 1 for every other marker. Scales the icon, the lift, the reserved box and the line start. */
	float Scale = 1.f;
	/** Close and Mid only. */
	TOptional<FSKKBHudWaypointLine> Line;
	/** The planet's top the leader line aims at; set only when the marker may have a line. */
	TOptional<FVector2D> LineTo;
	/** Screen angle of the chevron in degrees, 0 points to +X; set on an edge marker. */
	TOptional<float> ArrowAngleDeg;
	/** The target's icon; a merged marker has the one of its lowest Id member. */
	TWeakObjectPtr<UTexture2D> Icon;
	/** "820", "1.2", "×3" or empty. */
	FString Number;
	/** "m", "km" or empty. */
	FString Unit;
};

namespace SKKBHudWaypoint
{
	SEIKANKYUBIN_API ESKKBHudWaypointRange RangeOf(float DistanceM, const FSKKBHudWaypointBands& Bands);

	/** Under 1000 m whole metres, else km with one decimal (port of formatDistance: round to whole metres first). */
	SEIKANKYUBIN_API void FormatDistance(float DistanceM, FString& OutNumber, FString& OutUnit);

	/** 1 from CloseM on; under it CloseM / DistanceM, at most CloseMaxScale (a world-fixed size that equals the screen size at CloseM). */
	SEIKANKYUBIN_API float ScaleOf(float DistanceM, const FSKKBHudWaypointBands& Bands, const FSKKBHudWaypointTuning& Tuning);

	/** Lift above the planet's top, clamped so the reserved box keeps the margin inside LayerSize; rounded to whole units. Scale multiplies the lift and the box. */
	SEIKANKYUBIN_API FVector2D PlaceAbovePlanet(const FVector2D& PlanetCentre, float PlanetRadius, const FVector2D& LayerSize, const FSKKBHudWaypointTuning& Tuning, float Scale = 1.f);

	/** The unit screen direction (+Y down) of a point in camera space (X forward, Y right, Z up); straight down for a point on the view axis. */
	SEIKANKYUBIN_API FVector2D EdgeDirectionOfView(const FVector& ViewPos);

	/** True when the camera space point is deeper than RadiusCm plus NearClipCm, so a sphere of RadiusCm round it projects to a finite size. */
	SEIKANKYUBIN_API bool IsDeeperThanSphere(const FVector& ViewPos, double RadiusCm, double NearClipCm);

	/** The marker's render pivot: the icon centre's share of the reserved box on each axis; 0 on an axis whose two sides sum to under 1. */
	SEIKANKYUBIN_API FVector2D IconCentrePivot(const FMargin& ReservedBox);

	/** Where the ray from the layer centre along Direction meets the rectangle the reserved box stays in (as PlaceAbovePlanet); rounded to whole units. */
	SEIKANKYUBIN_API FVector2D EdgePlace(const FVector2D& Direction, const FVector2D& LayerSize, const FSKKBHudWaypointTuning& Tuning);

	/** Where the chevron sits for a screen angle: on the border of a box of HalfSize around Centre (port of r = min(hx/|ux|, hy/|uy|)). */
	SEIKANKYUBIN_API FVector2D ArrowOffset(float AngleDeg, const FVector2D& HalfSize, const FVector2D& Centre);

	/** From LineStart off the marker centre toward the planet's top, ending LineEnd short of it, at most LineMax from the centre; unset when shorter than 2 units (port of the leader line in waypointFrame). Scale multiplies LineStart. */
	SEIKANKYUBIN_API TOptional<FSKKBHudWaypointLine> LeaderLine(const FVector2D& MarkerCentre, const FVector2D& PlanetTop, const FSKKBHudWaypointTuning& Tuning, float Scale = 1.f);

	/** The markers to draw for the targets, in a stable order (by key Id). A marker keeps off AvoidRects, HUD panels in layer units. */
	SEIKANKYUBIN_API TArray<FSKKBHudWaypointMarker> Build(TConstArrayView<FSKKBHudWaypointTarget> Targets, const FVector2D& LayerSize, const FSKKBHudWaypointBands& Bands,
		const FSKKBHudWaypointTuning& Tuning, TConstArrayView<FBox2D> AvoidRects);
}

/** Smoothed centre and scale per marker key. */
struct SEIKANKYUBIN_API FSKKBHudWaypointMotion
{
	/** Moves each marker's centre and scale towards the values Build gave, at Speed per second (a new key, or Speed 0 or less, takes them at once), and aims its leader line from the smoothed centre. Forgets the keys that are gone. Call once per tick. */
	void Advance(TArray<FSKKBHudWaypointMarker>& Markers, float DeltaSeconds, float Speed, const FSKKBHudWaypointTuning& Tuning);

private:
	struct FPose
	{
		FVector2D Centre = FVector2D::ZeroVector;
		float Scale = 1.f;
	};

	TMap<FSKKBHudWaypointKey, FPose> PoseByKey;
};

/** Fade-in ages per marker key. */
struct SEIKANKYUBIN_API FSKKBHudWaypointFades
{
	/** Ages the keys that are still shown, starts new ones at 0 and forgets the rest. Call once per tick. */
	void Advance(TConstArrayView<FSKKBHudWaypointKey> ShownKeys, float DeltaSeconds);

	/** 0 on the tick a key appears, linear to 1 over FadeInSeconds; 1 when FadeInSeconds is 0 or less. */
	float OpacityOf(const FSKKBHudWaypointKey& Key, float FadeInSeconds) const;

private:
	TMap<FSKKBHudWaypointKey, float> AgeByKey;
};
