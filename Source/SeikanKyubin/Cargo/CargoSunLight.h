#pragma once

#include "CoreMinimal.h"

class UPrimitiveComponent;

namespace CargoSunLight
{
	/** M_CargoBox reads the sun's world position from custom primitive data 5 to 7 and turns it per pixel. */
	constexpr int32 PositionIndex = 5;
	/** 1 when a star reaches the cargo, 0 otherwise; the material then shades without a sun. */
	constexpr int32 HasSunIndex = 8;

	/** Writes the stars that reach LitLocation as one sun: their locations weighted by the light each brings there. */
	SEIKANKYUBIN_API void ApplySun(UPrimitiveComponent& Target, const FVector& LitLocation);
}
