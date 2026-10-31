#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputDeveloperSettings.h"
#include "Flight/Control/Drive/DriveControlParams.h"
#include "Flight/Control/Jet/JetControlParams.h"
#include "Flight/Control/ShipFlightParams.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Input/FlightSettingsSave.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightInputSettingsSpec, "FCS.Flight.Input.FlightInputSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UFlightInputSettings* Settings = nullptr;

END_DEFINE_SPEC(FFlightInputSettingsSpec)

void FFlightInputSettingsSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare local player: no Enhanced Input subsystem, and Initialize is never called, so no save slot is touched.
		ULocalPlayer* Player = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
		Settings = NewObject<UFlightInputSettings>(Player);
	});

	It("turns on Enhanced Input user settings for the project", [this]()
	{
		TestTrue(TEXT("bEnableUserSettings"), GetDefault<UEnhancedInputDeveloperSettings>()->bEnableUserSettings != 0);
	});

	It("starts in English with the overlay on and keyboard/mouse active", [this]()
	{
		TestTrue(TEXT("english"), Settings->GetLanguage() == EFlightLanguage::English);
		TestTrue(TEXT("overlay on"), Settings->IsKeyOverlayVisible());
		TestTrue(TEXT("keyboard/mouse"), Settings->GetActiveDevice() == EBindingDevice::KeyboardMouse);
	});

	It("changes the language and the overlay switch", [this]()
	{
		Settings->SetLanguage(EFlightLanguage::Japanese);
		TestTrue(TEXT("japanese"), Settings->GetLanguage() == EFlightLanguage::Japanese);
		Settings->SetKeyOverlayVisible(false);
		TestFalse(TEXT("overlay off"), Settings->IsKeyOverlayVisible());
	});

	It("starts with no invert switch on and changes each mode's on its own", [this]()
	{
		for (const EShipControlMode Mode : { EShipControlMode::OuterWilds, EShipControlMode::Jet, EShipControlMode::Drive })
		{
			TestFalse(*FString::Printf(TEXT("%s pitch off"), *UEnum::GetValueAsString(Mode)), Settings->IsPitchInverted(Mode));
		}
		TestFalse(TEXT("free look"), Settings->IsFreeLookInverted());
		Settings->SetPitchInverted(EShipControlMode::Jet, true);
		TestTrue(TEXT("Jet on"), Settings->IsPitchInverted(EShipControlMode::Jet));
		TestFalse(TEXT("Outer Wilds untouched"), Settings->IsPitchInverted(EShipControlMode::OuterWilds));
		TestFalse(TEXT("Drive untouched"), Settings->IsPitchInverted(EShipControlMode::Drive));
		TestFalse(TEXT("free look untouched"), Settings->IsFreeLookInverted());
		Settings->SetPitchInverted(EShipControlMode::Drive, true);
		TestTrue(TEXT("Drive on"), Settings->IsPitchInverted(EShipControlMode::Drive));
		TestFalse(TEXT("Outer Wilds still untouched"), Settings->IsPitchInverted(EShipControlMode::OuterWilds));
		Settings->SetFreeLookInverted(true);
		TestTrue(TEXT("free look on"), Settings->IsFreeLookInverted());
	});

	It("flips each mode's tuned direction with that mode's switch only", [this]()
	{
		FShipFlightParams P;
		FJetControlParams J;
		FDriveControlParams D;
		Settings->ApplyToTuning(P, J, D);
		TestFalse(TEXT("off: Outer Wilds pitch as tuned"), P.bInvertPitch);
		TestFalse(TEXT("off: Jet pitch as tuned"), J.bInvertPitch);
		TestFalse(TEXT("off: Drive pitch as tuned"), D.bInvertPitch);
		TestFalse(TEXT("off: free look as tuned"), J.bInvertFreeLookPitch);

		Settings->SetPitchInverted(EShipControlMode::Jet, true);
		P = FShipFlightParams();
		J = FJetControlParams();
		D = FDriveControlParams();
		Settings->ApplyToTuning(P, J, D);
		TestTrue(TEXT("Jet flipped"), J.bInvertPitch);
		TestFalse(TEXT("Outer Wilds as tuned"), P.bInvertPitch);
		TestFalse(TEXT("Drive as tuned"), D.bInvertPitch);

		Settings->SetPitchInverted(EShipControlMode::OuterWilds, true);
		Settings->SetPitchInverted(EShipControlMode::Drive, true);
		Settings->SetFreeLookInverted(true);
		FShipFlightParams TunedP;
		TunedP.bInvertPitch = true;
		FJetControlParams TunedJ;
		TunedJ.bInvertFreeLookPitch = true;
		FDriveControlParams TunedD;
		TunedD.bInvertPitch = true;
		Settings->ApplyToTuning(TunedP, TunedJ, TunedD);
		TestFalse(TEXT("a tuned Outer Wilds inversion is flipped back"), TunedP.bInvertPitch);
		TestFalse(TEXT("a tuned Drive inversion is flipped back"), TunedD.bInvertPitch);
		TestFalse(TEXT("a tuned free-look inversion is flipped back"), TunedJ.bInvertFreeLookPitch);
	});

	It("reads a save from before the per-mode switches as Outer Wilds and Jet inverted, Drive not", [this]()
	{
		UFlightSettingsSave* Old = NewObject<UFlightSettingsSave>();
		Old->bInvertFlightPitch = true; // what the shared "Flight pitch" switch wrote
		TestTrue(TEXT("Outer Wilds"), Old->IsPitchInverted(EShipControlMode::OuterWilds));
		TestTrue(TEXT("Jet"), Old->IsPitchInverted(EShipControlMode::Jet));
		TestFalse(TEXT("Drive"), Old->IsPitchInverted(EShipControlMode::Drive));

		UFlightSettingsSave* New = NewObject<UFlightSettingsSave>();
		New->SetPitchInverted(EShipControlMode::Drive, true);
		TestFalse(TEXT("new: Outer Wilds"), New->IsPitchInverted(EShipControlMode::OuterWilds));
		TestFalse(TEXT("new: Jet"), New->IsPitchInverted(EShipControlMode::Jet));
		TestTrue(TEXT("new: Drive"), New->IsPitchInverted(EShipControlMode::Drive));
		TestFalse(TEXT("new saves never write the shared switch"), New->bInvertFlightPitch);
	});

	It("keeps the mouse sensitivity between 0.01x and 10x, 1x by default", [this]()
	{
		TestEqual(TEXT("default"), Settings->GetMouseSensitivityScale(), 1.f);
		Settings->SetMouseSensitivityScale(2.5f, false);
		TestEqual(TEXT("set"), Settings->GetMouseSensitivityScale(), 2.5f);
		Settings->SetMouseSensitivityScale(0.f, false);
		TestEqual(TEXT("floor"), Settings->GetMouseSensitivityScale(), UFlightInputSettings::MinMouseSensitivityScale);
		Settings->SetMouseSensitivityScale(20.f, false);
		TestEqual(TEXT("ceiling"), Settings->GetMouseSensitivityScale(), UFlightInputSettings::MaxMouseSensitivityScale);
		TestEqual(TEXT("lower bound"), UFlightInputSettings::MinMouseSensitivityScale, 0.01f);
		TestEqual(TEXT("upper bound"), UFlightInputSettings::MaxMouseSensitivityScale, 10.f);
	});

	It("maps the slider logarithmically: 0.01x at the left end, 1x two thirds along, 10x at the right end", [this]()
	{
		TestEqual(TEXT("0.01x"), UFlightInputSettings::MouseSensitivityToSlider(0.01f), 0.f, 1e-6f);
		TestEqual(TEXT("1x"), UFlightInputSettings::MouseSensitivityToSlider(1.f), 2.f / 3.f, 1e-6f);
		TestEqual(TEXT("10x"), UFlightInputSettings::MouseSensitivityToSlider(10.f), 1.f, 1e-6f);
		TestEqual(TEXT("left end"), UFlightInputSettings::MouseSensitivityFromSlider(0.f), 0.01f, 1e-6f);
		TestEqual(TEXT("two thirds"), UFlightInputSettings::MouseSensitivityFromSlider(2.f / 3.f), 1.f, 1e-5f);
		TestEqual(TEXT("right end"), UFlightInputSettings::MouseSensitivityFromSlider(1.f), 10.f, 1e-4f);
		TestEqual(TEXT("middle"), UFlightInputSettings::MouseSensitivityFromSlider(0.5f), 0.316228f, 1e-5f);
		TestEqual(TEXT("past the ends"), UFlightInputSettings::MouseSensitivityFromSlider(1.5f), 10.f, 1e-4f);
		TestEqual(TEXT("out of bounds"), UFlightInputSettings::MouseSensitivityToSlider(0.f), 0.f, 1e-6f);
		for (const float Position : { 0.1f, 0.25f, 0.9f })
		{
			TestEqual(*FString::Printf(TEXT("round trip %.2f"), Position),
				UFlightInputSettings::MouseSensitivityToSlider(UFlightInputSettings::MouseSensitivityFromSlider(Position)), Position, 1e-5f);
		}
	});

	It("reads a save from before the new scale: a picked 3x is today's 1x, the untouched default today's default", [this]()
	{
		TestEqual(TEXT("a save with no version is from before"), GetDefault<UFlightSettingsSave>()->SaveVersion, 0);
		UFlightSettingsSave* Old = NewObject<UFlightSettingsSave>();
		Old->MouseSensitivityScale = 3.f;
		TestEqual(TEXT("old 3x"), Old->GetMouseSensitivityScale(), 1.f, 1e-6f);
		Old->MouseSensitivityScale = 0.3f;
		TestEqual(TEXT("old 0.3x"), Old->GetMouseSensitivityScale(), 0.1f, 1e-6f);
		Old->MouseSensitivityScale = 1.f;
		TestEqual(TEXT("old default"), Old->GetMouseSensitivityScale(), 1.f, 1e-6f);

		UFlightSettingsSave* New = NewObject<UFlightSettingsSave>();
		Settings->SetMouseSensitivityScale(3.f, false);
		Settings->WriteTo(*New);
		TestEqual(TEXT("written as the current version"), New->SaveVersion, UFlightSettingsSave::CurrentVersion);
		TestEqual(TEXT("new 3x"), New->GetMouseSensitivityScale(), 3.f, 1e-6f);
	});

	It("scales every mode's mouse sensitivity and leaves the sticks alone", [this]()
	{
		FShipFlightParams P;
		FJetControlParams J;
		FDriveControlParams D;
		const FShipFlightParams TunedP;
		const FJetControlParams TunedJ;
		Settings->SetMouseSensitivityScale(2.f, false);
		Settings->ApplyToTuning(P, J, D); // Drive aims with the Outer Wilds mouse sensitivity
		TestEqual(TEXT("Outer Wilds mouse look"), P.MouseSensitivity, TunedP.MouseSensitivity * 2.f, 1e-6f);
		TestEqual(TEXT("Jet mouse free look"), J.FreeLookSensitivity, TunedJ.FreeLookSensitivity * 2.f, 1e-6f);
		TestEqual(TEXT("Jet stick free look"), J.FreeLookStickRate, TunedJ.FreeLookStickRate);
		TestEqual(TEXT("Outer Wilds stick"), P.MaxPitchRate, TunedP.MaxPitchRate);
	});

	It("follows the device used last", [this]()
	{
		Settings->ReportInput(EKeys::Gamepad_LeftX, 0.1f);
		TestTrue(TEXT("stick noise"), Settings->GetActiveDevice() == EBindingDevice::KeyboardMouse);
		Settings->ReportInput(EKeys::Gamepad_FaceButton_Bottom, 1.f);
		TestTrue(TEXT("gamepad"), Settings->GetActiveDevice() == EBindingDevice::Gamepad);
		Settings->ReportInput(EKeys::MouseX, 10.f);
		TestTrue(TEXT("mouse"), Settings->GetActiveDevice() == EBindingDevice::KeyboardMouse);
	});

	It("falls back to the default keys when rebinding is unavailable", [this]()
	{
		TestFalse(TEXT("cannot rebind"), Settings->CanRebind());
		TestEqual(TEXT("default key"), Settings->GetKey(TEXT("Jet_Afterburner_KBM")).ToString(), EKeys::SpaceBar.ToString());
		TestFalse(TEXT("unknown mapping"), Settings->GetKey(TEXT("Nope")).IsValid());
		const TMap<FName, FKey> Keys = Settings->GetCurrentKeys();
		TestEqual(TEXT("every mapping"), Keys.Num(), BindingCatalog::Entries().Num());
		TestTrue(TEXT("all defaults"), Keys.OrderIndependentCompareEqual(BindingCatalog::DefaultKeys()));
		FName SwappedWith = TEXT("Stale");
		TestTrue(TEXT("rebind unavailable"), Settings->Rebind(TEXT("Jet_Afterburner_KBM"), EKeys::F, SwappedWith) == ERebindOutcome::Unavailable);
		TestTrue(TEXT("nothing swapped"), SwappedWith.IsNone());
		Settings->ResetMode(EShipControlMode::Jet);
		TestTrue(TEXT("no live keys"), Settings->GetLiveKeys(nullptr).IsEmpty());
	});
}

#endif
