#pragma once

#include "CoreMinimal.h"

class USKKBShipLightRigSettings;

/** One star's light as it reaches the ship. */
struct FSKKBShipLightStar
{
	FVector Location = FVector::ZeroVector;
	/** Linear RGB at the ship, already faded by distance. */
	FVector Illuminance = FVector::ZeroVector;
	/** Stars of one system share it; the key follows one system at a time. */
	int32 SystemIndex = 0;
};

/** What the rig reads in one step. Locations are world, cm. */
struct FSKKBShipLightRigInput
{
	FVector ShipCm = FVector::ZeroVector;
	FQuat CameraRotation = FQuat::Identity;
	TArray<FSKKBShipLightStar> Stars;
	float Dt = 0.f;
	/** False while the ship is off the stars' lighting channel: the key still follows the stars and gives all of TargetLux. */
	bool bStarsLightShip = true;
};

struct FSKKBShipLight
{
	/** World, from the ship towards the light. */
	FVector DirectionToLight = FVector::UpVector;
	/** What the light component takes: the luminance asked for divided by Color's luminance. */
	float Intensity = 0.f;
	FLinearColor Color = FLinearColor::White;
};

struct FSKKBShipLightRigFrame
{
	FSKKBShipLight Key;
	FSKKBShipLight Fill;
	FSKKBShipLight Rim;
	/** The system whose stars the key follows; INDEX_NONE outside every system. */
	int32 DominantSystem = INDEX_NONE;
	/** 0 as the key starts turning to a new system, 1 once it is there. */
	float TransitionAlpha = 1.f;
	/** The dominant system's star light at the ship, as luminance. */
	float StarLuminance = 0.f;
};

/**
 * The ship's key, fill and rim. The key follows the brightest system's stars and tops their light up to TargetLux; the
 * fill and the rim follow the camera. Plain C++ apart from reading the settings; USKKBShipLightRigComponent applies it.
 */
struct SEIKANKYUBIN_API FSKKBShipLightRig
{
	FSKKBShipLightRigFrame Step(const FSKKBShipLightRigInput& In, const USKKBShipLightRigSettings& Settings);

private:
	FSKKBShipLightRigFrame Last;
	int32 LastLitSystem = INDEX_NONE;
	FVector FromDirection = FVector::UpVector;
	FLinearColor FromColor = FLinearColor::White;
	FVector TargetDirection = FVector::UpVector;
	FLinearColor TargetColor = FLinearColor::White;
	float TransitionAlpha = 1.f;
};
