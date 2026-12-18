#pragma once

#include "CoreMinimal.h"
#include "Ship/DriftCharge/SKKBDriftCharge.h"

class USKKBShipTuning;

/**
 * The drift charge's folded shards, ported from the drift shell prototype (src/effects/drift-shell: intake.ts, params.ts
 * and drawShard and the chips loop of draw.ts). While the ship charges, folded shards fly into it from all sides; when the
 * sphere fractures, chips fly out. Both are drawn as one triangle list in the sphere's local space, in resting shell radii.
 * Pure logic, no engine world: USKKBDriftChargeComponent writes the result to its stroke mesh.
 */
namespace SKKBDriftShards
{
	/** params.ts intake: shard groups per IntakeDensityWindowFrames prototype frames. */
	inline constexpr double IntakeDensity = 32;
	inline constexpr double IntakeDensityWindowFrames = 96;
	/** The farthest any shard vertex gets from the sphere's centre, in shell radii. */
	inline constexpr float IntakeReach = 1.45f;
	inline constexpr int32 IntakeSeed = 731;
	inline constexpr double IntakePairChance = 0.9;
	inline constexpr float IntakeCompanionLight = 0.63f;
	inline constexpr float IntakeWidth = 0.90f;
	inline constexpr float IntakeLength = 0.36f;
	/** A shard lives IntakeTravelFrames - 1 frames from its birth. */
	inline constexpr double IntakeTravelFrames = 16;
	inline constexpr float IntakeFeather = 0.56f;
	inline constexpr float IntakeGlow = 0.14f;
	/** Where a shard's fold is when it arrives, in shell radii. */
	inline constexpr float IntakeArrivalTip = 0.13f;

	/** params.ts impact: the chips that fly out of a fractured sphere. */
	inline constexpr float ChipLength = 0.18f;
	inline constexpr float ChipOpacity = 0.45f;
	inline constexpr float ChipFeather = 0.56f;
	inline constexpr float ChipGlow = 0.14f;

	/** One shard or chip is two folded faces: 2 x (1 + 2 x 3 + 2 x 3 + 2 x 3) vertices with the glow. */
	inline constexpr int32 VerticesPerStroke = 42;

	/** The most shards one frame draws; the intake keeps 6 to 14 alive. */
	inline constexpr int32 MaxShards = 16;
	inline constexpr int32 MaxChips = SKKBDriftCharge::ExplosionChipsBase + SKKBDriftCharge::ExplosionChipsPerLevel * SKKBDriftCharge::HighestLevel;
	inline constexpr int32 MaxStrokeVertices = (MaxShards + MaxChips) * VerticesPerStroke;

	/** intake.ts Shard: where a shard is on its way in, in resting shell radii and radians. */
	struct FShard
	{
		int32 Id = 0;
		/** Prototype frames since the shard was born. */
		double Age = 0.0;
		/** Azimuth of the shard's direction in the view plane. */
		float Angle = 0.f;
		/** The shard's depth along the view axis, -0.48..0.48 of its tip radius. */
		float Depth = 0.f;
		/** Distance of the fold's centre from the sphere's centre. */
		float Tip = 0.f;
		float Length = 0.f;
		float Width = 0.f;
		/** Turn of the fold's axis from the radial direction, radians. */
		float Pivot = 0.f;
		float Fold = 0.f;
		bool bGlint = false;
		float Brightness = 1.f;
	};

	/**
	 * The triangle list of the shards: one vertex per triangle corner, positions in the camera's frame (X forward, Y right,
	 * Z up) so that the mesh turns with the camera like the sphere. UV0 = (R, G) and UV1 = (B, A) of the vertex's colour in
	 * linear HDR: a procedural mesh keeps its vertex colours in 8 bits, which cannot hold values above 1.
	 */
	struct FStrokeMesh
	{
		TArray<FVector> Positions;
		TArray<FVector2D> UV0;
		TArray<FVector2D> UV1;
		TArray<int32> Triangles;

		int32 NumVertices() const { return Positions.Num(); }

		/** Adds zero-area triangles with no light until the mesh has VertexCount vertices: a section keeps its vertex count. */
		void PadTo(int32 VertexCount);
	};

	/** The colour a stroke gets: a tint, or the rainbow's hue wheel at a phase plus the stroke's own offset. */
	struct FStrokeColour
	{
		FLinearColor Tint = FLinearColor::White;
		bool bRainbow = false;
		float Phase = 0.f;
		float Saturation = 0.f;

		/** HueOffset is in cycles; ignored unless bRainbow. */
		FLinearColor At(float HueOffset) const;
	};

	/** The stroke colour of an explosion or charge colour at a rainbow phase. */
	SEIKANKYUBIN_API FStrokeColour StrokeColourOf(SKKBDriftCharge::EDriftColour Colour, float RainbowPhase, const USKKBShipTuning& Tuning);

	/** intake.ts random: a hash of three integers in [0, 1) that is the same on every machine. */
	SEIKANKYUBIN_API double Random(int32 SeedValue, int32 Index, int32 Stream);

	/** intake.ts direction: the angle of shard Id; it keeps at least 8 degrees from the last 12 shards where it can. */
	SEIKANKYUBIN_API double DirectionOf(int32 Id);

	/** intake.ts shardAt: shard Id at Age frames. */
	SEIKANKYUBIN_API FShard ShardAt(int32 Id, double Age);

	/**
	 * intake.ts shardsAt: the shards alive at ClockFrames. ReleasedFrames is the frames since the charge layer stopped, or
	 * negative while it runs: no shard is born after the stop, those under way finish.
	 */
	SEIKANKYUBIN_API TArray<FShard> ShardsAt(double ClockFrames, double ReleasedFrames);

	/** draw.ts drawShard: adds the two folded faces and their glow. Opacity is the opacity at the fold's centre. */
	SEIKANKYUBIN_API void AppendShard(FStrokeMesh& Mesh, const FShard& Shard, const FLinearColor& Colour, float Opacity,
		float Feather, float Glow, float Reach);

	/** The charge's shards at Shell, in the charge colour, with the tuning's opacity times the shell's gain. Nothing at gain 0. */
	SEIKANKYUBIN_API void AppendChargeShards(FStrokeMesh& Mesh, const SKKBDriftCharge::FShell& Shell, const FStrokeColour& Colour,
		float IntakeOpacity);

	/** draw.ts chips loop: the chips of an explosion at Pose, in the explosion's colour. PatternSeed is the event's. */
	SEIKANKYUBIN_API void AppendExplosionChips(FStrokeMesh& Mesh, const SKKBDriftCharge::FExplosionPose& Pose, float PatternSeed,
		const FStrokeColour& Colour);
}
