#include "CargoMap/CargoMapGeometry.h"

namespace
{
	constexpr double FitFillFraction = 0.9;
}

FVector2D FCargoMapView::WorldToScreen(const FVector2D& WorldCm, const FVector2D& ScreenSize) const
{
	return ScreenSize * 0.5 + (WorldCm - CentreCm) * PixelsPerCm;
}

FVector2D FCargoMapView::ScreenToWorld(const FVector2D& ScreenPoint, const FVector2D& ScreenSize) const
{
	return CentreCm + (ScreenPoint - ScreenSize * 0.5) / PixelsPerCm;
}

FCargoMapView FCargoMapView::ZoomedAbout(const FVector2D& CursorPoint, const FVector2D& ScreenSize, double Factor) const
{
	const FVector2D WorldUnderCursor = ScreenToWorld(CursorPoint, ScreenSize);
	FCargoMapView Zoomed = *this;
	Zoomed.PixelsPerCm = FMath::Clamp(PixelsPerCm * Factor, MinPixelsPerCm, MaxPixelsPerCm);
	Zoomed.CentreCm = WorldUnderCursor - (CursorPoint - ScreenSize * 0.5) / Zoomed.PixelsPerCm;
	return Zoomed;
}

FCargoMapView FCargoMapView::FittingRadius(const FVector2D& CentreCm, double RadiusCm, const FVector2D& ScreenSize)
{
	FCargoMapView Fitted;
	Fitted.CentreCm = CentreCm;
	const double ShortSidePx = FMath::Max(FMath::Min(ScreenSize.X, ScreenSize.Y), 1.0);
	Fitted.PixelsPerCm = FMath::Clamp(FitFillFraction * ShortSidePx * 0.5 / FMath::Max(RadiusCm, 1.0), MinPixelsPerCm, MaxPixelsPerCm);
	return Fitted;
}

namespace
{
	double Cross(const FVector2D& Origin, const FVector2D& A, const FVector2D& B)
	{
		return FVector2D::CrossProduct(A - Origin, B - Origin);
	}

	bool IsPointInTriangle(const FVector2D& Point, const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		if (Cross(A, B, C) == 0.0)
		{
			return false;
		}
		const double SideAB = Cross(A, B, Point);
		const double SideBC = Cross(B, C, Point);
		const double SideCA = Cross(C, A, Point);
		const bool bHasNegative = SideAB < 0.0 || SideBC < 0.0 || SideCA < 0.0;
		const bool bHasPositive = SideAB > 0.0 || SideBC > 0.0 || SideCA > 0.0;
		return !(bHasNegative && bHasPositive);
	}

	/** Calls Visit with the two triangles of each quad of the strip. */
	template <typename VisitorType>
	void ForEachBandTriangle(const FCargoMapBand& Band, VisitorType Visit)
	{
		const int32 PointCount = FMath::Min(Band.InnerCm.Num(), Band.OuterCm.Num());
		const int32 QuadCount = Band.bClosed ? PointCount : PointCount - 1;
		for (int32 Quad = 0; Quad < QuadCount; ++Quad)
		{
			const int32 Next = (Quad + 1) % PointCount;
			Visit(Band.InnerCm[Quad], Band.InnerCm[Next], Band.OuterCm[Next]);
			Visit(Band.InnerCm[Quad], Band.OuterCm[Next], Band.OuterCm[Quad]);
		}
	}
}

bool CargoMapGeometry::IsPointInBand(const FCargoMapBand& Band, const FVector2D& Point)
{
	if (Band.bOutlineOnly)
	{
		return false;
	}
	bool bInside = false;
	ForEachBandTriangle(Band, [&](const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		bInside = bInside || IsPointInTriangle(Point, A, B, C);
	});
	return bInside;
}

double CargoMapGeometry::GetBandArea(const FCargoMapBand& Band)
{
	if (Band.bOutlineOnly)
	{
		return 0.0;
	}
	double Area = 0.0;
	ForEachBandTriangle(Band, [&](const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		Area += 0.5 * FMath::Abs(Cross(A, B, C));
	});
	return Area;
}

double CargoMapGeometry::PickScaleBarMetres(double MaxMetres)
{
	if (MaxMetres < 1.0)
	{
		return 1.0;
	}
	double Magnitude = FMath::Pow(10.0, FMath::FloorToDouble(FMath::LogX(10.0, MaxMetres)));
	// Guard the rounding of the logarithm at exact powers of ten.
	if (Magnitude > MaxMetres)
	{
		Magnitude /= 10.0;
	}
	else if (Magnitude * 10.0 <= MaxMetres)
	{
		Magnitude *= 10.0;
	}
	for (const double Step : {5.0, 2.0})
	{
		if (Magnitude * Step <= MaxMetres)
		{
			return Magnitude * Step;
		}
	}
	return Magnitude;
}
