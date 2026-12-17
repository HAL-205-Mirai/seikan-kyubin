#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBRoundTimeSettingsSpec, "SKKB.GameRound.TimeSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBRoundTimeSettings* Settings = nullptr;

END_DEFINE_SPEC(FSKKBRoundTimeSettingsSpec)

void FSKKBRoundTimeSettingsSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare subsystem: Initialize is never called, so no save slot is touched.
		Settings = NewObject<USKKBRoundTimeSettings>(NewObject<UGameInstance>(GEngine));
	});

	It("starts at 3 minutes", [this]()
	{
		TestEqual(TEXT("minutes"), Settings->GetMinutes(), 3);
		TestEqual(TEXT("seconds"), Settings->GetDurationS(), 180.f);
	});

	It("maps the options 1, 3 and 5 minutes, and anything else to 3 minutes", [this]()
	{
		const int32 Offered[] = { 1, 3, 5 };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Offered); ++Index)
		{
			TestEqual(TEXT("minutes of an option"), USKKBRoundTimeSettings::MinutesForIndex(Index), Offered[Index]);
			TestEqual(TEXT("option of the minutes"), USKKBRoundTimeSettings::IndexForMinutes(Offered[Index]), Index);
		}
		TestEqual(TEXT("index below"), USKKBRoundTimeSettings::MinutesForIndex(-1), 3);
		TestEqual(TEXT("index above"), USKKBRoundTimeSettings::MinutesForIndex(3), 3);
		TestEqual(TEXT("minutes not offered"), USKKBRoundTimeSettings::IndexForMinutes(4), 1);
	});

	It("keeps the round time through a save in memory", [this]()
	{
		Settings->SetMinutes(5);
		USKKBRoundTimeSettingsSave* Save = Cast<USKKBRoundTimeSettingsSave>(UGameplayStatics::CreateSaveGameObject(USKKBRoundTimeSettingsSave::StaticClass()));
		Settings->WriteTo(*Save);
		TArray<uint8> Bytes;
		TestTrue(TEXT("saves"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
		USKKBRoundTimeSettingsSave* Loaded = Cast<USKKBRoundTimeSettingsSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (TestNotNull(TEXT("loads"), Loaded))
		{
			USKKBRoundTimeSettings* Other = NewObject<USKKBRoundTimeSettings>(Settings->GetOuter());
			Other->ReadFrom(Loaded);
			TestEqual(TEXT("version"), Loaded->Version, 1);
			TestEqual(TEXT("minutes"), Other->GetMinutes(), 5);
		}
	});

	It("takes 3 minutes for a value that is not offered and without a save", [this]()
	{
		USKKBRoundTimeSettingsSave* Save = NewObject<USKKBRoundTimeSettingsSave>();
		Save->Minutes = 0;
		Settings->SetMinutes(5);
		Settings->ReadFrom(Save);
		TestEqual(TEXT("invalid save"), Settings->GetMinutes(), 3);
		Settings->SetMinutes(5);
		Settings->ReadFrom(nullptr);
		TestEqual(TEXT("no save"), Settings->GetMinutes(), 3);
		Settings->SetMinutes(99);
		TestEqual(TEXT("invalid set"), Settings->GetMinutes(), 3);
	});

	It("uses the SKKBRound save slot", [this]()
	{
		TestEqualSensitive(TEXT("slot"), USKKBRoundTimeSettings::SaveSlot, FString(TEXT("SKKBRound")));
	});
}

#endif
