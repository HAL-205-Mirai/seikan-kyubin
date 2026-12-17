#include "Misc/AutomationTest.h"

#include "Delivery/Presentation/CargoShotRealTime.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoShotRealTimeSpec, "SKKB.Delivery.CargoShotRealTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	SKKBShotRealTime::FPlayerView MakeView(const FVector& Location = FVector::ZeroVector, const float FovDeg = 90.f) const
	{
		SKKBShotRealTime::FPlayerView View;
		View.bValid = true;
		View.LocationCm = Location;
		View.HorizontalFovDeg = FovDeg;
		return View;
	}

END_DEFINE_SPEC(FCargoShotRealTimeSpec)

void FCargoShotRealTimeSpec::Define()
{
	Describe("RealTimeDilation", [this]()
	{
		It("turns the frame's dilated delta back into real seconds, and counts an empty frame as 1", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!TestNotNull(TEXT("test world"), World))
			{
				return;
			}
			World->DeltaTimeSeconds = 0.1f;
			World->DeltaRealTimeSeconds = 0.4f;
			TestEqual(TEXT("0.4 / 0.1"), SKKBShotRealTime::RealTimeDilation(*World), 4.f, 1e-5f);
			World->DeltaTimeSeconds = 0.f;
			World->DeltaRealTimeSeconds = 0.4f;
			TestEqual(TEXT("zero dilated delta"), SKKBShotRealTime::RealTimeDilation(*World), 1.f, 1e-6f);
			World->DeltaTimeSeconds = 0.1f;
			World->DeltaRealTimeSeconds = 0.f;
			TestEqual(TEXT("zero real delta"), SKKBShotRealTime::RealTimeDilation(*World), 1.f, 1e-6f);
			World->DestroyWorld(false);
		});
	});

	Describe("PixelScale", [this]()
	{
		It("gives 2 / 1280 at a 90 degree horizontal FOV and 0 without a view", [this]()
		{
			TestEqual(TEXT("90 degrees"), SKKBShotRealTime::PixelScale(MakeView()), 2.f / 1280.f, 1e-7f);
			TestEqual(TEXT("no view"), SKKBShotRealTime::PixelScale(SKKBShotRealTime::FPlayerView()), 0.f, 1e-9f);
		});
	});

	Describe("PlanetFade", [this]()
	{
		It("fades from 0 at 1 px to 1 at 4 px, linearly in between, and is 0 without a view", [this]()
		{
			const FVector Centre(0.0, 0.0, 640.0);
			const SKKBShotRealTime::FPlayerView View = MakeView();
			TestEqual(TEXT("1 px"), SKKBShotRealTime::PlanetFade(1.f, Centre, View), 0.f, 1e-6f);
			TestEqual(TEXT("4 px"), SKKBShotRealTime::PlanetFade(4.f, Centre, View), 1.f, 1e-6f);
			TestEqual(TEXT("2.5 px"), SKKBShotRealTime::PlanetFade(2.5f, Centre, View), 0.5f, 1e-5f);
			TestEqual(TEXT("no view"), SKKBShotRealTime::PlanetFade(4.f, Centre, SKKBShotRealTime::FPlayerView()), 0.f, 1e-9f);
		});
	});

	Describe("LaunchRimAt", [this]()
	{
		It("starts at the level and falls as (1 - t)^2 over 0.20 s", [this]()
		{
			TestEqual(TEXT("age 0"), SKKBShotRealTime::LaunchRimAt(0.4f, 0.0), 0.4f, 1e-6f);
			TestEqual(TEXT("0.10 s"), SKKBShotRealTime::LaunchRimAt(0.4f, 0.10), 0.1f, 1e-6f);
			TestEqual(TEXT("0.15 s"), SKKBShotRealTime::LaunchRimAt(0.4f, 0.15), 0.4f / 16.f, 1e-6f);
			TestEqual(TEXT("0.20 s"), SKKBShotRealTime::LaunchRimAt(0.4f, 0.20), 0.f, 1e-9f);
			TestEqual(TEXT("0.50 s"), SKKBShotRealTime::LaunchRimAt(0.4f, 0.50), 0.f, 1e-9f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
