#pragma once

#include "CoreMinimal.h"

struct FSKKBExhaustColours;
class USKKBShipTuning;

/** The parameter names M_SKKBDriftBurst exposes; USKKBDriftBoostComponent writes them and the asset spec reads them. */
namespace SKKBDriftBurstParams
{
	inline const FName AgeFrames(TEXT("AgeFrames"));
	inline const FName Tier(TEXT("Tier"));
	inline const FName Level(TEXT("Level"));
	inline const FName Impact(TEXT("Impact"));
	inline const FName Accent(TEXT("Accent"));
	inline const FName Flash(TEXT("Flash"));
	inline const FName Alpha(TEXT("Alpha"));
	inline const FName RingAlpha(TEXT("RingAlpha"));
	inline const FName Tear(TEXT("Tear"));
	inline const FName Fragments(TEXT("Fragments"));
	inline const FName Erosion(TEXT("Erosion"));
	inline const FName RimNoise(TEXT("RimNoise"));
	inline const FName RimDepth(TEXT("RimDepth"));
	inline const FName RedRoot(TEXT("RedRoot"));
	inline const FName RainbowStart(TEXT("RainbowStart"));
	inline const FName WarpSaturation(TEXT("WarpSaturation"));
	inline const FName Body(TEXT("Body"));
	inline const FName Edge(TEXT("Edge"));
	inline const FName Red(TEXT("Red"));
}

/** The parameter names M_SKKBDriftWave exposes; USKKBDriftBoostComponent writes them and the asset spec reads them. */
namespace SKKBDriftWaveParams
{
	/** The ring's radius, cm at the nozzle. */
	inline const FName RadiusCm(TEXT("RadiusCm"));
	/** The push, px at a 1280x720 view; the shader scales it with the view height. */
	inline const FName PushPx(TEXT("PushPx"));
	/** The camera-facing quad's half size, cm. */
	inline const FName HalfExtentCm(TEXT("HalfExtentCm"));
}

/**
 * The drift boost's flame tint, ported from the exhaust prototype (model/boost.ts boostFlameAt, model/colour.ts
 * boostColoursAt). While the boost accelerates the ship, the flame and its glows carry the colour of the released
 * level. The nozzle burst (burst.ts) is the other half: a ring, tongues and flecks that play for a fixed time from the
 * event, whatever the tint does. Pure logic, no engine world: USKKBDriftBoostComponent keeps the event and feeds these
 * functions.
 */
namespace SKKBDriftBoost
{
	/** The prototype counts in 60 fps frames: seconds = frames / this. */
	inline constexpr double PrototypeFramesPerSecond = 60;

	/** The tint fades out when the boost stops accelerating, and back in when it accelerates again, s. */
	inline constexpr double FadeS = 0.1;

	/** Level 1 (blue) comes in over this many prototype frames. */
	inline constexpr double BlueEntryFrames = 3;

	/** The boost accelerates the ship only while the velocity is within this angle of the nose, deg. */
	inline constexpr float MaxLiveSlipDeg = 90.f;

	/** Where the red root ends and the rainbow starts, as a fraction of the flame length (level 3). */
	inline constexpr float RedRoot = 0.1f;
	inline constexpr float RainbowStart = 0.2f;

	inline constexpr int32 LowestLevel = 1;
	inline constexpr int32 HighestLevel = 3;

	/** One released drift boost whose tint is showing. */
	struct FRelease
	{
		/** The last completed drift level, 1..3. */
		int32 Level = 0;
		/** Game seconds since the first rendered frame. */
		double AgeS = 0.0;
		/** False until the first frame after the event has been advanced; that frame always has AgeS 0. */
		bool bFirstFrameShown = false;
		/** 0..1: 1 while the boost accelerates the ship, fading by FadeS otherwise. */
		float Activity = 0.f;
	};

	/** What the flame needs to draw one release: the weights, the age and the three colours. Level 0 = no tint. */
	struct FFlameTint
	{
		int32 Level = 0;
		float Weight = 0.f;
		float Highlight = 0.f;
		float RedRoot = 0.f;
		float RainbowStart = 0.f;
		/** The age in prototype frames: the rainbow's hue drifts with it. */
		float AgeFrames = 0.f;
		FLinearColor Body = FLinearColor::Black;
		FLinearColor Edge = FLinearColor::Black;
		FLinearColor Red = FLinearColor::Black;
	};

	/** The burst's triangle strips (createBurst): one ring, long and short tongues, and flecks; two vertices per step. */
	inline constexpr int32 BurstRingSteps = 128;
	inline constexpr int32 BurstTongueSteps = 26;
	inline constexpr int32 BurstFleckSteps = 10;
	inline constexpr int32 BurstLongTongueCount = 27;
	inline constexpr int32 BurstShortTongueCount = 13;
	inline constexpr int32 BurstFleckCount = 18;
	inline constexpr int32 BurstVertexCount = 2 * ((BurstRingSteps + 1)
		+ (BurstLongTongueCount + BurstShortTongueCount) * (BurstTongueSteps + 1) + BurstFleckCount * (BurstFleckSteps + 1));

	/** The wave ring's radius at its widest, prototype units at burst scale 1: 1.5 + 10 * the highest arc reach (1.14). */
	inline constexpr double MaxWaveRadiusUnits = 12.9;

	/** burstAt: what the nozzle burst's mesh and pixel shader need at one age. A burst that is over has bActive false. */
	struct FBurst
	{
		bool bActive = false;
		int32 Level = 0;
		/** 0 for level 1, 1 for level 2, 2 for level 3. */
		int32 Tier = 0;
		/** 1 on the first frame, 2 on frame 1 of level 3 (the faceted pose); 0 after. */
		int32 Impact = 0;
		double AgeFrames = 0.0;
		double Scale = 0.0;
		/** How far the camera is back from where it flies, m. 0 at level 1. */
		double Kick = 0.0;
		/** The ripple's push behind the nozzle, px at a 1280x720 view. 0 at level 1. */
		double Wave = 0.0;
		/** The ripple's ring radius around the nozzle exit, prototype units, already times Scale. */
		double WaveRadiusUnits = 0.0;
		double ArcReach = 0.0;
		double Spread = 0.0;
		double Curl = 0.0;
		double Ring = 0.0;
		double RingAlpha = 0.0;
		double Tear = 0.0;
		double Fragments = 0.0;
		double Accent = 0.0;
		double Flash = 0.0;
		double Alpha = 0.0;
		double Erosion = 0.0;
		double RimNoise = 0.0;
		double RimDepth = 0.0;
		double RedRoot = 0.0;
		double RainbowStart = 0.0;
		FLinearColor Body = FLinearColor::Black;
		FLinearColor Edge = FLinearColor::Black;
		FLinearColor Red = FLinearColor::Black;
	};

	/** A built burst mesh in UE cm relative to the nozzle exit: UV0 = (u, v), UV1 = (kind, phase), UV2 = (hue term, 0). */
	struct FBurstMeshData
	{
		TArray<FVector> Positions;
		TArray<FVector2D> UV0, UV1, UV2;
	};

	/** The release a drift boost event of Level starts: full activity, no fade-in. */
	SEIKANKYUBIN_API FRelease Begin(int32 Level);

	/** The warp rainbow is on: its mix is above 0, or the ship rides an expressway at the exhaust's warp speed or more. */
	SEIKANKYUBIN_API bool IsWarpActive(float WarpMix, bool bRiding, float SpeedMs, const USKKBShipTuning& Tuning);

	/**
	 * Advances Release by DeltaSeconds of game time. The first call after Begin keeps AgeS 0 and full activity. The boost
	 * is live while BoostRemaining > 0 and SlipDeg <= MaxLiveSlipDeg, which is when gameplay applies its acceleration.
	 * Returns false when the release is over: the warp is on, or the boost has ended and the fade-out has finished.
	 */
	SEIKANKYUBIN_API bool Advance(FRelease& Release, double DeltaSeconds, float BoostRemaining, float SlipDeg, bool bWarpActive);

	/** boostFlameAt: the weights and colours of Release at its age, with the colours from Tuning. */
	SEIKANKYUBIN_API FFlameTint FlameTintAt(const FRelease& Release, const USKKBShipTuning& Tuning);

	/**
	 * Advances a burst's own clock (a FRelease whose Activity is unused; the burst outlives the tint) by DeltaSeconds. The
	 * first call keeps AgeS 0, so the first rendered frame is always the impact pose. Returns false when the warp is on or
	 * the burst has played its peak and decay.
	 */
	SEIKANKYUBIN_API bool AdvanceBurst(FRelease& Burst, double DeltaSeconds, bool bWarpActive, const USKKBShipTuning& Tuning);

	/** burstAt: the burst at Burst's age, in prototype frames, with the camera kick and the ripple. The prototype's `muted` flag is not ported. */
	SEIKANKYUBIN_API FBurst BurstAt(const FRelease& Burst, const USKKBShipTuning& Tuning);

	/**
	 * The flame's central piece lean, as view.ts hands it to burst.update: the rolled lean at MotionTimeS plus the turn
	 * bend's lean. X is prototype x, Y is prototype y.
	 */
	SEIKANKYUBIN_API FVector2f CentralLean(const FVector2f& TurnBendDeg, double MotionTimeS);

	/**
	 * createBurst's vertex shader on the CPU: every vertex of the burst in UE cm relative to the nozzle exit, with the
	 * flame's axis map. Always BurstVertexCount vertices. Lean is the central piece's lean from CentralLean.
	 */
	SEIKANKYUBIN_API void BuildBurstMesh(const FBurst& Burst, const FVector2f& Lean, double UnitsToCm, FBurstMeshData& Out);

	/** The burst strips' triangles, built once. */
	SEIKANKYUBIN_API const TArray<int32>& GetBurstTriangles();

	/**
	 * boostColoursAt: moves the nozzle tint, root rim, light and thruster toward Body, the root core toward white and
	 * each sparkle toward Edge (level 3: toward a rainbow slot), then all of them toward white by Highlight.
	 * A tint of level 0 leaves Colours untouched.
	 */
	SEIKANKYUBIN_API void ApplyTint(FSKKBExhaustColours& Colours, const FFlameTint& Tint, float WarpSaturation);
}
