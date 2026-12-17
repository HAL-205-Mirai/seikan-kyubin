#include "Progression/SKKBRewardFx.h"

#include "Progression/SKKBRewardFxSettings.h"

namespace SKKBRewardFx
{
	namespace
	{
		/** The prototype's envelopes reach their peak one 60 fps frame after they start. */
		constexpr float PeakAfterS = 1.f / 60.f;

		float EaseOutQuad(const float Alpha) { return 1.f - (1.f - Alpha) * (1.f - Alpha); }
		float EaseOutCubic(const float Alpha) { return 1.f - FMath::Pow(1.f - Alpha, 3.f); }

		float EaseOutBack(const float Alpha)
		{
			constexpr float C1 = 1.70158f;
			constexpr float C3 = C1 + 1.f;
			return 1.f + C3 * FMath::Pow(Alpha - 1.f, 3.f) + C1 * FMath::Pow(Alpha - 1.f, 2.f);
		}

		/** 0 outside [Start, End]; a linear rise to 1 at Peak, then a fall that drops fast first. */
		float Envelope(const float Time, const float Start, const float Peak, const float End)
		{
			if (Time < Start || Time > End)
			{
				return 0.f;
			}
			return Time < Peak ? (Time - Start) / (Peak - Start) : 1.f - EaseOutQuad((Time - Peak) / (End - Peak));
		}

		/** Each landed mote ticks the rim and the tick fades over MoteRimFadeS; the ticks add up while motes land close together. */
		float CollectionCharge(const float Time, const float ArrivalS, const FSKKBRewardShipSettings& Settings)
		{
			float Charge = 0.f;
			for (int32 Mote = 0; Mote < Settings.MoteCount; ++Mote)
			{
				const float LandedS = ArrivalS + Settings.PullStartS + Mote * Settings.MoteStaggerS + Settings.MotePullS;
				const float SinceLandedS = Time - LandedS;
				if (SinceLandedS >= 0.f && SinceLandedS <= Settings.MoteRimFadeS)
				{
					Charge += Settings.MoteRim * (1.f - SinceLandedS / Settings.MoteRimFadeS);
				}
			}
			return FMath::Min(Charge, Settings.MaxCharge);
		}
	}

	FBurstSphere MakeBurstSphere(const FVector& PlanetCentre, const float PlanetRadiusCm, const FVector& ShipLocation,
		const FVector& CameraLocation, const float VerticalFovRad, const FSKKBRewardBurstSettings& Settings)
	{
		// A sphere of radius r at distance d spans about r / (d * tan(fov / 2)) of half the screen height.
		const float ScreenShareFactor = 2.f * Settings.MaxRadiusScreenShare * FMath::Tan(VerticalFovRad * 0.5f);
		const float SurfaceDistanceCm = FMath::Max(10.f, static_cast<float>(FVector::Dist(CameraLocation, PlanetCentre)) - PlanetRadiusCm);
		const float RadiusCm = FMath::Min(PlanetRadiusCm, ScreenShareFactor * SurfaceDistanceCm / (1.f - ScreenShareFactor));
		const FVector ToShip = (ShipLocation - PlanetCentre).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		return {
			PlanetCentre + ToShip * (PlanetRadiusCm - RadiusCm),
			RadiusCm,
			FMath::Max(Settings.MinLightScale, RadiusCm / PlanetRadiusCm)
		};
	}

	float OrbShrink(const float FlightAlpha, const FSKKBRewardOrbSettings& Settings)
	{
		return FMath::Lerp(1.f, Settings.ShrinkTo, FMath::GetRangePct(Settings.ShrinkFrom, 1.f, FMath::Clamp(FlightAlpha, Settings.ShrinkFrom, 1.f)));
	}

	float WidthWithinPixels(const float WidthCm, const float MinPx, const float MaxPx, const float DistanceCm,
		const float VerticalFovRad, const float ViewportHeightPx)
	{
		const float CmPerPx = DistanceCm * 2.f * FMath::Tan(VerticalFovRad * 0.5f) / FMath::Max(1.f, ViewportHeightPx);
		return FMath::Clamp(WidthCm, MinPx * CmPerPx, MaxPx * CmPerPx);
	}

	float VerticalFovRad(const float HorizontalFovDeg, const float AspectRatio)
	{
		return 2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HorizontalFovDeg) * 0.5f) / AspectRatio);
	}

	bool IsSphereInView(const FVector& Centre, const float RadiusCm, const FVector& ViewLocation, const FRotator& ViewRotation,
		const float HorizontalFovDeg, const float AspectRatio)
	{
		// View space: X forward, Y right, Z up. Each side plane passes through the eye; the sphere is out when it lies
		// wholly beyond one of them.
		const FVector Local = ViewRotation.UnrotateVector(Centre - ViewLocation);
		const float HalfWidthRad = FMath::DegreesToRadians(HorizontalFovDeg) * 0.5f;
		const float HalfHeightRad = VerticalFovRad(HorizontalFovDeg, AspectRatio) * 0.5f;
		const auto OutsideSide = [&Local, RadiusCm](const double Across, const float HalfAngleRad)
		{
			return -Local.X * FMath::Sin(HalfAngleRad) + FMath::Abs(Across) * FMath::Cos(HalfAngleRad) > RadiusCm;
		};
		return Local.X > -RadiusCm && !OutsideSide(Local.Y, HalfWidthRad) && !OutsideSide(Local.Z, HalfHeightRad);
	}

	FOrbPath MakeOrbPath(const FVector& PlanetCentre, const float PlanetRadiusCm, const FVector& ShipLocation,
		const FSKKBRewardOrbSettings& Settings)
	{
		const FVector LaunchDirection = (ShipLocation - PlanetCentre).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		FOrbPath Path;
		Path.Start = PlanetCentre + LaunchDirection * PlanetRadiusCm * Settings.StartRadiusScale;
		Path.DistanceCm = FVector::Dist(Path.Start, ShipLocation);
		Path.FlightS = FMath::Clamp(Path.DistanceCm / Settings.SpeedCmS, Settings.MinFlightS, Settings.MaxFlightS);
		Path.LaunchControl = Path.Start + LaunchDirection * FMath::Min(Path.DistanceCm * Settings.LaunchLength, Settings.MaxArcCm)
			+ FVector::UpVector * FMath::Min(Path.DistanceCm * Settings.LaunchLift, Settings.MaxArcCm);
		return Path;
	}

	FVector OrbLocation(const FOrbPath& Path, const float FlightAlpha, const FVector& ShipLocation, const FVector& ShipForward,
		const FSKKBRewardOrbSettings& Settings)
	{
		// Ease-in: leaves gently, accelerates into the ship.
		const float P = 0.25f * FlightAlpha + 0.75f * FlightAlpha * FlightAlpha;
		const float Q = 1.f - P;
		const FVector Entry = (ShipForward * Settings.EntryForward + FVector::UpVector * Settings.EntryUp).GetSafeNormal();
		const FVector EntryControl = ShipLocation + Entry * FMath::Min(Path.DistanceCm * Settings.EntryLength, Settings.MaxArcCm);
		return Path.Start * (Q * Q * Q) + Path.LaunchControl * (3.f * Q * Q * P) + EntryControl * (3.f * Q * P * P)
			+ ShipLocation * (P * P * P);
	}

	FHullGlow HullGlowAt(const float SinceShotS, const TOptional<float> ArrivalS, const bool bCue, const FSKKBRewardShipSettings& Settings)
	{
		const float Cue = bCue ? Envelope(SinceShotS, 0.f, PeakAfterS, Settings.CueDurationS) : 0.f;
		float Hit = 0.f;
		float PopFlash = 0.f;
		float Charge = 0.f;
		float RimFloor = 0.f;
		if (ArrivalS)
		{
			Hit = Settings.HitFlash * Envelope(SinceShotS, *ArrivalS, *ArrivalS + PeakAfterS, *ArrivalS + Settings.HitFlashDurationS);
			const float PopS = *ArrivalS + Settings.PopDelayS;
			PopFlash = Envelope(SinceShotS, PopS, PopS + PeakAfterS, PopS + Settings.PopFlashDurationS);
			Charge = CollectionCharge(SinceShotS, *ArrivalS, Settings);
			RimFloor = SinceShotS >= *ArrivalS && SinceShotS < PopS + Settings.PopFlashDurationS ? Settings.CollectionRimFloor : 0.f;
		}
		FHullGlow Glow;
		Glow.Rim = FMath::Max(RimFloor, Charge + PopFlash * Settings.PopRim + Hit + Cue * Settings.CueRim);
		Glow.Flash = FMath::Max(FMath::Max(Hit, PopFlash * Settings.PopFlash), FMath::Max(Charge * 0.5f, Cue * Settings.CueFlash));
		return Glow;
	}

	FHullGlow MergeHullGlows(const TConstArrayView<FHullGlow> Sources)
	{
		FHullGlow Merged;
		const FHullGlow* StrongestFlash = nullptr;
		for (const FHullGlow& Source : Sources)
		{
			Merged.Rim = FMath::Max(Merged.Rim, Source.Rim);
			Merged.Flash = FMath::Max(Merged.Flash, Source.Flash);
			StrongestFlash = !StrongestFlash || Source.Flash > StrongestFlash->Flash ? &Source : StrongestFlash;
		}
		if (StrongestFlash && Merged.Flash > 0.f)
		{
			Merged.FlashColour = StrongestFlash->FlashColour;
		}
		return Merged;
	}

	float PopStretchAt(const float SincePopS, const FSKKBRewardShipSettings& Settings)
	{
		if (SincePopS < 0.f || SincePopS >= Settings.PopDurationS)
		{
			return 1.f;
		}
		if (SincePopS < Settings.PopPeakS)
		{
			return FMath::Lerp(1.f, Settings.PopScale, EaseOutCubic(SincePopS / Settings.PopPeakS));
		}
		const float Settle = (SincePopS - Settings.PopPeakS) / (Settings.PopDurationS - Settings.PopPeakS);
		return FMath::Lerp(Settings.PopScale, 1.f, EaseOutBack(Settle));
	}

	float ShipEndS(const float ArrivalS, const FSKKBRewardShipSettings& Settings)
	{
		return ArrivalS + Settings.PopDelayS + FMath::Max(Settings.PopDurationS, Settings.PopFlashDurationS);
	}

	float HelixEndS(const float ArrivalS, const FSKKBRewardShipSettings& Settings)
	{
		return ArrivalS + Settings.PopDelayS + Settings.HelixEndAfterPopS;
	}

	FScreenFx ScreenFxAt(const float SincePopS, const FSKKBRewardScreenSettings& Settings)
	{
		const FSKKBRewardScreenDimSettings& Dim = Settings.Dim;
		const FSKKBRewardScreenWaveSettings& Wave = Settings.Wave;
		FScreenFx Fx;
		Fx.Dim = Dim.Amount * Envelope(SincePopS, Dim.StartS, Dim.PeakS, Dim.EndS);
		if (SincePopS >= Wave.StartS && SincePopS <= Wave.EndS)
		{
			const float Travel = (SincePopS - Wave.StartS) / (Wave.EndS - Wave.StartS);
			Fx.WaveRadius = FMath::Lerp(Wave.FromRadius, Wave.ToRadius, EaseOutCubic(Travel));
			Fx.WaveAmount = 1.f - Travel;
		}
		return Fx;
	}

	float ScreenEndAfterPopS(const FSKKBRewardScreenSettings& Settings)
	{
		return FMath::Max(Settings.Dim.EndS, Settings.Wave.EndS);
	}
}
