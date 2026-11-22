#pragma once

#include "CoreMinimal.h"
#include "Math/Interval.h"
#include "UObject/ObjectMacros.h"
#include "AsteroidBeltLayout.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** The volume a belt fills with rocks. */
UENUM(BlueprintType)
enum class ESKKBBeltShape : uint8
{
	/** A flat ring around the belt's centre, in the belt's XY plane; rocks gather in three lobes. */
	Ring,
	/** A box centred on the belt actor. */
	Box,
	/** A spherical shell around the belt's centre. */
	Sphere,
};

/** One size of rock the belt may place, and how often. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBRockSize
{
	GENERATED_BODY()

	/** The rock's radius: the collision sphere, and the size its mesh is scaled to. A size of 0 or less is left out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rock", meta = (ClampMin = "0", Units = "cm"))
	float RadiusCm = 100.f;

	/** How often this size is picked compared with the other sizes. 0 never places this size, not even in the dense arcs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rock", meta = (ClampMin = "0"))
	float Weight = 1.f;
};

/** What a rock looks like: one entry of the belt's look list. A rock picks one entry at random. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBRockLook
{
	GENERATED_BODY()

	/** The rock's mesh. It is scaled so its bounding sphere matches the rock's radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rock")
	TObjectPtr<UStaticMesh> Mesh;

	/** Replaces the mesh's first material; leave it empty to keep the mesh's own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rock")
	TObjectPtr<UMaterialInterface> Material;

	/** The colour of the shards when this rock breaks; usually the rock's own average colour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rock")
	FLinearColor BurstColor = FLinearColor(0.222f, 0.174f, 0.155f);
};

/**
 * Everything the layout needs from a belt. The belt actor fills one from its own fields; MakeDefaultBeltParams returns
 * the start values of those fields. Distances are centimetres. GenerateBeltLayout repairs impossible values (see there).
 */
struct FSKKBBeltLayoutParams
{
	ESKKBBeltShape Shape = ESKKBBeltShape::Ring;

	/** Ring: the inner and outer radius, and half the height, of the flat ring. */
	float InnerRadiusCm = 0.f;
	float OuterRadiusCm = 0.f;
	float HalfHeightCm = 0.f;

	/** Box: half the box's size on each axis. */
	FVector BoxExtentCm = FVector::ZeroVector;

	/** Sphere: the inner and outer radius of the shell. */
	float SphereInnerRadiusCm = 0.f;
	float SphereOuterRadiusCm = 0.f;

	/** How many rocks the belt aims for; the dense arcs count among them. */
	int32 Count = 0;

	/** Seeds every draw: the same seed and the same belt make the same layout. */
	int32 Seed = 0;

	/** The sizes a rock may be; a rock draws one by weight. */
	TArray<FSKKBRockSize> Sizes;

	/** Ring only: the number of dense arcs, and how many of the largest rocks each holds, spaced this far apart. */
	int32 DenseArcCount = 0;
	int32 DenseArcRocks = 0;
	float DenseArcSpacingCm = 0.f;

	/** The least gap between two rocks, and between a rock and a body. */
	float ClearanceCm = 0.f;

	/** How many candidate points a rock tries before it is left out. */
	int32 MaxPlacementTries = 1;

	/** The number of looks the belt has; a rock gets an index below it. A look change does not move any rock. */
	int32 MeshCount = 1;
};

/** The belt's start values: the ring of the design, 180 rocks in three sizes, three dense arcs of seven rocks. */
SEIKANKYUBIN_API FSKKBBeltLayoutParams MakeDefaultBeltParams();

/** One rock of a layout. LocalCm is in the belt's frame; the belt turns it by the belt's own rotation. */
struct FSKKBBeltRock
{
	FVector LocalCm = FVector::ZeroVector;
	float RadiusCm = 0.f;
	int32 MeshIndex = 0;
	/** The mesh's starting rotation. */
	FQuat Rotation = FQuat::Identity;
	/** Unit length. */
	FVector SpinAxis = FVector::UpVector;
	float SpinRadS = 0.f;
	/** In one of the dense arcs. */
	bool bDense = false;
};

/**
 * Places a belt's rocks. Pure: the same inputs give the same rocks, and nothing here reads the world.
 *
 * Positions are drawn from a stream seeded with P.Seed: each ordinary rock draws its size once, then its tries draw
 * in a fixed order (see the .cpp), so once the arcs are full a larger Count keeps the rocks before it; the mesh, rotation and spin come from a second stream, so a change of MeshCount
 * moves nothing. Every index in 0..Count-1 either gets a rock or is counted in OutSkipped: the result's size plus the
 * skip count is Count.
 *
 * Impossible values are repaired first and each kind of repair is noted once in OutWarning, one note per line: an
 * inner radius above its outer radius is swapped with it; a negative radius, extent, half height or arc spacing is made
 * positive; a negative Count becomes 0 and MaxPlacementTries below 1 becomes 1; a negative arc count, arc rock count or
 * clearance becomes 0; a size without a radius is dropped, and when no size is left to pick (none, or all without
 * weight) every rock is one 100 cm size. A MeshCount below 1 reads as 1 (no note: an empty look list is a normal
 * state while a belt is set up).
 *
 * @param ObstaclesLocal  Bodies to keep clear of, in the belt's frame. A rock keeps ClearanceCm from each.
 * @param SweptRadii      Distances from the belt's centre that a moving body sweeps. A rock whose distance, grown by
 *                        its radius, falls in one is left out. They already hold the bodies' own clearance, so
 *                        ClearanceCm is not added to them.
 * @param SpinRadSRange   The range a rock's spin speed is drawn from.
 * @param OutSkipped      Rocks that found no free point, or whose dense arc found no clear phase.
 */
SEIKANKYUBIN_API TArray<FSKKBBeltRock> GenerateBeltLayout(const FSKKBBeltLayoutParams& P,
	const TArray<FSphere>& ObstaclesLocal, const TArray<TInterval<double>>& SweptRadii, FFloatInterval SpinRadSRange,
	int32* OutSkipped = nullptr, FString* OutWarning = nullptr);
