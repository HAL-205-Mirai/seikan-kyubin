#include "Misc/AutomationTest.h"
#include "Audio/SKKBAudioSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBAudioSettingsSpec, "SKKB.Audio.Settings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBAudioSettings* Settings = nullptr;

END_DEFINE_SPEC(FSKKBAudioSettingsSpec)

void FSKKBAudioSettingsSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare subsystem: Initialize is never called, so no save slot is touched and no audio device either.
		Settings = NewObject<USKKBAudioSettings>(NewObject<UGameInstance>(GEngine));
	});

	It("starts at master 100, music 80 and effects 100", [this]()
	{
		TestEqual(TEXT("master"), Settings->GetMasterVolume(), 100);
		TestEqual(TEXT("bgm"), Settings->GetBgmVolume(), 80);
		TestEqual(TEXT("sfx"), Settings->GetSfxVolume(), 100);
	});

	It("multiplies the master and the channel into a class volume from 0 to 1", [this]()
	{
		TestEqual(TEXT("default music"), USKKBAudioSettings::ClassVolume(100, 80), 0.8f, 1e-6f);
		TestEqual(TEXT("half and half"), USKKBAudioSettings::ClassVolume(50, 50), 0.25f, 1e-6f);
		TestEqual(TEXT("master muted"), USKKBAudioSettings::ClassVolume(0, 100), 0.f, 1e-6f);
		TestEqual(TEXT("above the range"), USKKBAudioSettings::ClassVolume(300, 100), 1.f, 1e-6f);
	});

	It("clamps each setter to 0..100", [this]()
	{
		Settings->SetMasterVolume(-5);
		Settings->SetBgmVolume(250);
		Settings->SetSfxVolume(40);
		TestEqual(TEXT("master"), Settings->GetMasterVolume(), 0);
		TestEqual(TEXT("bgm"), Settings->GetBgmVolume(), 100);
		TestEqual(TEXT("sfx"), Settings->GetSfxVolume(), 40);
	});

	It("keeps the volumes through a save in memory", [this]()
	{
		Settings->SetMasterVolume(30);
		Settings->SetBgmVolume(60);
		Settings->SetSfxVolume(90);
		USKKBAudioSettingsSave* Save = Cast<USKKBAudioSettingsSave>(UGameplayStatics::CreateSaveGameObject(USKKBAudioSettingsSave::StaticClass()));
		Settings->WriteTo(*Save);
		TArray<uint8> Bytes;
		TestTrue(TEXT("saves"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
		USKKBAudioSettingsSave* Loaded = Cast<USKKBAudioSettingsSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (TestNotNull(TEXT("loads"), Loaded))
		{
			USKKBAudioSettings* Other = NewObject<USKKBAudioSettings>(Settings->GetOuter());
			Other->ReadFrom(Loaded);
			TestEqual(TEXT("version"), Loaded->Version, 1);
			TestEqual(TEXT("master"), Other->GetMasterVolume(), 30);
			TestEqual(TEXT("bgm"), Other->GetBgmVolume(), 60);
			TestEqual(TEXT("sfx"), Other->GetSfxVolume(), 90);
		}
	});

	It("clamps a saved value on load and takes the defaults without a save", [this]()
	{
		USKKBAudioSettingsSave* Save = NewObject<USKKBAudioSettingsSave>();
		Save->MasterVolume = 400;
		Save->BgmVolume = -1;
		Settings->ReadFrom(Save);
		TestEqual(TEXT("master"), Settings->GetMasterVolume(), 100);
		TestEqual(TEXT("bgm"), Settings->GetBgmVolume(), 0);
		Settings->ReadFrom(nullptr);
		TestEqual(TEXT("default bgm"), Settings->GetBgmVolume(), 80);
	});

	It("uses the SKKBAudio save slot", [this]()
	{
		TestEqualSensitive(TEXT("slot"), USKKBAudioSettings::SaveSlot, FString(TEXT("SKKBAudio")));
	});
}

#endif
