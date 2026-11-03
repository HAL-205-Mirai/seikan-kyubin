#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "FlightShipTestLogCapture.h"
#include "FlightShipTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipCameraSpec, "FlightControl.Ship.FlightShipCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;

	void TickShip(float Dt)
	{
		FlightShipTest::TickShip(Ship, Dt);
	}

END_DEFINE_SPEC(FFlightShipCameraSpec)

void FFlightShipCameraSpec::Define()
{
	BeforeEach([this]()
	{
		World = FlightShipTest::CreateWorld();
		Ship = FlightShipTest::SpawnShip(World);
		TestNotNull(TEXT("ship spawned"), Ship);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
	});

	It("eases the camera FOV toward the last override and back to the flight's own FOV", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("camera"), Camera))
		{
			return;
		}

		Ship->SetFOVOverride(TEXT("Aim"), 75.f);
		TickShip(2.f);
		TestEqual(TEXT("eased to the aim override"), Camera->FieldOfView, 75.f, 0.5f);

		Ship->SetFOVOverride(TEXT("Boost"), 120.f);
		float OverrideFOV = 0.f;
		TestTrue(TEXT("boost active"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("boost value"), OverrideFOV, 120.f);

		Ship->SetFOVOverride(TEXT("Aim"), 75.f);
		TestTrue(TEXT("aim active again"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("setting a reason again makes it the last one"), OverrideFOV, 75.f);

		Ship->ClearFOVOverride(TEXT("Aim"));
		TestTrue(TEXT("boost active after the aim is cleared"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("boost value after the aim is cleared"), OverrideFOV, 120.f);

		Ship->ClearFOVOverride(TEXT("Boost"));
		TestFalse(TEXT("no override left"), Ship->GetFOVOverride(OverrideFOV));
		// Clearing a reason that is not set is not an error and changes nothing.
		Ship->ClearFOVOverride(TEXT("Aim"));
		TestFalse(TEXT("still no override"), Ship->GetFOVOverride(OverrideFOV));
		TickShip(2.f);
		TestEqual(TEXT("back to the flight's own FOV"), Camera->FieldOfView, Ship->GetControlParams().BaseFOV, 0.5f);
	});

	It("keeps the overrides across ResetTo and TeleportTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("camera"), Camera))
		{
			return;
		}
		Ship->SetFOVOverride(TEXT("Aim"), 75.f);

		Ship->ResetTo(FTransform::Identity);
		float OverrideFOV = 0.f;
		TestTrue(TEXT("kept across ResetTo"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("value after ResetTo"), OverrideFOV, 75.f);
		// The kept override must also reach the view, not only be reported.
		TickShip(2.f);
		TestEqual(TEXT("the component FOV after ResetTo"), Camera->FieldOfView, 75.f, 0.5f);

		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.f, 0.f, 0.f)));
		TestTrue(TEXT("kept across TeleportTo"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("value after TeleportTo"), OverrideFOV, 75.f);
	});

	It("logs a clear of a reason that is not set once per reason, naming the reason", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// A clear of a reason nobody set changes nothing and says so the first time, so a typo in the reason shows up in
		// the log while a clear that runs every frame does not flood it. The log remembers reasons for the whole process,
		// so these two are unique to this run.
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		const FName OtherTypo = FlightShipTest::UniqueReason(TEXT("OtherTypo"));
		const FString TypoLine = FString::Printf(TEXT("ClearFOVOverride: no FOV override for reason '%s'"), *Typo.ToString());
		const FString OtherTypoLine = FString::Printf(TEXT("ClearFOVOverride: no FOV override for reason '%s'"), *OtherTypo.ToString());
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->ClearFOVOverride(Typo);
		TestEqual(TEXT("the first clear logs the line"), Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->ClearFOVOverride(Typo);
		Ship->ClearFOVOverride(Typo);
		TestEqual(TEXT("a second and third clear of the same reason log nothing more"),
			Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->ClearFOVOverride(OtherTypo);
		TestEqual(TEXT("another reason logs its own line"), Capture.LinesContaining(ELogVerbosity::Log, OtherTypoLine).Num(), 1);
		TestEqual(TEXT("two lines in all"), Capture.LinesContaining(ELogVerbosity::Log, TEXT("ClearFOVOverride:")).Num(), 2);
		float OverrideFOV = 0.f;
		TestFalse(TEXT("no override"), Ship->GetFOVOverride(OverrideFOV));
	});

	It("says nothing when a clear lifts an active override", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetFOVOverride(TEXT("Aim"), 75.f);
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));
		Ship->ClearFOVOverride(TEXT("Aim"));
		// The unknown clear after it is the positive control: the capture works, and the active clear wrote no
		// ClearFOVOverride line at all — not merely none naming its reason. A success log in another wording fails. Its
		// reason is unique to this run, because the log says each unknown reason once per process.
		Ship->ClearFOVOverride(Typo);
		const TArray<FlightShipTest::FLogCapture::FLine> Clears =
			Capture.LinesContaining(ELogVerbosity::Log, TEXT("ClearFOVOverride:"));
		TestEqual(TEXT("only the unknown reason wrote a ClearFOVOverride line"), Clears.Num(), 1);
		TestTrue(TEXT("the one line is the unknown reason's"),
			Clears.Num() == 1 && Clears[0].Text.Contains(FString::Printf(TEXT("reason '%s'"), *Typo.ToString())));
		float OverrideFOV = 0.f;
		TestFalse(TEXT("no override left"), Ship->GetFOVOverride(OverrideFOV));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
