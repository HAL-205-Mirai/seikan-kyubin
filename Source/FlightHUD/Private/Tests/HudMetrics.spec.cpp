#include "Misc/AutomationTest.h"
#include "UI/HudTypes.h"
#include "UI/HudScaleSteps.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** A geometry whose absolute size is W x H, the way the viewport slot hands it over at a given Slate scale. */
	FGeometry MakeViewport(float W, float H, float Scale = 1.f)
	{
		return FGeometry().MakeChild(FVector2f(W, H) / Scale, FSlateLayoutTransform(Scale));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudMetricsTest, "FlightHUD.Hud.Metrics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHudMetricsTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		float W;
		float H;
		float S;
		float OffsetX;
		float OffsetY;
	};

	const FCase Cases[] = {
		{ 1280.f, 720.f, 4.f / 3.f, 0.f, 0.f },
		{ 1280.f, 800.f, 4.f / 3.f, 0.f, 40.f },
		{ 1920.f, 1080.f, 2.f, 0.f, 0.f },
		{ 2560.f, 1440.f, 8.f / 3.f, 0.f, 0.f },
		{ 3440.f, 1440.f, 8.f / 3.f, 440.f, 0.f },
	};

	for (const FCase& Case : Cases)
	{
		FHudMetrics Metrics;
		Metrics.Update(MakeViewport(Case.W, Case.H));

		const FString Name = FString::Printf(TEXT("%.0fx%.0f"), Case.W, Case.H);
		TestEqual(*FString::Printf(TEXT("%s s"), *Name), Metrics.S, Case.S, 0.001f);
		TestEqual(*FString::Printf(TEXT("%s offsetX"), *Name), Metrics.Offset.X, Case.OffsetX, 0.001f);
		TestEqual(*FString::Printf(TEXT("%s offsetY"), *Name), Metrics.Offset.Y, Case.OffsetY, 0.001f);
	}

	// 1920 x 1080 at a Slate scale of 1 is exactly twice the design space, so 480 270 lands on 960 540.
	FHudMetrics Unscaled;
	Unscaled.Update(MakeViewport(1920.f, 1080.f));
	const FVector2f Center = Unscaled.FromDesign(480.f, 270.f);
	TestEqual(TEXT("design centre x"), Center.X, 960.f, 0.001f);
	TestEqual(TEXT("design centre y"), Center.Y, 540.f, 0.001f);
	TestEqual(TEXT("font size follows design scale when Slate scale is one"), Unscaled.FontSize(22.f), 44.f, 0.001f);

	// The same viewport at a Slate scale of 2 halves every local unit: geometry is local, not pixels.
	FHudMetrics Scaled;
	Scaled.Update(MakeViewport(1920.f, 1080.f, 2.f));
	TestEqual(TEXT("scaled centre x"), Scaled.FromDesign(480.f, 270.f).X, 480.f, 0.001f);
	TestEqual(TEXT("scaled font size"), Scaled.FontSize(22.f), 22.f * 2.f / 2.f, 0.001f);
	TestEqual(TEXT("scaled screen length"), Scaled.ScreenLen(10.f), 10.f / 2.f, 0.001f);
	TestEqual(TEXT("font screen size is unchanged by Slate scale"), Scaled.FontSize(22.f) * Scaled.SlateScale, Unscaled.FontSize(22.f) * Unscaled.SlateScale, 0.001f);

	// A PIE viewport sits inside the editor window, so its absolute origin is not zero.
	const FVector2f OriginPx(300.f, 150.f);
	const FGeometry OffsetRoot = FGeometry().MakeChild(FVector2f(1920.f, 1080.f) / 1.5f, FSlateLayoutTransform(1.5f, OriginPx));
	const FGeometry Overlay = OffsetRoot.MakeChild(OffsetRoot.GetLocalSize(), FSlateLayoutTransform());
	FHudMetrics Offset;
	Offset.Update(OffsetRoot);
	const FVector2f ViewportCentre = FVector2f(Overlay.AbsoluteToLocal(Offset.ScreenToAbsolute(960.f, 540.f)));
	const FVector2f LocalCentre = FVector2f(Overlay.GetLocalSize()) * 0.5f;
	TestEqual(TEXT("offset viewport centre x"), ViewportCentre.X, LocalCentre.X, 0.001f);
	TestEqual(TEXT("offset viewport centre y"), ViewportCentre.Y, LocalCentre.Y, 0.001f);

	TestTrue(TEXT("positive tick steps are valid"), HudScaleStepsValid(10, 50));
	TestFalse(TEXT("zero minor tick step is invalid"), HudScaleStepsValid(0, 50));
	TestFalse(TEXT("negative minor tick step is invalid"), HudScaleStepsValid(-1, 50));
	TestFalse(TEXT("zero major tick step is invalid"), HudScaleStepsValid(10, 0));
	TestFalse(TEXT("negative major tick step is invalid"), HudScaleStepsValid(10, -1));

	TArray<int32> TickValues;
	TArray<bool> MajorTicks;
	HudForEachScaleTick(MIN_int32, MAX_int32, MAX_int32, MAX_int32, true,
		[&](int32 Value, bool bMajor) { TickValues.Add(Value); MajorTicks.Add(bMajor); });
	TestEqual(TEXT("full integer range has four ticks"), TickValues.Num(), 4);
	if (TickValues.Num() == 4)
	{
		TestEqual(TEXT("full range first tick"), TickValues[0], MIN_int32);
		TestEqual(TEXT("full range middle tick"), TickValues[2], MAX_int32 - 1);
		TestEqual(TEXT("full range last tick"), TickValues[3], MAX_int32);
		TestTrue(TEXT("full range middle tick is major"), MajorTicks[2]);
		TestTrue(TEXT("unaligned maximum is major"), MajorTicks[3]);
	}
	TickValues.Reset();
	HudForEachScaleTick(MAX_int32 - 1, MAX_int32, 1, 2, false,
		[&](int32 Value, bool) { TickValues.Add(Value); });
	TestEqual(TEXT("iteration terminates after maximum integer"), TickValues.Num(), 2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
