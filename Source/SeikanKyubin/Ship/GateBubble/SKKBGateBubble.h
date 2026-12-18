#pragma once

#include "CoreMinimal.h"

/**
 * The ship bubble of the gate shot, ported from the gate-shot prototype (src/effects/gate-shot/model.ts: bubbleTiming and
 * bubble(), preset ship-bubble). A refractive shell forms around the ship after the launch flash, holds while the slow
 * motion runs, and pops once when it ends. Pure logic, no engine world: ages are real seconds from the gate crossing.
 * The ribbon and hot spot layouts only turn with DriftRad; the fragments, glints and pop sparkles are computed by the
 * shader and Niagara from Form and the age.
 */
namespace SKKBGateBubble
{
	/** The prototype counts in 60 fps frames: seconds = frames / this. */
	inline constexpr double PrototypeFramesPerSecond = 60;

	/** Seconds from the gate crossing. The pop start is the end of the launch slow motion. */
	struct FTimes
	{
		double FormStartS = 0.0;
		double FormedS = 0.0;
		double PopStartS = 0.0;
		double EndS = 0.0;
	};

	/** What the bubble draws at one moment. Sizes are shares of the full radius; levels are shares of the look's level. */
	struct FState
	{
		bool bActive = false;
		/** 0 at the form start, 1 from the formed frame. */
		double Form = 0.0;
		double Erosion = 0.0;
		/** 1 at the formed frame, GrowScale at the pop. */
		double RadiusShare = 0.0;
		/** Level times the pop flare. */
		double BuildGain = 0.0;
		/** Shell times the pop flare. */
		double FilmGain = 0.0;
		/** The film level without the flare: the dark edge and the lens use it. */
		double Shell = 0.0;
		/** In radii. */
		double RingRadius = 0.0;
		double RingLevel = 0.0;
		/** Radians the ribbons, hot spots and ring lobes have turned since the form start. */
		double DriftRad = 0.0;
		/** 0 to 1. */
		double Hue = 0.0;
	};

	/** The bubble's life for a pop start (the end of the slow motion), all from the crossing. */
	SEIKANKYUBIN_API FTimes TimesFor(double PopStartS);

	/**
	 * The bubble AgeS seconds after the crossing. GrowScale is the radius share at the end of the slow motion (the look's
	 * SlowGrow). It is inactive before the form start and from EndS on; the flare holds for one prototype frame from the pop start.
	 */
	SEIKANKYUBIN_API FState StateAt(double AgeS, double PopStartS, double GrowScale);

	/**
	 * The age a live bubble draws this frame: AgeS, except on the first drawn frame at or after the pop start, where it is
	 * exactly PopStartS. The flare lasts one prototype frame, so a real-time step over the pop start would otherwise skip it.
	 * PreviousAgeS is the age the previous drawn frame used.
	 */
	SEIKANKYUBIN_API double DrawnAgeS(double AgeS, double PreviousAgeS, double PopStartS);
}
