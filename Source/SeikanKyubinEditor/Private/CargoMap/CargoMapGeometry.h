#pragma once

#include "CoreMinimal.h"

/** The 2D top-down view of the map: world +X is screen right, world +Y is screen down, Z is dropped. */
struct FCargoMapView
{
	static constexpr double MinPixelsPerCm = 0.0001;
	static constexpr double MaxPixelsPerCm = 100.0;

	/** The world point (cm) at the centre of the canvas. */
	FVector2D CentreCm = FVector2D::ZeroVector;
	double PixelsPerCm = 0.1;

	FVector2D WorldToScreen(const FVector2D& WorldCm, const FVector2D& ScreenSize) const;
	FVector2D ScreenToWorld(const FVector2D& ScreenPoint, const FVector2D& ScreenSize) const;

	/** Scales the view by Factor; the world point under CursorPoint stays under it. */
	FCargoMapView ZoomedAbout(const FVector2D& CursorPoint, const FVector2D& ScreenSize, double Factor) const;

	/** Centres the view on CentreCm and shows the circle of RadiusCm with a margin. */
	static FCargoMapView FittingRadius(const FVector2D& CentreCm, double RadiusCm, const FVector2D& ScreenSize);
};

/** A strip of the map between two polylines of equal length (world XY cm). A closed band joins its last quad to its first. */
struct FCargoMapBand
{
	TArray<FVector2D> InnerCm;
	TArray<FVector2D> OuterCm;
	bool bClosed = false;
	/** Drawn as a line only: it has no area to fill or to pick. */
	bool bOutlineOnly = false;
};

namespace CargoMapGeometry
{
	/** True when Point lies in any quad of the strip; always false for an outline-only band. */
	bool IsPointInBand(const FCargoMapBand& Band, const FVector2D& Point);

	/** The summed area of the strip's quads in cm squared; 0 for an outline-only band. */
	double GetBandArea(const FCargoMapBand& Band);

	/** The longest 1, 2 or 5 times a power of ten metres that is at most MaxMetres; 1 when MaxMetres is below 1. */
	double PickScaleBarMetres(double MaxMetres);
}
