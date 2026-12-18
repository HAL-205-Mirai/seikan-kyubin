#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightGraphicsSettingsSpec, "SKKB.Flight.Graphics.FlightGraphicsSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UFlightGraphicsSettings* Settings = nullptr;

END_DEFINE_SPEC(FFlightGraphicsSettingsSpec)

void FFlightGraphicsSettingsSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare subsystem: Initialize is never called, so no save slot and no engine setting is touched.
		Settings = NewObject<UFlightGraphicsSettings>(NewObject<UGameInstance>(GEngine));
	});

	It("uses the SKKBGraphics save slot", [this]()
	{
		TestEqualSensitive(TEXT("slot"), UFlightGraphicsSettings::GraphicsSaveSlot, FString(TEXT("SKKBGraphics")));
	});

	It("starts on Auto, 60 fps, vertical sync on and motion blur on", [this]()
	{
		TestEqual(TEXT("preset"), Settings->GetPreset(), EFlightGraphicsPreset::Auto);
		TestEqual(TEXT("frame limit"), Settings->GetFrameLimit(), 60);
		TestTrue(TEXT("vsync"), Settings->IsVSyncEnabled());
		TestTrue(TEXT("motion blur"), Settings->IsMotionBlurEnabled());
	});

	It("changes each value", [this]()
	{
		TestTrue(TEXT("preset accepted"), Settings->SetPreset(EFlightGraphicsPreset::Low));
		Settings->SetFrameLimit(0);
		Settings->SetVSyncEnabled(false);
		Settings->SetMotionBlurEnabled(false);
		TestEqual(TEXT("preset"), Settings->GetPreset(), EFlightGraphicsPreset::Low);
		TestEqual(TEXT("frame limit"), Settings->GetFrameLimit(), 0);
		TestFalse(TEXT("vsync"), Settings->IsVSyncEnabled());
		TestFalse(TEXT("motion blur"), Settings->IsMotionBlurEnabled());
	});

	It("ignores a frame limit that is not offered", [this]()
	{
		Settings->SetFrameLimit(120);
		Settings->SetFrameLimit(45);
		TestEqual(TEXT("frame limit"), Settings->GetFrameLimit(), 120);
	});

	It("keeps every value through a save in memory", [this]()
	{
		Settings->SetPreset(EFlightGraphicsPreset::High);
		Settings->SetFrameLimit(30);
		Settings->SetVSyncEnabled(false);
		Settings->SetMotionBlurEnabled(false);
		UFlightGraphicsSettingsSave* Save = Cast<UFlightGraphicsSettingsSave>(UGameplayStatics::CreateSaveGameObject(UFlightGraphicsSettingsSave::StaticClass()));
		Settings->WriteTo(*Save);
		TArray<uint8> Bytes;
		TestTrue(TEXT("saves"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
		UFlightGraphicsSettingsSave* Loaded = Cast<UFlightGraphicsSettingsSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (TestNotNull(TEXT("loads"), Loaded))
		{
			UFlightGraphicsSettings* Other = NewObject<UFlightGraphicsSettings>(Settings->GetOuter());
			Other->ReadFrom(Loaded);
			TestEqual(TEXT("version"), Loaded->Version, UFlightGraphicsSettingsSave::CurrentVersion);
			TestEqual(TEXT("preset"), Other->GetPreset(), EFlightGraphicsPreset::High);
			TestEqual(TEXT("frame limit"), Other->GetFrameLimit(), 30);
			TestFalse(TEXT("vsync"), Other->IsVSyncEnabled());
			TestFalse(TEXT("motion blur"), Other->IsMotionBlurEnabled());
		}
	});

	It("loads the preset of a version 1 save and the defaults for the rest", [this]()
	{
		// A version 1 save holds the preset only: the other fields keep their constructor defaults when it loads.
		UFlightGraphicsSettingsSave* Old = NewObject<UFlightGraphicsSettingsSave>();
		Old->Version = 1;
		Old->Preset = EFlightGraphicsPreset::Medium;
		Settings->ReadFrom(Old);
		TestEqual(TEXT("preset"), Settings->GetPreset(), EFlightGraphicsPreset::Medium);
		TestEqual(TEXT("frame limit"), Settings->GetFrameLimit(), 60);
		TestTrue(TEXT("vsync"), Settings->IsVSyncEnabled());
		TestTrue(TEXT("motion blur"), Settings->IsMotionBlurEnabled());
	});

	It("loads an invalid frame limit as 60, an unknown version as the defaults and no save as the defaults", [this]()
	{
		UFlightGraphicsSettingsSave* Save = NewObject<UFlightGraphicsSettingsSave>();
		Save->Preset = EFlightGraphicsPreset::Low;
		Save->FrameLimit = 144;
		Settings->ReadFrom(Save);
		TestEqual(TEXT("invalid limit"), Settings->GetFrameLimit(), 60);
		TestEqual(TEXT("its preset stays"), Settings->GetPreset(), EFlightGraphicsPreset::Low);
		Save->Version = 99;
		Settings->ReadFrom(Save);
		TestEqual(TEXT("unknown version"), Settings->GetPreset(), EFlightGraphicsPreset::Auto);
		Save->Version = UFlightGraphicsSettingsSave::CurrentVersion;
		Save->Preset = static_cast<EFlightGraphicsPreset>(200);
		Settings->ReadFrom(Save);
		TestEqual(TEXT("invalid preset"), Settings->GetPreset(), EFlightGraphicsPreset::Auto);
		Settings->SetFrameLimit(120);
		Settings->ReadFrom(nullptr);
		TestEqual(TEXT("no save"), Settings->GetFrameLimit(), 60);
	});

	It("resolves the Auto preset from the video memory", [this]()
	{
		TestEqual(TEXT("unknown"), UFlightGraphicsSettings::ResolveAutoPreset(-1), EFlightGraphicsPreset::Medium);
		TestEqual(TEXT("4 GB"), UFlightGraphicsSettings::ResolveAutoPreset(4096), EFlightGraphicsPreset::Low);
		TestEqual(TEXT("6 GB"), UFlightGraphicsSettings::ResolveAutoPreset(6144), EFlightGraphicsPreset::Medium);
		TestEqual(TEXT("8 GB"), UFlightGraphicsSettings::ResolveAutoPreset(8192), EFlightGraphicsPreset::High);
	});
}

#endif
