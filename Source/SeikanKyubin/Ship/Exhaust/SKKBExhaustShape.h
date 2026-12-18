#pragma once

#include "CoreMinimal.h"

class USKKBShipTuning;

/** The prototype's fixed counts, declared before the structs that hold the arrays. */
namespace SKKBExhaustShape
{
	inline constexpr int32 PieceCount = 13, SparkleCount = 5;
}

/**
 * The prototype's Mulberry32 PRNG (common.js:8-16), keyed by the reroll step and a salt: every step of the same
 * build draws the same numbers. The seed is built in double (JS number) arithmetic and only then wrapped to
 * uint32, so a step whose product exceeds 2^53 rounds exactly as JavaScript's own double does.
 */
class SEIKANKYUBIN_API FSKKBExhaustRng
{
public:
	FSKKBExhaustRng(uint32 Step, uint32 Salt);

	/** The next draw in [0, 1). */
	double Next();

private:
	uint32 State = 0;
};

/** A tongue's travelling span along its length (Start, End as fractions of the piece) and its opacity over its life. */
struct FSKKBExhaustPacket
{
	double Start = 0, End = 0, Fade = 0;
};

/** One flame piece as rollStep() draws it (candidateH.js:722-794): the shared 13-slot piece list. */
struct FSKKBExhaustRolledPiece
{
	bool bCentral = false;
	int32 Tier = 0;
	double PhiCenter = 0, HalfArc = 0, LenJitter = 0, FlareJitter = 0, ThickMult = 0, ArchDepth = 0, LeanX = 0, LeanY = 0;
	FVector3d SpikeA = FVector3d::ZeroVector, SpikeB = FVector3d::ZeroVector;
	double Seed = 0;
	/** Set only by LifecycleRoll; Roll leaves it unset. */
	TOptional<FSKKBExhaustPacket> Packet;
	/** The tip's flow phase and amount, set only by LifecycleRoll. */
	double FlowPhase = 0, FlowAmount = 0;
};

/** One burner sparkle as rollStep() draws it (candidateH.js:797-809). */
struct FSKKBExhaustRolledSparkle
{
	bool bActive = false;
	double X = 0, Y = 0, Z = 0, Size = 0, Alpha = 0;
};

/** One 30 Hz reroll: 13 pieces and 5 sparkles. */
struct FSKKBExhaustRoll
{
	FSKKBExhaustRolledPiece Pieces[SKKBExhaustShape::PieceCount];
	FSKKBExhaustRolledSparkle Sparkles[SKKBExhaustShape::SparkleCount];
};

/**
 * One piece's uniforms for a frame (the prototype's material uniforms), in prototype units. AnchorDz is the mesh's
 * offset along the exhaust axis from the nozzle exit; BuildPiece bakes it into the vertices.
 */
struct FSKKBExhaustPiece
{
	bool bVisible = false;
	int32 RenderOrder = 0;
	float AnchorDz = 0.f;
	float IsCentral = 0.f, PhiCenter = 0.f, HalfArc = 0.f, RootRadius = 0.f, RootThick = 0.f, MinTipThick = 0.f;
	float Length = 0.f, FlareSlope = 0.f, ArchDepth = 0.f;
	FVector2f Lean = FVector2f::ZeroVector;
	FVector3f SpikeA = FVector3f::ZeroVector, SpikeB = FVector3f::ZeroVector;
	float Seed = 0.f, SkirtIndex = 0.f, TeethAmp = 0.f, PieceFade = 0.f, Intensity = 0.f;
	/** The tongue's travelling span; unset for a piece that is not a moving tongue. */
	TOptional<FSKKBExhaustPacket> Packet;
	/** The flow wave's phase and strength; a zero FlowAmount means no flow. */
	float FlowPhase = 0.f, FlowAmount = 0.f;
};

/**
 * Everything the materials need for one frame: the 13 pieces, the recessed root glow and the 5 burner sparkles.
 * Positions are prototype units (P) relative to the nozzle exit.
 */
struct FSKKBExhaustFrame
{
	FSKKBExhaustPiece Pieces[SKKBExhaustShape::PieceCount];
	bool bRootGlowVisible = false;
	float RootGlowWidth = 0.f, RootGlowDepth = 0.f, RootGlowPower = 0.f, RootGlowDz = 0.f;
	float SparkleFade = 0.f;
	bool bSparkleVisible[SKKBExhaustShape::SparkleCount] = {};
	float SparkleAlpha[SKKBExhaustShape::SparkleCount] = {}, SparkleSizeP[SKKBExhaustShape::SparkleCount] = {};
	FVector3f SparkleOffsetP[SKKBExhaustShape::SparkleCount] = { FVector3f::ZeroVector, FVector3f::ZeroVector,
		FVector3f::ZeroVector, FVector3f::ZeroVector, FVector3f::ZeroVector };   // FVector3f's default constructor does not zero
};

/**
 * A built mesh, UE cm relative to the nozzle exit. UV0 = (u, s), UV1 = (alpha, thickness), UV2 = (spike, flow
 * displacement), UV3 = (the drift boost's position hue term, 0); for the root glow UV0 = (local z, 0) and UV3 is empty.
 * UV3 holds one number because a procedural mesh channel has two components and the rainbow needs only the weighted sum.
 */
struct FSKKBExhaustMeshData
{
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0, UV1, UV2, UV3;
};

/**
 * The port of the prototype's Candidate H shape (candidateH.js): the per-step roll, the per-frame power scaling,
 * the vertex shader's surface evaluated on the CPU (with its finite-difference normals), the piece and root-glow
 * meshes, and the sparkle size bound. Numbers are prototype units ("P", raw GLB metres) unless they say UE cm.
 */
namespace SKKBExhaustShape
{
	inline constexpr int32 SegU = 14, SegAlpha = 44;
	inline constexpr uint32 RollSalt = 1777;

	/** rollStep() for one step: the same 13 pieces and 5 sparkles the prototype draws at that step. */
	SEIKANKYUBIN_API FSKKBExhaustRoll Roll(uint32 Step);

	/**
	 * The M7 v1 Refined motion as a pure function of time (motion.ts lifecycle): every tongue is born, travels, forks
	 * and fades over 13 frames at 60 Hz. The same time always gives the same roll; the sparkles are step 0's.
	 */
	SEIKANKYUBIN_API FSKKBExhaustRoll LifecycleRoll(double MotionTimeS);

	/** The prototype's update() shape uniforms for the given levels (0..1, not ramped here) and tuning. */
	SEIKANKYUBIN_API FSKKBExhaustFrame Scale(const FSKKBExhaustRoll& Rolled, float Throttle, float Burner,
		const USKKBShipTuning& Tuning);

	/**
	 * Narrows the flame in normal flight: every piece that is not central has its FlareSlope multiplied by
	 * lerp(1, ExhaustNormalFlareMult, (1 - Burner) * (1 - WarpMix)), so the narrowing is gone at full burner or warp.
	 * Scale does not apply it: the shape goldens test Scale as the prototype's export has it.
	 */
	SEIKANKYUBIN_API void FocusFlare(FSKKBExhaustFrame& Frame, float Burner, float WarpMix, const USKKBShipTuning& Tuning);

	/** Adds turn lean to the pieces and moves the sparkles. A zero bend leaves the frame untouched. */
	SEIKANKYUBIN_API void ApplyTurnBend(FSKKBExhaustFrame& Frame, const FVector2f& BendDeg);

	/**
	 * Piece-local P, the vertex shader's evalSurface; Alpha as the shader passes it (radians). OutDisplacement is
	 * the flow wave's push, 0 for a piece without flow.
	 */
	SEIKANKYUBIN_API FVector3d EvalSurface(const FSKKBExhaustPiece& Piece, double U, double Alpha,
		double& OutThickness, double& OutSpike, double& OutDisplacement);

	/** P (prototype axes) -> UE cm: (z, -x, y) * UnitsToCm. Also used for normals with UnitsToCm 1. */
	SEIKANKYUBIN_API FVector ToUe(const FVector3d& P, double UnitsToCm);

	/** The drift boost's rainbow hue term of a point relative to the nozzle exit, in P: dot(P, (0.10, 0.04, 0.095)). */
	inline double BoostPositionHue(const FVector3d& PositionP)
	{
		return 0.10 * PositionP.X + 0.04 * PositionP.Y + 0.095 * PositionP.Z;
	}

	/** 15 x 45 vertices relative to the nozzle exit (AnchorDz included), UE cm. */
	SEIKANKYUBIN_API void BuildPiece(const FSKKBExhaustPiece& Piece, float UnitsToCm, FSKKBExhaustMeshData& Out);

	/** The prototype's (a, b, c, b, d, c) index order over the 15 x 45 grid. */
	SEIKANKYUBIN_API const TArray<int32>& GetPieceTriangles();

	/**
	 * THREE.SphereGeometry(0.5, 24, 16) scaled (Width, Width, Depth) in P, placed RootGlowDz from the exit, with
	 * inverse-transpose normals; UE cm. UV0.x = the unscaled local z (P). A hidden frame (Scale leaves Width and
	 * Depth at 0) still builds finite data: when either size is not positive the normals fall back to the unit
	 * sphere's own normals instead of the undefined inverse transpose.
	 */
	SEIKANKYUBIN_API void BuildRootGlow(const FSKKBExhaustFrame& Frame, float UnitsToCm, FSKKBExhaustMeshData& Out);

	/** SphereGeometry's own triangle order for the root glow's 425 vertices. */
	SEIKANKYUBIN_API const TArray<int32>& GetRootGlowTriangles();

	/** The largest SparkleSizeP that Roll and Scale can give (from rollStep's ranges), for a fixed billboard size. */
	SEIKANKYUBIN_API float MaxSparkleSizeP(const USKKBShipTuning& Tuning);
}
