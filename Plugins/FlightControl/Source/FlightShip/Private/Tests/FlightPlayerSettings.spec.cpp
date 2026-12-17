#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "FlightControlParams.h"
#include "FlightPlayerSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightPlayerSettingsSpec, "FlightControl.Ship.FlightPlayerSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UFlightPlayerSettings* Settings = nullptr;

END_DEFINE_SPEC(FFlightPlayerSettingsSpec)

void FFlightPlayerSettingsSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare subsystem owned by a bare local player (a subsystem is Within = LocalPlayer, a local player Within =
		// Engine). Initialize is not called, so the spec registers no input processor (that needs a Slate application)
		// and the settings keep no save.
		ULocalPlayer* Player = NewObject<ULocalPlayer>(GEngine);
		Settings = NewObject<UFlightPlayerSettings>(Player);
	});

	AfterEach([this]()
	{
		Settings = nullptr;
	});

	It("flips the pitch with its own switch and its free look with the shared one", [this]()
	{
		FFlightControlParams C;
		Settings->SetInvertPitch(true);
		Settings->ApplyTo(C);
		TestTrue(TEXT("pitch flipped"), C.bInvertPitch);
		Settings->SetInvertFreeLook(true);
		C = FFlightControlParams();
		Settings->ApplyTo(C);
		TestTrue(TEXT("shared free-look switch"), C.bInvertFreeLookPitch);
	});

	It("scales the mouse free look and leaves the stick alone", [this]()
	{
		FFlightControlParams C;
		const FFlightControlParams Tuned;
		Settings->SetMouseSensitivityScale(2.f);
		Settings->ApplyTo(C);
		TestEqual(TEXT("mouse"), C.FreeLookSensitivity, Tuned.FreeLookSensitivity * 2.f, 1e-6f);
		TestEqual(TEXT("stick"), C.FreeLookStickRate, Tuned.FreeLookStickRate);
	});

	It("multiplies the steer exponent scale and leaves the default unchanged", [this]()
	{
		FFlightControlParams Untouched;
		Settings->ApplyTo(Untouched);
		TestEqual(TEXT("default"), Untouched.SteerExponentScale, 1.f);
		FFlightControlParams C;
		Settings->SetSteerExponentScale(0.5f);
		Settings->ApplyTo(C);
		TestEqual(TEXT("scaled"), C.SteerExponentScale, 0.5f);
		TestEqual(TEXT("mouse untouched"), C.FreeLookSensitivity, FFlightControlParams().FreeLookSensitivity);
	});

	It("clamps the steer exponent scale between 0.1 and 10", [this]()
	{
		Settings->SetSteerExponentScale(0.f);
		TestEqual(TEXT("low"), Settings->GetSteerExponentScale(), 0.1f);
		Settings->SetSteerExponentScale(50.f);
		TestEqual(TEXT("high"), Settings->GetSteerExponentScale(), 10.f);
	});

	It("clamps the mouse scale to [0.1, 10]", [this]()
	{
		Settings->SetMouseSensitivityScale(0.f);
		TestEqual(TEXT("low"), Settings->GetMouseSensitivityScale(), 0.1f);
		Settings->SetMouseSensitivityScale(50.f);
		TestEqual(TEXT("high"), Settings->GetMouseSensitivityScale(), 10.f);
	});
}

#endif
