#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Stellar/Planet.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPlanetCaptureSpec, "SKKB.Stellar.PlanetCapture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** A 400 cm planet at the origin with a 600 cm capture sphere. */
	APlanet* SpawnPlanet()
	{
		APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 400.f);
		// Off the shared asset, so a retuned DA_PlanetCapture cannot move these numbers.
		Planet->CaptureSettings = nullptr;
		Planet->CaptureOverrides.bOverride_CaptureRadiusScale = true;
		Planet->CaptureOverrides.CaptureRadiusScale = 600.f / Planet->GetBodyRadiusCm();
		return Planet;
	}

END_DEFINE_SPEC(FPlanetCaptureSpec)

void FPlanetCaptureSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("scales the capture radius with the planet radius", [this]()
	{
		APlanet* Planet = SKKBScoreTest::SpawnScoreTestPlanet(World, FVector::ZeroVector, 1000.f);
		Planet->CaptureSettings = nullptr;
		TestEqual(TEXT("radius"), Planet->GetCaptureRadius(),
			1000.f * GetDefault<UPlanetCaptureSettings>()->Tuning.CaptureRadiusScale, 0.01f);
	});

	It("replaces only the ticked values of the shared settings", [this]()
	{
		UPlanetCaptureSettings* Shared = NewObject<UPlanetCaptureSettings>();
		Shared->Tuning.ImpulseDurationS = 3.f;
		Shared->Tuning.ImpulseWidthDeg = 7.f;
		APlanet* Planet = SpawnPlanet();
		Planet->CaptureSettings = Shared;
		Planet->CaptureOverrides.bOverride_ImpulseWidthDeg = true;
		Planet->CaptureOverrides.ImpulseWidthDeg = 2.f;
		Planet->CaptureOverrides.ImpulseDurationS = 9.f;

		const FPlanetCaptureTuning Tuning = Planet->GetCaptureTuning();
		TestEqual(TEXT("ticked value replaced"), Tuning.ImpulseWidthDeg, 2.f);
		TestEqual(TEXT("unticked value shared"), Tuning.ImpulseDurationS, 3.f);
	});

	It("shows the surface impulse at the hit direction with the tuning's numbers", [this]()
	{
		APlanet* Planet = SpawnPlanet();
		Planet->CaptureOverrides.bOverride_ImpulseMaxAngleDeg = true;
		Planet->CaptureOverrides.ImpulseMaxAngleDeg = 30.f;
		Planet->PlayImpulse(FVector(0.0, 1.0, 0.0));

		const TArray<float>& Data = Planet->ImpulseShell->GetCustomPrimitiveData().Data;
		TestTrue(TEXT("shown"), Planet->ImpulseShell->IsVisible());
		TestTrue(TEXT("seven data slots"), Data.Num() >= 7);
		if (Data.Num() >= 7)
		{
			TestEqual(TEXT("hit direction Y"), Data[1], 1.f);
			TestEqual(TEXT("max angle in radians"), Data[5], FMath::DegreesToRadians(30.f), 1.e-4f);
		}
	});
}

#endif
