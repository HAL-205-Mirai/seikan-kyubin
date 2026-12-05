#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "CargoMap/CargoMapGeometry.h"

BEGIN_DEFINE_SPEC(FCargoMapGeometrySpec, "SKKB.Editor.CargoMap.Geometry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	const FVector2D ScreenSize = FVector2D(1280.0, 720.0);

	void TestPoint(const TCHAR* What, const FVector2D& Actual, double ExpectedX, double ExpectedY)
	{
		TestNearlyEqual(*FString::Printf(TEXT("%s X"), What), Actual.X, ExpectedX, 0.001);
		TestNearlyEqual(*FString::Printf(TEXT("%s Y"), What), Actual.Y, ExpectedY, 0.001);
	}

	/** A square ring: the inner square has corners at +-1 and the outer at +-2. */
	FCargoMapBand MakeSquareRing(bool bClosed) const
	{
		FCargoMapBand Band;
		Band.bClosed = bClosed;
		Band.InnerCm = {FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0)};
		Band.OuterCm = {FVector2D(-2.0, -2.0), FVector2D(2.0, -2.0), FVector2D(2.0, 2.0), FVector2D(-2.0, 2.0)};
		return Band;
	}
END_DEFINE_SPEC(FCargoMapGeometrySpec)

void FCargoMapGeometrySpec::Define()
{
	It("puts the view centre at the screen centre and maps world +X right and +Y down", [this]()
	{
		FCargoMapView View;
		View.CentreCm = FVector2D(1000.0, -500.0);
		View.PixelsPerCm = 0.1;

		TestPoint(TEXT("centre"), View.WorldToScreen(FVector2D(1000.0, -500.0), ScreenSize), 640.0, 360.0);
		TestPoint(TEXT("+1000 cm in X and Y"), View.WorldToScreen(FVector2D(2000.0, 500.0), ScreenSize), 740.0, 460.0);
		TestPoint(TEXT("-2000 cm in X"), View.WorldToScreen(FVector2D(-1000.0, -500.0), ScreenSize), 440.0, 360.0);
	});

	It("returns the same world point after world to screen to world", [this]()
	{
		FCargoMapView View;
		View.CentreCm = FVector2D(-3000.0, 1234.0);
		View.PixelsPerCm = 0.037;

		const FVector2D World(5678.0, -9012.0);
		TestPoint(TEXT("round trip"), View.ScreenToWorld(View.WorldToScreen(World, ScreenSize), ScreenSize), 5678.0, -9012.0);
		TestPoint(TEXT("screen centre"), View.ScreenToWorld(ScreenSize * 0.5, ScreenSize), -3000.0, 1234.0);
	});

	It("zooms about the cursor so its world point stays under it", [this]()
	{
		FCargoMapView View;
		View.CentreCm = FVector2D::ZeroVector;
		View.PixelsPerCm = 0.1;
		const FVector2D Cursor(1000.0, 200.0);
		// (1000 - 640, 200 - 360) / 0.1
		TestPoint(TEXT("world under cursor before"), View.ScreenToWorld(Cursor, ScreenSize), 3600.0, -1600.0);

		const FCargoMapView Zoomed = View.ZoomedAbout(Cursor, ScreenSize, 2.0);

		TestNearlyEqual(TEXT("scale doubles"), Zoomed.PixelsPerCm, 0.2, 0.000001);
		TestPoint(TEXT("new centre"), Zoomed.CentreCm, 1800.0, -800.0);
		TestPoint(TEXT("world under cursor after"), Zoomed.ScreenToWorld(Cursor, ScreenSize), 3600.0, -1600.0);
	});

	It("limits the zoom", [this]()
	{
		FCargoMapView View;
		View.PixelsPerCm = 50.0;
		TestNearlyEqual(TEXT("zoom in stops at the maximum"), View.ZoomedAbout(FVector2D::ZeroVector, ScreenSize, 10.0).PixelsPerCm, 100.0, 0.000001);
		View.PixelsPerCm = 0.0002;
		TestNearlyEqual(TEXT("zoom out stops at the minimum"), View.ZoomedAbout(FVector2D::ZeroVector, ScreenSize, 0.1).PixelsPerCm, 0.0001, 0.0000001);
	});

	It("fits a radius into the shorter side with a margin and centres on it", [this]()
	{
		// 0.9 * 720 / 2 / 10000
		const FCargoMapView Fitted = FCargoMapView::FittingRadius(FVector2D(4000.0, -2000.0), 10000.0, ScreenSize);

		TestNearlyEqual(TEXT("scale"), Fitted.PixelsPerCm, 0.0324, 0.000001);
		TestPoint(TEXT("centre"), Fitted.CentreCm, 4000.0, -2000.0);
		TestPoint(TEXT("the radius edge lands 324 px right of the screen centre"),
			Fitted.WorldToScreen(FVector2D(14000.0, -2000.0), ScreenSize), 964.0, 360.0);
	});

	It("finds a point inside the strip of a closed band and not in its hole or outside it", [this]()
	{
		const FCargoMapBand Ring = MakeSquareRing(true);

		TestTrue(TEXT("right side of the ring"), CargoMapGeometry::IsPointInBand(Ring, FVector2D(1.5, 0.0)));
		TestTrue(TEXT("left side near the top corner, in the closing quad"), CargoMapGeometry::IsPointInBand(Ring, FVector2D(-1.5, 1.2)));
		TestFalse(TEXT("inside the hole"), CargoMapGeometry::IsPointInBand(Ring, FVector2D(0.0, 0.0)));
		TestFalse(TEXT("outside the outer edge"), CargoMapGeometry::IsPointInBand(Ring, FVector2D(3.0, 0.0)));
	});

	It("contains no point in a band that has no area", [this]()
	{
		FCargoMapBand Collapsed;
		Collapsed.bClosed = false;
		Collapsed.InnerCm = {FVector2D(1.0, 1.0), FVector2D(1.0, 1.0)};
		Collapsed.OuterCm = {FVector2D(1.0, 1.0), FVector2D(1.0, 1.0)};

		TestFalse(TEXT("far from the collapsed band"), CargoMapGeometry::IsPointInBand(Collapsed, FVector2D(50.0, -20.0)));
	});

	It("leaves the closing quad out of an open band", [this]()
	{
		const FCargoMapBand Open = MakeSquareRing(false);

		TestTrue(TEXT("a quad between points 0 and 1"), CargoMapGeometry::IsPointInBand(Open, FVector2D(0.0, -1.5)));
		TestFalse(TEXT("the quad from the last point back to the first"), CargoMapGeometry::IsPointInBand(Open, FVector2D(-1.5, 0.0)));
	});

	It("never picks an outline-only band", [this]()
	{
		FCargoMapBand Outline = MakeSquareRing(true);
		Outline.bOutlineOnly = true;

		TestFalse(TEXT("inside the strip"), CargoMapGeometry::IsPointInBand(Outline, FVector2D(1.5, 0.0)));
		TestNearlyEqual(TEXT("area"), CargoMapGeometry::GetBandArea(Outline), 0.0, 0.000001);
	});

	It("sums the quads into the band area", [this]()
	{
		// 4 x 4 minus 2 x 2; the open band has three of the four equal-area quads.
		TestNearlyEqual(TEXT("closed ring"), CargoMapGeometry::GetBandArea(MakeSquareRing(true)), 12.0, 0.000001);
		TestNearlyEqual(TEXT("open ring"), CargoMapGeometry::GetBandArea(MakeSquareRing(false)), 9.0, 0.000001);
	});

	It("picks the scale bar length as 1, 2 or 5 times a power of ten metres", [this]()
	{
		struct FCase { double MaxMetres; double Expected; };
		const FCase Cases[] = {
			{0.0, 1.0}, {0.5, 1.0}, {1.0, 1.0}, {1.9, 1.0}, {2.0, 2.0}, {4.9, 2.0}, {5.0, 5.0}, {9.99, 5.0},
			{10.0, 10.0}, {19.0, 10.0}, {20.0, 20.0}, {70.0, 50.0}, {249.0, 200.0}, {1000.0, 1000.0}, {4999.0, 2000.0},
		};
		for (const FCase& Case : Cases)
		{
			TestNearlyEqual(*FString::Printf(TEXT("max %.2f m"), Case.MaxMetres), CargoMapGeometry::PickScaleBarMetres(Case.MaxMetres), Case.Expected, 0.000001);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
