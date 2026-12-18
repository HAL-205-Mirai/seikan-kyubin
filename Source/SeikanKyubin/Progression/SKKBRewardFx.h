#pragma once

#include "CoreMinimal.h"

struct FSKKBRewardBurstSettings;
struct FSKKBRewardOrbSettings;
struct FSKKBRewardScreenSettings;
struct FSKKBRewardShipSettings;

/** The reward effect's geometry and timing, apart from the world, so specs can check them. Lengths in cm. */
namespace SKKBRewardFx
{
	struct FBurstSphere
	{
		FVector Centre = FVector::ZeroVector;
		float RadiusCm = 0.f;
		/** The burst's light and rim scale. */
		float LightScale = 1.f;
	};

	/**
	 * The planet itself; or, when the camera is so close that the planet would overfill the frame, a smaller sphere
	 * touching the planet's surface on the ship side, whose radius is MaxRadiusScreenShare of the screen height.
	 */
	SEIKANKYUBIN_API FBurstSphere MakeBurstSphere(const FVector& PlanetCentre, float PlanetRadiusCm, const FVector& ShipLocation,
		const FVector& CameraLocation, float VerticalFovRad, const FSKKBRewardBurstSettings& Settings);

	SEIKANKYUBIN_API float VerticalFovRad(float HorizontalFovDeg, float AspectRatio);

	/** True when any part of the sphere is inside the view's frustum (no far plane). */
	SEIKANKYUBIN_API bool IsSphereInView(const FVector& Centre, float RadiusCm, const FVector& ViewLocation,
		const FRotator& ViewRotation, float HorizontalFovDeg, float AspectRatio);

	/** The orb's start and first control point, fixed at launch; the end follows the ship. */
	struct FOrbPath
	{
		FVector Start = FVector::ZeroVector;
		FVector LaunchControl = FVector::ZeroVector;
		float DistanceCm = 0.f;
		float FlightS = 0.f;
	};

	SEIKANKYUBIN_API FOrbPath MakeOrbPath(const FVector& PlanetCentre, float PlanetRadiusCm, const FVector& ShipLocation,
		const FSKKBRewardOrbSettings& Settings);

	/**
	 * The orb at FlightAlpha (0 at launch, 1 on arrival): a cubic curve that rises off the planet and drops onto the ship
	 * from above and in front, eased in, so it never passes between the chase camera and the ship.
	 */
	SEIKANKYUBIN_API FVector OrbLocation(const FOrbPath& Path, float FlightAlpha, const FVector& ShipLocation,
		const FVector& ShipForward, const FSKKBRewardOrbSettings& Settings);

	/** The orb's size scale: 1, then down to ShrinkTo over the end of the flight, so it lands small. */
	SEIKANKYUBIN_API float OrbShrink(float FlightAlpha, const FSKKBRewardOrbSettings& Settings);

	/** WidthCm, clamped so that it covers MinPx to MaxPx on a view ViewportHeightPx high at DistanceCm. */
	SEIKANKYUBIN_API float WidthWithinPixels(float WidthCm, float MinPx, float MaxPx, float DistanceCm, float VerticalFovRad,
		float ViewportHeightPx);

	/** Custom Primitive Data indices that M_SKKBScoutSurface reads the glow from. */
	constexpr int32 HullRimDataIndex = 0;
	constexpr int32 HullFlashDataIndex = 1;

	/** The flash colour's red, green and blue (linear) sit in three consecutive indices from here; the rim has its own constant. */
	constexpr int32 HullFlashColourDataIndex = 2;

	/** The flash colour of a glow that names none: the gold M_SKKBScoutSurface's flash had before its colour became primitive data. */
	inline const FLinearColor HullFlashGold(1.f, 0.539f, 0.041f);

	struct FHullGlow
	{
		float Rim = 0.f;
		float Flash = 0.f;
		FLinearColor FlashColour = HullFlashGold;
	};

	/**
	 * What the hull shows for all sources at once: the largest Rim and the largest Flash, with the flash in the colour of the
	 * source with the strongest Flash (the first source wins a tie). With no flash the colour stays HullFlashGold.
	 */
	SEIKANKYUBIN_API FHullGlow MergeHullGlows(TConstArrayView<FHullGlow> Sources);

	/**
	 * The hull's glow SinceShotS after the shot. ArrivalS is unset until the orb arrives; bCue plays the answer to the
	 * shot that an off-screen planet gets.
	 */
	SEIKANKYUBIN_API FHullGlow HullGlowAt(float SinceShotS, TOptional<float> ArrivalS, bool bCue, const FSKKBRewardShipSettings& Settings);

	/** The model's height scale SincePopS after the pop: 1, up to PopScale, back to 1 with an overshoot. */
	SEIKANKYUBIN_API float PopStretchAt(float SincePopS, const FSKKBRewardShipSettings& Settings);

	/** From the shot to the end of the hull's part: the pop and its flash. */
	SEIKANKYUBIN_API float ShipEndS(float ArrivalS, const FSKKBRewardShipSettings& Settings);

	SEIKANKYUBIN_API float HelixEndS(float ArrivalS, const FSKKBRewardShipSettings& Settings);

	/** The screen space layer's values; radii are shares of the screen height. */
	struct FScreenFx
	{
		float Dim = 0.f;
		float WaveRadius = 0.f;
		float WaveAmount = 0.f;

		bool IsActive() const { return Dim > 0.f || WaveAmount > 0.f; }
	};

	SEIKANKYUBIN_API FScreenFx ScreenFxAt(float SincePopS, const FSKKBRewardScreenSettings& Settings);

	/** From the pop to the end of the screen space layer. */
	SEIKANKYUBIN_API float ScreenEndAfterPopS(const FSKKBRewardScreenSettings& Settings);
}
