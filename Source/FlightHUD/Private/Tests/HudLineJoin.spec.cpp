#include "Misc/AutomationTest.h"
#include "UI/HudPainter.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** A corner at the origin entered along +X, with the given interior angle in degrees. */
	TArray<FVector2f> MakeCorner(float InteriorDegrees, float Length)
	{
		const float Turn = FMath::DegreesToRadians(180.f - InteriorDegrees);
		return { FVector2f(-Length, 0.f), FVector2f::ZeroVector, FVector2f(FMath::Cos(Turn), FMath::Sin(Turn)) * Length };
	}

	/** Distance from the corner to its mitred edge point, as a multiple of the half width. */
	float MitreRatio(float InteriorDegrees, float HalfWidth)
	{
		const TArray<FVector2f> Edges = HudLineJoin::StrokeEdges(MakeCorner(InteriorDegrees, 100.f), false, HalfWidth);
		return Edges[2].Size() / HalfWidth;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudLineJoinTest, "FlightHUD.Hud.LineJoin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHudLineJoinTest::RunTest(const FString& Parameters)
{
	// Thickness is in screen pixels, so the local half width shrinks as the layout scale grows.
	TestEqual(TEXT("half width at scale 0.5"), HudLineJoin::LocalHalfWidth(6.f, 0.5f), 6.f, 0.001f);
	TestEqual(TEXT("half width at scale 1"), HudLineJoin::LocalHalfWidth(6.f, 1.f), 3.f, 0.001f);
	TestEqual(TEXT("half width at scale 2.25"), HudLineJoin::LocalHalfWidth(6.f, 2.25f), 6.f / 4.5f, 0.001f);

	const TArray<FVector2f> Kept = HudLineJoin::WithoutRepeats({ FVector2f(0.f, 0.f), FVector2f(0.f, 0.f), FVector2f(5.f, 0.f), FVector2f(5.f, 0.001f), FVector2f(5.f, 5.f) });
	TestEqual(TEXT("repeats dropped"), Kept.Num(), 3);

	// A closed square: every corner, the first included, gets an exact mitre on both sides, so the edges never cross.
	const TArray<FVector2f> Square = HudLineJoin::StrokeEdges({ FVector2f(0.f, 0.f), FVector2f(10.f, 0.f), FVector2f(10.f, 10.f), FVector2f(0.f, 10.f) }, true, 2.f);
	if (TestEqual(TEXT("two edge points per corner"), Square.Num(), 8))
	{
		TestTrue(TEXT("first corner, one side"), Square[0].Equals(FVector2f(2.f, 2.f), 0.001f));
		TestTrue(TEXT("first corner, other side"), Square[1].Equals(FVector2f(-2.f, -2.f), 0.001f));
		TestTrue(TEXT("third corner, other side"), Square[5].Equals(FVector2f(12.f, 12.f), 0.001f));
	}

	// Open ends are square: the edge points sit straight off the line.
	const TArray<FVector2f> Open = HudLineJoin::StrokeEdges({ FVector2f(0.f, 0.f), FVector2f(10.f, 0.f) }, false, 2.f);
	TestTrue(TEXT("open start"), Open[0].Equals(FVector2f(0.f, 2.f), 0.001f) && Open[1].Equals(FVector2f(0.f, -2.f), 0.001f));
	TestTrue(TEXT("straight joint keeps the half width"), HudLineJoin::StrokeEdges({ FVector2f(0.f, 0.f), FVector2f(5.f, 0.f), FVector2f(10.f, 0.f) }, false, 2.f)[2].Equals(FVector2f(5.f, 2.f), 0.001f));

	// Mitre length is 1 / sin(half the interior angle): either side of Slate's 103 degree split limit, and the caret's corners.
	TestEqual(TEXT("104 degrees"), MitreRatio(104.f, 2.f), 1.f / FMath::Sin(FMath::DegreesToRadians(52.f)), 0.001f);
	TestEqual(TEXT("102 degrees"), MitreRatio(102.f, 2.f), 1.f / FMath::Sin(FMath::DegreesToRadians(51.f)), 0.001f);
	TestEqual(TEXT("51 degree caret corner"), MitreRatio(51.f, 2.f), 1.f / FMath::Sin(FMath::DegreesToRadians(25.5f)), 0.001f);
	TestEqual(TEXT("20 degrees is clamped"), MitreRatio(20.f, 2.f), HudLineJoin::MitreLimit, 0.001f);

	// A segment shorter than the line is wide still mitres exactly; only the geometry, not a split rule, decides.
	const TArray<FVector2f> Short = HudLineJoin::StrokeEdges(MakeCorner(135.f, 1.f), false, HudLineJoin::LocalHalfWidth(8.f, 0.5f));
	TestEqual(TEXT("short segment mitre"), Short[2].Size(), 8.f / FMath::Sin(FMath::DegreesToRadians(67.5f)), 0.001f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
