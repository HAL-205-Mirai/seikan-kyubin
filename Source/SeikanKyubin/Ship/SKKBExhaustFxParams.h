#pragma once

#include "CoreMinimal.h"
#include "Ship/SKKBShipGlowComponent.h"

/**
 * The names and paths of the engine exhaust's meshes, materials and Niagara systems (issue #74).
 *
 * The exhaust component writes the scalar parameters these names stand for. The motes' two colours are user
 * parameters authored in the system; the only colour C++ writes is the nozzle's, mixed from its parent's Color and
 * BurnerColor, and the halo takes that same colour.
 */
namespace SKKBExhaustFxParams
{
	/** The material parameters the nozzle's glow instance exposes. */
	namespace Material
	{
		/** The scalar M_SKKBShipGlow and the nozzle's dynamic instance share; the exhaust writes the nozzle's brightness. */
		inline const FName Intensity = SKKBShipGlow::IntensityParam;

		/** The vector colour the glow component's materials expose. On the nozzle it is the cruise colour, mixed
		 *  toward BurnerColor by the nozzle's burner level. The halo's material exposes a Color too, which the
		 *  exhaust sets to the nozzle's. */
		inline const FName Color(TEXT("Color"));

		/** The nozzle's colour at full burner, a vector of M_SKKBShipGlow (default white). Only the thruster's
		 *  instance sets it; the material's graph never reads it, so the other glow slots look the same. */
		inline const FName BurnerColor(TEXT("BurnerColor"));
	}

	/** The mote system's user parameters. Lengths are cm, velocities cm/s. */
	namespace Motes
	{
		/** New particles a second (float). */
		inline const FName SpawnRate(TEXT("User.SpawnRate"));

		/** A particle's life in seconds (float). */
		inline const FName Lifetime(TEXT("User.Lifetime"));

		/** Every particle's velocity before the spread, world space (vector). */
		inline const FName BaseVelocity(TEXT("User.BaseVelocity"));

		/** The random scatter added to BaseVelocity, cm/s (float). */
		inline const FName Spread(TEXT("User.Spread"));

		/** A sprite's size in cm (float). */
		inline const FName SpriteSize(TEXT("User.SpriteSize"));

		/** How far the ship's burner level lights the particles, 0-1 (float); the system mixes the two colours with it. */
		inline const FName Burner(TEXT("User.Burner"));

		/** The colour at cruise (linear colour); authored in the system, never written by C++. */
		inline const FName CruiseColor(TEXT("User.CruiseColor"));

		/** The colour with the burner lit (linear colour); authored in the system, never written by C++. */
		inline const FName BurnerColor(TEXT("User.BurnerColor"));
	}

	/** The scalars the plume's material (M_SKKBExhaustPlume) exposes for C++: the beam and its outer glow both write
	 *  them. Its colours and shape values are set in its two instances, never by C++. */
	namespace Plume
	{
		/** The plume's brightness (float). */
		inline const FName Intensity(TEXT("Intensity"));

		/** How far the burner is lit, 0-1 (float); the material moves its cyan-to-violet breakpoint with it. */
		inline const FName Burner(TEXT("Burner"));
	}

	/** The heat haze system's user parameters: soft camera-facing distortion sprites. Lengths are cm, velocities cm/s. */
	namespace Haze
	{
		/** New sprites a second (float). */
		inline const FName SpawnRate(TEXT("User.SpawnRate"));

		/** A sprite's life in seconds (float). */
		inline const FName Lifetime(TEXT("User.Lifetime"));

		/** Every sprite's velocity before its small random drift, world space (vector). */
		inline const FName BaseVelocity(TEXT("User.BaseVelocity"));

		/** A sprite's size in cm at the end of its life; it is born at half that (float). */
		inline const FName SpriteSize(TEXT("User.SpriteSize"));

		/** How strongly the sprites bend what is behind them, 0-1 (float); 0 bends nothing. */
		inline const FName Strength(TEXT("User.Strength"));
	}

	/** The assets the exhaust component uses, as /Game object paths. */
	namespace Paths
	{
		/** The motes' Niagara system. */
		inline const TCHAR* const MotesSystem = TEXT("/Game/FX/Exhaust/NS_SKKBExhaustMotes.NS_SKKBExhaustMotes");

		/** The heat haze's Niagara system: soft distortion sprites drawn with M_SKKBExhaustHazeSprite. */
		inline const TCHAR* const HazeSystem = TEXT("/Game/FX/Exhaust/NS_SKKBExhaustHaze.NS_SKKBExhaustHaze");

		/** The nozzle halo's material: an additive, unlit, soft round glow for a camera-facing sprite. It exposes
		 *  the vector Color and the scalars Intensity and CoreSize; the exhaust writes Color and Intensity, as on
		 *  M_SKKBShipGlow. */
		inline const TCHAR* const NozzleHaloMaterial =
			TEXT("/Game/FX/Exhaust/M_SKKBExhaustNozzleHalo.M_SKKBExhaustNozzleHalo");

		/** The plume's mesh: 100 cm along +X from the open nozzle end to an apex at the tail, 100 cm across at the
		 *  nozzle, so a scale of (length m, width m, width m) sizes it in metres. */
		inline const TCHAR* const PlumeMesh = TEXT("/Game/FX/Exhaust/SM_SKKBExhaustPlume.SM_SKKBExhaustPlume");

		/** The beam's material instance: a soft white-cyan-violet beam (M_SKKBExhaustPlume). */
		inline const TCHAR* const PlumeMaterial = TEXT("/Game/FX/Exhaust/MI_SKKBExhaustPlume.MI_SKKBExhaustPlume");

		/** The outer glow's material instance: the same material, dimmer and softer at the edge, in cyan and violet. */
		inline const TCHAR* const PlumeGlowMaterial =
			TEXT("/Game/FX/Exhaust/MI_SKKBExhaustPlumeGlow.MI_SKKBExhaustPlumeGlow");
	}
}
