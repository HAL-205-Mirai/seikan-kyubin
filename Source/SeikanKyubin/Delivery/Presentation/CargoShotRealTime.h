#pragma once

#include "CoreMinimal.h"

/**
 * Real-time helpers shared by the gate shot effects: the player view, the custom dilation that keeps an effect in real
 * seconds under slow motion, the lens scale at 1280 px, the planet fade by its pixel radius and the launch hull rim.
 */
namespace SKKBShotRealTime
{
	/** The first player's view this frame; bValid is false without a player camera. HorizontalFovDeg is the camera's horizontal FOV. */
	struct FPlayerView
	{
		bool bValid = false;
		FVector LocationCm = FVector::ZeroVector;
		FQuat Rotation = FQuat::Identity;
		float HorizontalFovDeg = 0.f;
	};

	SEIKANKYUBIN_API FPlayerView PlayerView(const UWorld& World);

	/**
	 * The custom time dilation that turns this frame's dilated delta back into real seconds. Read from the frame's own two
	 * deltas: the world's dilation setting is already the next frame's while the dilation ramps in or out. 1 when either
	 * is not positive.
	 */
	SEIKANKYUBIN_API float RealTimeDilation(const UWorld& World);

	/** cm per pixel per cm of distance: 2 * tan(radians(HorizontalFovDeg) / 2) / 1280; 0 without a view. */
	SEIKANKYUBIN_API float PixelScale(const FPlayerView& View);

	/** saturate((planet radius in px - 1) / 3): 0 at 1 px or less, 1 at 4 px or more; 0 without a view. */
	SEIKANKYUBIN_API float PlanetFade(float BodyRadiusCm, const FVector& CentreCm, const FPlayerView& View);

	/** Rim at an age since the crossing: Level at 0, then Level * (1 - AgeS / 0.20)^2; 0 from 0.20 s on. */
	SEIKANKYUBIN_API float LaunchRimAt(float Level, double AgeS);
}
