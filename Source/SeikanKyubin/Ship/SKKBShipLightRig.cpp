#include "Ship/SKKBShipLightRig.h"

#include "Ship/SKKBShipLightRigSettings.h"

namespace SKKBShipLightRigPrivate
{
	// The key's dot with the camera's forward over which the rim fades: the key starts to outline the ship from beyond it.
	constexpr float BacklitFadeStartDot = 0.3f;
	constexpr float BacklitFadeEndDot = 0.7f;

	struct FSystemLight
	{
		int32 SystemIndex = INDEX_NONE;
		float Luminance = 0.f;
		FVector WeightedDirection = FVector::ZeroVector;
		FVector Illuminance = FVector::ZeroVector;
	};

	float LuminanceOf(const FVector& Illuminance)
	{
		return FLinearColor(Illuminance).GetLuminance();
	}

	float IntensityForLuminance(float Luminance, const FLinearColor& Color)
	{
		return Luminance / FMath::Max(Color.GetLuminance(), UE_KINDA_SMALL_NUMBER);
	}

	TArray<FSystemLight, TInlineAllocator<4>> SumBySystem(const FSKKBShipLightRigInput& In)
	{
		TArray<FSystemLight, TInlineAllocator<4>> Systems;
		for (const FSKKBShipLightStar& Star : In.Stars)
		{
			const float Luminance = LuminanceOf(Star.Illuminance);
			if (Luminance <= 0.f)
			{
				continue;
			}
			FSystemLight* System = Systems.FindByPredicate([&Star](const FSystemLight& Light) { return Light.SystemIndex == Star.SystemIndex; });
			if (!System)
			{
				System = &Systems.Add_GetRef({Star.SystemIndex});
			}
			System->Luminance += Luminance;
			System->WeightedDirection += (Star.Location - In.ShipCm).GetSafeNormal() * Luminance;
			System->Illuminance += Star.Illuminance;
		}
		return Systems;
	}

	const FSystemLight* PickDominant(TConstArrayView<FSystemLight> Systems, int32 CurrentSystem, float HysteresisRatio)
	{
		const FSystemLight* Brightest = nullptr;
		const FSystemLight* Current = nullptr;
		for (const FSystemLight& System : Systems)
		{
			if (!Brightest || System.Luminance > Brightest->Luminance) Brightest = &System;
			if (System.SystemIndex == CurrentSystem) Current = &System;
		}
		return Current && Brightest->Luminance < Current->Luminance * HysteresisRatio ? Current : Brightest;
	}

	FLinearColor ColorScaledToOne(const FVector& Illuminance)
	{
		const FLinearColor Color(Illuminance);
		const float Max = Color.GetMax();
		return Max > 0.f ? FLinearColor(Color.R / Max, Color.G / Max, Color.B / Max) : FLinearColor::White;
	}

	FVector LiftTowardsUp(const FVector& Direction, float ElevationDeg)
	{
		const FVector Axis = (Direction ^ FVector::UpVector).GetSafeNormal();
		if (Axis.IsZero())
		{
			return Direction;
		}
		const double AngleToUp = FMath::Acos(FMath::Clamp(Direction | FVector::UpVector, -1.0, 1.0));
		return FQuat(Axis, FMath::Min(FMath::DegreesToRadians(static_cast<double>(ElevationDeg)), AngleToUp)).RotateVector(Direction);
	}

	FVector SlerpNormals(const FVector& From, const FVector& To, float Alpha)
	{
		return FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(From, To), Alpha).RotateVector(From);
	}

	// The turn goes through a midpoint lifted towards world Z, so even a turn to the opposite side passes overhead.
	FVector TurnOverUp(const FVector& From, const FVector& To, float Alpha)
	{
		const FVector Mid = (From + To + FVector::UpVector * (1.0 - (From | To))).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		return Alpha < 0.5f ? SlerpNormals(From, Mid, Alpha * 2.f) : SlerpNormals(Mid, To, Alpha * 2.f - 1.f);
	}

	FVector LightFromCamera(const FQuat& CameraRotation, float PitchDeg, float YawDeg)
	{
		return -(CameraRotation * FRotator(PitchDeg, YawDeg, 0.f).Vector());
	}

	float BacklitRimShare(const FVector& KeyDirection, const FQuat& CameraRotation, float BacklitFade)
	{
		const float Dot = static_cast<float>(KeyDirection | CameraRotation.GetForwardVector());
		const float Backlit = FMath::Clamp((Dot - BacklitFadeStartDot) / (BacklitFadeEndDot - BacklitFadeStartDot), 0.f, 1.f);
		return FMath::Lerp(1.f, BacklitFade, Backlit);
	}
}

FSKKBShipLightRigFrame FSKKBShipLightRig::Step(const FSKKBShipLightRigInput& In, const USKKBShipLightRigSettings& Settings)
{
	using namespace SKKBShipLightRigPrivate;

	const TArray<FSystemLight, TInlineAllocator<4>> Systems = SumBySystem(In);
	const FSystemLight* Dominant = PickDominant(Systems, LastLitSystem, Settings.Key.HysteresisRatio);

	if (Dominant)
	{
		if (const FVector Toward = Dominant->WeightedDirection.GetSafeNormal(); !Toward.IsZero())
		{
			TargetDirection = LiftTowardsUp(Toward, Settings.Key.ElevationDeg);
		}
		TargetColor = ColorScaledToOne(Dominant->Illuminance);
		if (LastLitSystem == INDEX_NONE)
		{
			TransitionAlpha = 1.f;
		}
		else if (Dominant->SystemIndex != LastLitSystem)
		{
			FromDirection = Last.Key.DirectionToLight;
			FromColor = Last.Key.Color;
			TransitionAlpha = 0.f;
		}
		LastLitSystem = Dominant->SystemIndex;
	}

	const float TransitionSeconds = Settings.Key.TransitionSeconds;
	TransitionAlpha = TransitionSeconds > 0.f ? FMath::Min(1.f, TransitionAlpha + FMath::Max(In.Dt, 0.f) / TransitionSeconds) : 1.f;
	const float Eased = FMath::SmoothStep(0.f, 1.f, TransitionAlpha);

	FSKKBShipLightRigFrame Frame;
	Frame.DominantSystem = Dominant ? Dominant->SystemIndex : INDEX_NONE;
	Frame.TransitionAlpha = TransitionAlpha;
	Frame.StarLuminance = Dominant ? Dominant->Luminance : 0.f;

	Frame.Key.DirectionToLight = TransitionAlpha < 1.f ? TurnOverUp(FromDirection, TargetDirection, Eased) : TargetDirection;
	Frame.Key.Color = TransitionAlpha < 1.f ? FMath::Lerp(FromColor, TargetColor, Eased) : TargetColor;
	const float StarLuminanceOnShip = In.bStarsLightShip ? Frame.StarLuminance : 0.f;
	const float KeyLuminance = FMath::Max(Settings.Key.MinLux, Settings.Key.TargetLux - StarLuminanceOnShip);
	Frame.Key.Intensity = IntensityForLuminance(KeyLuminance, Frame.Key.Color);

	Frame.Fill.DirectionToLight = LightFromCamera(In.CameraRotation, Settings.Fill.PitchDeg, Settings.Fill.YawDeg);
	Frame.Fill.Color = Settings.Fill.Color;
	Frame.Fill.Intensity = IntensityForLuminance(Settings.Fill.Lux, Settings.Fill.Color);

	Frame.Rim.DirectionToLight = LightFromCamera(In.CameraRotation, Settings.Rim.PitchDeg, 180.f);
	Frame.Rim.Color = Settings.Rim.Color;
	const float RimLuminance = Settings.Rim.Lux * BacklitRimShare(Frame.Key.DirectionToLight, In.CameraRotation, Settings.Rim.BacklitFade);
	Frame.Rim.Intensity = IntensityForLuminance(RimLuminance, Settings.Rim.Color);

	Last = Frame;
	return Frame;
}
