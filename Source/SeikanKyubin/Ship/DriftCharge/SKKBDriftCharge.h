#pragma once

#include "CoreMinimal.h"

class USKKBShipTuning;

/** The parameter names M_SKKBDriftShell exposes; USKKBDriftChargeComponent writes them and the asset spec reads them. */
namespace SKKBDriftShellParams
{
	/** The sphere's colour while it is not the rainbow, linear. */
	inline const FName Tint(TEXT("Tint"));
	/** -1: the airflow starts on the left of the picture, 1: on the right. */
	inline const FName Side(TEXT("Side"));
	/** Charge alpha times the explosion's reveal, 0..1. */
	inline const FName Gain(TEXT("Gain"));
	inline const FName RainbowPhase(TEXT("RainbowPhase"));
	inline const FName WarpSaturation(TEXT("WarpSaturation"));
	/** 1: the sphere is the rainbow. */
	inline const FName Rainbow(TEXT("Rainbow"));
	/** XYZW = gain, front, wave strength, streak strength. */
	inline const FName Air(TEXT("Air"));
	inline const FName AirTint(TEXT("AirTint"));
	inline const FName AirCap(TEXT("AirCap"));
	/** XYZ = angle, light, seed of one airflow band; light 0 is an unused band. */
	inline const FName Band0(TEXT("Band0"));
	inline const FName Band1(TEXT("Band1"));
	inline const FName Band2(TEXT("Band2"));
	/** 1: the sphere is an explosion's facets, not the charge. */
	inline const FName Burst(TEXT("Burst"));
	/** XYZW = kick, fracture, tier, pattern of the explosion. */
	inline const FName BurstShape(TEXT("BurstShape"));
	/** 1 on the explosion's first frame: the hard-cut look. */
	inline const FName Cut(TEXT("Cut"));
}

/**
 * The drift charge's rules, ported from the drift shell prototype (src/effects/drift-shell: state.ts, params.ts and the
 * burst part of draw.ts) with the user's rules on top. While the ship drifts and thrusts, a coloured sphere with a
 * windward airflow surrounds it; a level up and a release burst the sphere into facets (ExplosionAt gives the burst's
 * pose, the facets themselves are drawn by the shader). Pure logic, no engine world: USKKBDriftChargeComponent keeps the
 * state and feeds Advance.
 */
namespace SKKBDriftCharge
{
	/** The prototype counts in 60 fps frames: seconds = frames / this. */
	inline constexpr double PrototypeFramesPerSecond = 60;

	/** The charge layer rises to full and falls to nothing in this time, s. */
	inline constexpr double FadeS = 0.1;

	inline constexpr int32 LowestLevel = 1;
	inline constexpr int32 HighestLevel = 3;

	/** The ship has to move sideways at least this fast to change the windward side, m/s. */
	inline constexpr float MinSideSpeedMs = 2.f;

	/** A visible sphere takes this long to carry its light and airflow from one side to the other, s. */
	inline constexpr double SideSwitchS = 0.15;

	/** The rainbow's hue goes round once in this many prototype frames. */
	inline constexpr double RainbowPeriodFrames = 88;

	/** An explosion is gone at this frame (0.1333 s). */
	inline constexpr double ExplosionEndFrames = 8;

	/** The explosion swells for this many frames, then breaks apart until ExplosionEndFrames: params.ts impact.rebound. */
	inline constexpr double ExplosionReboundFrames = 3;

	/** The explosion's light before the tuning's strength: Power = strength * (Base + PerLevel * Level). */
	inline constexpr float ExplosionPowerBase = 0.52f;
	inline constexpr float ExplosionPowerPerLevel = 0.16f;

	/** The explosion sphere's radius, x the charge sphere's: it starts at RestScale, swells to Peak and settles a little wider. */
	inline constexpr float ExplosionRestScale = 0.92f;
	inline constexpr float ExplosionPeakBase = 1.25f;
	inline constexpr float ExplosionPeakPerLevel = 0.2f;
	inline constexpr float ExplosionSettleGrowth = 0.19f;

	/** Chips that fly out once the sphere fractures: Base + PerLevel * Level; SKKBDriftShards draws them. */
	inline constexpr int32 ExplosionChipsBase = 1;
	inline constexpr int32 ExplosionChipsPerLevel = 2;

	/** During a level up the charge layer is hidden before this frame and comes back by ExplosionEndFrames. */
	inline constexpr double RevealStartFrames = 4;

	/** The seed of an explosion's facet pattern: params.ts impact.seed. */
	inline constexpr int32 PatternBaseSeed = 157;

	/** The airflow's numbers, params.ts airflow. */
	inline constexpr double AirIntervalFrames = 12;
	inline constexpr double AirLifetimeFrames = 18;
	inline constexpr double AirTraverse = 0.40;
	inline constexpr float AirFront = 0.52f;
	inline constexpr float AirWave = 0.44f;
	inline constexpr float AirStreaks = 0.15f;
	inline constexpr float AirTint = 0.50f;
	inline constexpr int32 AirSeed = 281;

	/** At most this many airflow bands overlap at the shortest interval and the longest lifetime. */
	inline constexpr int32 MaxAirBands = 3;

	/** The shared bounds cover the sphere, an explosion at its peak (2.04) with its chips, and the shards' reach, x the sphere's radius. */
	inline constexpr float BoundsRadiusPerShellRadius = 2.5f;

	/** The hull flash pulses at most this often, s: the tuning's period is raised to it. */
	inline constexpr float MinHullFlashPeriodS = 0.05f;

	/** The sphere's mesh: segments around and rings from pole to pole. */
	inline constexpr int32 SphereSegments = 64;
	inline constexpr int32 SphereRings = 48;

	/** The colours the sphere and an explosion can have. */
	enum class EDriftColour : int32
	{
		Blue = 0,
		Yellow = 1,
		Red = 2,
		Rainbow = 3,
	};

	/**
	 * One burst of the sphere. Level is the level the burst completes: 1..3. A level up has bRelease false and a release
	 * (OnDriftBoost) has bRelease true.
	 */
	struct FExplosion
	{
		int32 Level = 0;
		/** Game seconds since the first rendered frame. */
		double AgeS = 0.0;
		bool bRelease = false;
		/** The charge clock when the event came, s: a rainbow explosion carries on from it. */
		double ClockAtStartS = 0.0;
		/** Seeds the facet pattern: (PatternBaseSeed + whole clock frames + Level * 137) mod 997. */
		float PatternSeed = 0.f;
	};

	/** What gameplay says in one frame. */
	struct FInput
	{
		/** Telemetry DriftCharge, 0..1. */
		float DriftCharge = 0.f;
		bool bDrifting = false;
		float Throttle = 0.f;
		/** The level OnDriftBoost gave this frame, 1..3; 0 when there was no event. */
		int32 ReleaseLevel = 0;
	};

	/** What the charge layer and the explosion keep from frame to frame. */
	struct FState
	{
		/** The charge layer's alpha, 0..1. */
		float Alpha = 0.f;
		/** The charge clock, s: runs while Alpha is above 0 and is 0 otherwise. */
		double ClockS = 0.0;
		/** The level of the last frame, so a rise can be told; only valid when bHasPreviousLevel. */
		int32 PreviousLevel = 0;
		bool bHasPreviousLevel = false;
		/** The level whose colour the charge layer shows: the last level seen while the layer was active. */
		int32 ColourLevel = 0;
		/** The charge clock when the layer stopped, s; unset while it is active. No airflow band starts after it. */
		TOptional<double> StoppedAtClockS;
		/** Made by Advance with age 0, so the first rendered frame of an explosion always shows frame 0. */
		TOptional<FExplosion> Explosion;
	};

	/** One airflow band: the polar angle of its crest from the windward axis, its light and its seed. */
	struct FAirBand
	{
		float Angle = 0.f;
		float Light = 0.f;
		float Seed = 0.f;
	};

	/** airAt: the airflow's front and bands. Gain 0 means no airflow. */
	struct FAir
	{
		float Gain = 0.f;
		float Front = 0.f;
		int32 BandCount = 0;
		FAirBand Bands[MaxAirBands];
	};

	/** The explosion at one age: how bright and how broken its facets are, how big the sphere is, how many chips fly out. */
	struct FExplosionPose
	{
		/** The facets' light: strength x level, falling to 0 at the end. */
		float Kick = 0.f;
		/** 0 until frame 3, then rising to 1 as the facets break apart. */
		float Fracture = 0.f;
		/** 0 at the start, 1 once the rebound is over. */
		float Expansion = 0.f;
		/** The sphere's radius, x the charge sphere's. */
		float Scale = ExplosionRestScale;
		/** True on the first rendered frame (frame 0). */
		bool bCut = false;
		int32 Chips = 0;
		/** frac((clock at the event + age) / RainbowPeriodFrames): a rainbow explosion carries on from the charge's clock. */
		float RainbowPhase = 0.f;
	};

	/** What the sphere shader needs for one frame, from the state alone. */
	struct FShell
	{
		/** The charge layer's alpha before the explosion's reveal: above 0 while the layer shows, also while a level up hides it. */
		float Alpha = 0.f;
		/** Charge alpha times the explosion's reveal. The sphere is hidden at 0. */
		float Gain = 0.f;
		EDriftColour Colour = EDriftColour::Blue;
		double ClockFrames = 0.0;
		/** frac(ClockFrames / RainbowPeriodFrames) */
		float RainbowPhase = 0.f;
		/** Frames since the layer stopped, or negative while it runs. */
		double ReleasedFrames = -1.0;
		FAir Air;
	};

	/** What the hull shows in one rendered frame: a pulse in the colour of the level being charged. */
	struct FHullFlash
	{
		/** The pulse's light: 0 between pulses. */
		float Strength = 0.f;
		EDriftColour Colour = EDriftColour::Blue;
		/** frac(clock / RainbowPeriodFrames), for the rainbow. */
		float RainbowPhase = 0.f;
		/** The flash period of this frame's charge clock; unset while the layer is off. The next frame passes it back as LastPeriod. */
		TOptional<int32> Period;
	};

	/** The sphere's vertices: a unit sphere in the camera's frame (X forward, Y right, Z up), and the normal as the shader reads it. */
	struct FSphereMeshData
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		/** UV0 = (x, y) of the normal in the prototype's view space (x right, y up, z to the viewer), UV1 = (z, 0). */
		TArray<FVector2D> UV0;
		TArray<FVector2D> UV1;
		TArray<int32> Triangles;
	};

	/** The HUD's level rule: floor(DriftCharge * 3 + 1e-4), 0..3. */
	SEIKANKYUBIN_API int32 LevelOf(float DriftCharge);

	/** The charge layer is active while the ship drifts and thrusts. */
	SEIKANKYUBIN_API bool IsActive(bool bDrifting, float Throttle);

	/** The colour of the level being charged: 0 blue, 1 yellow, 2 red, 3 rainbow. */
	SEIKANKYUBIN_API EDriftColour ChargeColourOf(int32 Level);

	/** The colour of an explosion: a release of level 3 is the rainbow, otherwise blue, yellow, red by Level 1..3. */
	SEIKANKYUBIN_API EDriftColour ExplosionColourOf(const FExplosion& Explosion);

	/** The tuning's colour of Colour; white for the rainbow, which the shader makes itself. */
	SEIKANKYUBIN_API FLinearColor TintOf(EDriftColour Colour, const USKKBShipTuning& Tuning);

	/**
	 * Advances State by DeltaSeconds of game time with one frame of Input. The order of the checks decides, not the order
	 * gameplay raised them in: a release wins over a level up, a level that drops is never an event, and a level that
	 * rises while the layer is not active (or on the first frame after a reset) is never an event either.
	 */
	SEIKANKYUBIN_API void Advance(FState& State, const FInput& Input, double DeltaSeconds);

	/** 0 while a level up hides the charge layer (explosion frames 0 to 3), rising to 1 by frame 8; 1 otherwise and on a release. */
	SEIKANKYUBIN_API float RevealOf(const TOptional<FExplosion>& Explosion);

	/** airAt with the prototype's numbers. ReleasedFrames is the frames since the layer stopped, or negative while it runs. */
	SEIKANKYUBIN_API FAir AirAt(double ClockFrames, double ReleasedFrames, float Gain);

	/**
	 * How fast the ship slides sideways off its nose, as the picture shows it, m/s: + = to the right. The nose decides the
	 * slide, because the chase camera turns later than the ship; CameraRight only says which way that is on screen.
	 */
	SEIKANKYUBIN_API float LateralSpeedInView(const FVector& VelocityCmS, const FVector& Nose, const FVector& CameraRight);

	/** The windward side: the sign of LateralSpeedInView, kept while it is below MinSideSpeedMs. */
	SEIKANKYUBIN_API int32 SideAfter(int32 PreviousSide, float LateralSpeedMs);

	/** The side the sphere shows, -1..1: it moves to Side over SideSwitchS while the sphere is visible, and is there at once otherwise. */
	SEIKANKYUBIN_API float ShownSideAfter(float ShownSide, int32 Side, bool bVisible, double DeltaSeconds);

	/**
	 * A state frozen for captures: the layer fully on at Level (colour of Level) with the charge clock at ClockFrames, or
	 * with an explosion at ExplosionFrame when ExplosionLevel is 1..3. A release hides the layer, as in play.
	 */
	SEIKANKYUBIN_API FState HeldState(int32 Level, double ClockFrames, int32 ExplosionLevel, double ExplosionFrame, bool bRelease);

	/** chargeAt's impact part: Explosion at its age, with the tuning's strength. */
	SEIKANKYUBIN_API FExplosionPose ExplosionAt(const FExplosion& Explosion, const USKKBShipTuning& Tuning);

	/** The sphere at State. */
	SEIKANKYUBIN_API FShell ShellAt(const FState& State);

	/** The index of the flash period the charge clock is in: floor(clock / PeriodS), with PeriodS raised to MinHullFlashPeriodS. */
	SEIKANKYUBIN_API int32 FlashPeriodOf(double ClockFrames, float PeriodS);

	/**
	 * The hull flash of one rendered frame. It pulses for that frame only, on the first frame of each flash period (the first
	 * frame of a layer included): the frame whose period differs from LastPeriod, the Period of the last frame. Strength is the
	 * tuning's strength times the sphere's Gain, so a level up hides it with the sphere. It is 0 while the layer is off, fading
	 * out or released; Period is unset then, and the next run starts with a pulse.
	 */
	SEIKANKYUBIN_API FHullFlash HullFlashAt(const FShell& Shell, const TOptional<int32>& LastPeriod, const USKKBShipTuning& Tuning);

	/** The sphere's mesh, built once. */
	SEIKANKYUBIN_API const FSphereMeshData& GetSphereMesh();
}
