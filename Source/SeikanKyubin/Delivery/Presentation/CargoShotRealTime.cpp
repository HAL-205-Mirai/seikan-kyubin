#include "Delivery/Presentation/CargoShotRealTime.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace SKKBShotRealTime::Detail
{
	/** The prototype's view width in pixels (util.ts W). */
	constexpr double ReferenceWidthPx = 1280.0;
	/** The launch hull rim's fade: 12 prototype frames at 60 fps. */
	constexpr double LaunchRimFadeS = 0.20;
}

namespace SKKBShotRealTime
{
	FPlayerView PlayerView(const UWorld& World)
	{
		FPlayerView View;
		const APlayerController* Player = World.GetFirstPlayerController();
		const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
		if (!Camera)
		{
			return View;
		}
		const FMinimalViewInfo& Pov = Camera->GetCameraCacheView();
		View.bValid = true;
		View.LocationCm = Pov.Location;
		View.Rotation = Pov.Rotation.Quaternion();
		View.HorizontalFovDeg = Pov.FOV;
		return View;
	}

	float RealTimeDilation(const UWorld& World)
	{
		const float FrameDeltaS = World.GetDeltaSeconds();
		const float FrameRealDeltaS = World.DeltaRealTimeSeconds;
		return FrameDeltaS > UE_KINDA_SMALL_NUMBER && FrameRealDeltaS > UE_KINDA_SMALL_NUMBER ? FrameRealDeltaS / FrameDeltaS : 1.f;
	}

	float PixelScale(const FPlayerView& View)
	{
		if (!View.bValid || View.HorizontalFovDeg <= 0.f)
		{
			return 0.f;
		}
		const double HalfFovRad = FMath::DegreesToRadians(static_cast<double>(View.HorizontalFovDeg) * 0.5);
		return static_cast<float>(2.0 * FMath::Tan(HalfFovRad) / Detail::ReferenceWidthPx);
	}

	float PlanetFade(const float BodyRadiusCm, const FVector& CentreCm, const FPlayerView& View)
	{
		const float Scale = PixelScale(View);
		if (!View.bValid || Scale <= 0.f)
		{
			return 0.f;
		}
		const double DistanceCm = FVector::Distance(CentreCm, View.LocationCm);
		if (DistanceCm <= UE_KINDA_SMALL_NUMBER)
		{
			return 1.f;
		}
		const double RadiusPx = static_cast<double>(BodyRadiusCm) / (DistanceCm * Scale);
		return static_cast<float>(FMath::Clamp((RadiusPx - 1.0) / 3.0, 0.0, 1.0));
	}

	float LaunchRimAt(const float Level, const double AgeS)
	{
		if (AgeS <= 0.0)
		{
			return Level;
		}
		const double Progress = AgeS / Detail::LaunchRimFadeS;
		if (Progress >= 1.0)
		{
			return 0.f;
		}
		const double Fall = 1.0 - Progress;
		return static_cast<float>(Level * Fall * Fall);
	}
}
