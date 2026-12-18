#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputDeveloperSettings.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Input/FlightSettingsSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightInputSettingsSpec, "SKKB.Flight.Input.FlightInputSettings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UFlightInputSettings* Settings = nullptr;

END_DEFINE_SPEC(FFlightInputSettingsSpec)

void FFlightInputSettingsSpec::Define()
{
	// A save written by UE 5.7 (++UE5+Release-5.7) with Language = Japanese and every field since removed set
	// to a non-default value (the overlay off, every invert switch on, mouse sensitivity 2.5x, SaveVersion 1).
	// The case below shows that an old save whose tags are unknown still loads.
	// SHA-1 of the 2327 save bytes: B642AC5999427EDA413170C0B41812E2F17020ED.
	const TCHAR* const RemovedFieldsSaveBase64 =
		TEXT("R1ZBUwMAAAAKAgAA+gMAAAUABwAEAEbAEQMSAAAAKytVRTUrUmVsZWFzZS01LjcAAwAAAFQAAAAi1VScvk8mqEYHIZTQgrRhLAAAAKNckWL3S44cxxIOo/ed")
		TEXT("IcgrAAAAJA1AzHtO6eCDovmbJ8DA3AAAAADkMtiwDU+JH7d+z6yiSv02CgAAAChDxuFTTSyiho5so4y9F2QAAAAAPMFeN/tI5AbwhAC1fnEqJgQAAADtaLDk")
		TEXT("6UKU9AvaMaJBu0YuKAAAAD90/M+ARLBD3xSRk3MgHRclAAAAtUkrsOlEILu3MgSjYAPkUgMAAABcEOSktUmhWcRAxafu335UAAAAAMkxyDncR+ZaF5xEmnyO")
		TEXT("HD4AAAAAMxvweJhP6uvqhLS5olq5zBQAAAAPODFm4ENNLSfPCYBaqVZpAAAAAJ+L+BL8SnWIDNl8pim9OjgxAAAATOdaexBMcNKYV1ipWiohCw0AAAAYaSnX")
		TEXT("3UvWHahk4p2EOME8AwAAAHhSocL+Sue//5AXbFX3HVMBAAAA1KOsbsFM7EDti4a3xY9CCQMAAADddeUpJ0aj4HbSEJ3q3CwjEQAAAF2mQ69HSdN/jj5zmAW7")
		TEXT("wdkPAAAA7Gwma49Lxx7Z5AujB/xCCQEAAABhPfcN6kc/oumJJ7eaSUEMAQAAAIYYHWCET2Ss3tMWqtbH6g3hAAAAWyy8jeBDp1S7/GinYJCifQgAAAC3Bkxb")
		TEXT("+EpjJHC/W4Dd0PXNDwAAAGhjCOdYTCNrcBs5hJFeJhYRAAAA1rz/nVgBT0mCEiHiiKiSPAsAAACs0K7yb0H+mn+qZIb81ib6AQAAAAsfTxelRca06C4/sX2R")
		TEXT("+9AKAAAAg0r5NWxAWOL1CRijfCQQlikAAABuwY+24kIbi1whU7T+RIgFAQAAAAaF4bLCz3NCu/ROpQe6i3UBAAAANon1ZLpCG/2Jcpa6TvrQ1QEAAACB1X1p")
		TEXT("q0FP5uxRSqootre+eQAAAEJem9hGTb0kqKwShHkXZN89AAAAUl3aWUhJMhJ4WXi4i+m4cAkAAAAn2A5vlUgJpo2ZkZykDhiQAgAAAOOL1TCCQuqVWbHjpmqw")
		TEXT("69gBAAAA555/cTpJsOkykbOIB4E4GxYAAACqHB7iXkJHr9Rqv4m7qERMAAAAAH4VShOjSeLVPIROjTGe/pgDAAAA/AnEaIZIlXDSrGOJg1GGxAMAAAAuIBOV")
		TEXT("ebKh67rlf/Hyw5CrBAAAALPcfY67R9qAokbTn/ZNmJMBAAAAQ4xzkpxNiCm+mz2awJ//bgMAAACWUZar/AjYRY0i17eeVq14AQAAAM2wisveS4znkxNiqGLv")
		TEXT("6RQAAAAA8gpo+6NL71m1Gai6PUTIcwIAAACRhuCvUkkNOjtnc7YeLfJ8AgAAAL39tS4QTawBj/M2gdqlkzMFAAAATzWdUC9J5vayhUmnHGM8BwAAAADqt2Kk")
		TEXT("Ok6Z9B/swZmy4SSCBAAAABlNDENwSVRxaZtph+WwkN8PAAAAvTL+qhRMlVMlXmq23dEyEAEAAAB4VjQSeFY0EnhWNBJ4VjQSBQAAAI7hryNYTuFMUsJhjbe+")
		TEXT("U7kLAAAAHBvjtuwRn9KFn36F4nCZbwEAAABA61ZK3BH1EH4005LnasmyAwAAAIqZF4TsQ8C7GdGzgSInLQcTAAAAAEqK15dGWOi1Gai6tEZ9SBIAAACG+HlV")
		TEXT("H0w6k3sIuoMvuWFjAgAAAFK+L2ELQFPakU8NkXyFsZ8BAAAAAVPSefhBr0fnEM+tFlxBlwIAAAA2eiOkyUHqyvgYoo/zG2hYBQAAAHU/ToBJS4hwBozWpNy2")
		TEXT("fjwFAAAA9EjQHmhMLi+kU9CJLRCP8QEAAAApI6V2tUUjCUHYrpjYai/PBQAAAAdpvF+uQMhVhPFnjj/x/14BAAAA83q7JINPRlbCLS8f/5atSQUAAAD6evX8")
		TEXT("g0J2UFjmqbkyLaD/XQAAAOejBGNZT1kAvSH8jE79IXcAAAAADrdQmRdOGrQN+sy71n+BVwEAAACblUnc503AU4jqVpE5XXxeEwAAAPsMgqdZQ6cgFCxUjFDP")
		TEXT("I5YoAAAARy6dtgNAqOKkGHe/mdjEkgEAAABiAyfBHwojqzbHHsurXydxAQAAAO0KMRFhTVUuo5pnrywIocURAAAAquHtk3VzyhAoivlNoFexSQ4AAAAxE+Io")
		TEXT("I0cfUGT6EIEe2hDqEgAAAN7wxGA0TCaLAXKTqswJ/10BAAAAJ8ImVLJFMUsf7ZubJrF/MgEAAAB4u9/25KBQu024GEAjr8tgCwAAAJi9552yRdRnc50OjGfj")
		TEXT("4f0AAAAATnzngqVDIzPFE2u08w0xlwAAAAAoAAAAL1NjcmlwdC9TZWlrYW5LeXViaW4uRmxpZ2h0U2V0dGluZ3NTYXZlAAAMAAAAU2F2ZVZlcnNpb24ADAAA")
		TEXT("AEludFByb3BlcnR5AAAAAAAEAAAAAAEAAAAJAAAATGFuZ3VhZ2UADQAAAEVudW1Qcm9wZXJ0eQACAAAAEAAAAEVGbGlnaHRMYW5ndWFnZQABAAAAFQAAAC9T")
		TEXT("Y3JpcHQvU2Vpa2FuS3l1YmluAAAAAAANAAAAQnl0ZVByb3BlcnR5AAAAAAAeAAAAABoAAABFRmxpZ2h0TGFuZ3VhZ2U6OkphcGFuZXNlABAAAABiU2hvd0tl")
		TEXT("eU92ZXJsYXkADQAAAEJvb2xQcm9wZXJ0eQAAAAAAAAAAAAATAAAAYkludmVydEZsaWdodFBpdGNoAA0AAABCb29sUHJvcGVydHkAAAAAAAAAAAAQFwAAAGJJ")
		TEXT("bnZlcnRPdXRlcldpbGRzUGl0Y2gADQAAAEJvb2xQcm9wZXJ0eQAAAAAAAAAAABAQAAAAYkludmVydEpldFBpdGNoAA0AAABCb29sUHJvcGVydHkAAAAAAAAA")
		TEXT("AAAQEgAAAGJJbnZlcnREcml2ZVBpdGNoAA0AAABCb29sUHJvcGVydHkAAAAAAAAAAAAQEAAAAGJJbnZlcnRGcmVlTG9vawANAAAAQm9vbFByb3BlcnR5AAAA")
		TEXT("AAAAAAAAEBYAAABNb3VzZVNlbnNpdGl2aXR5U2NhbGUADgAAAEZsb2F0UHJvcGVydHkAAAAAAAQAAAAAAAAgQAUAAABOb25lAAAAAAA=");

	BeforeEach([this]()
	{
		// A bare local player: no Enhanced Input subsystem, and Initialize is never called, so no save slot is touched.
		ULocalPlayer* Player = NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass());
		Settings = NewObject<UFlightInputSettings>(Player);
	});

	It("loads an old save with the inversion off", [this, RemovedFieldsSaveBase64]()
	{
		TArray<uint8> Bytes;
		TestTrue(TEXT("the fixture decodes"), FBase64::Decode(FString(RemovedFieldsSaveBase64), Bytes));
		UFlightSettingsSave* Save = Cast<UFlightSettingsSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (TestNotNull(TEXT("the save loads"), Save))
		{
			TestFalse(TEXT("inversion off"), Save->bInvertPitch);
			TestEqual(TEXT("an old save has no sensitivity tag"), Save->StickSensitivity, UFlightInputSettings::DefaultStickSensitivity);
			Settings->ReadFrom(Save);
			TestEqual(TEXT("loads the default level"), Settings->GetStickSensitivity(), 5);
		}
	});

	It("does not invert the pitch by default", [this]()
	{
		TestFalse(TEXT("inverted"), Settings->IsPitchInverted());
	});

	It("changes the inversion and writes it", [this]()
	{
		Settings->SetInvertPitch(true);
		TestTrue(TEXT("inverted"), Settings->IsPitchInverted());
		UFlightSettingsSave* Save = NewObject<UFlightSettingsSave>();
		Settings->WriteTo(*Save);
		TestTrue(TEXT("written"), Save->bInvertPitch);
		TestEqual(TEXT("version"), Save->SaveVersion, 3);
	});

	It("keeps the inversion through a save in memory", [this]()
	{
		Settings->SetInvertPitch(true);
		UFlightSettingsSave* Save = Cast<UFlightSettingsSave>(UGameplayStatics::CreateSaveGameObject(UFlightSettingsSave::StaticClass()));
		Settings->WriteTo(*Save);
		TArray<uint8> Bytes;
		TestTrue(TEXT("saves"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
		UFlightSettingsSave* Loaded = Cast<UFlightSettingsSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (TestNotNull(TEXT("loads"), Loaded))
		{
			TestTrue(TEXT("inverted"), Loaded->bInvertPitch);
		}
	});

	It("defaults the stick sensitivity to 5 and clamps it to 1..10", [this]()
	{
		TestEqual(TEXT("default"), Settings->GetStickSensitivity(), 5);
		Settings->SetStickSensitivity(0);
		TestEqual(TEXT("low"), Settings->GetStickSensitivity(), 1);
		Settings->SetStickSensitivity(11);
		TestEqual(TEXT("high"), Settings->GetStickSensitivity(), 10);
	});

	It("keeps the stick sensitivity through a save in memory", [this]()
	{
		Settings->SetStickSensitivity(8);
		UFlightSettingsSave* Save = Cast<UFlightSettingsSave>(UGameplayStatics::CreateSaveGameObject(UFlightSettingsSave::StaticClass()));
		Settings->WriteTo(*Save);
		TArray<uint8> Bytes;
		TestTrue(TEXT("saves"), UGameplayStatics::SaveGameToMemory(Save, Bytes));
		UFlightSettingsSave* Loaded = Cast<UFlightSettingsSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
		if (TestNotNull(TEXT("loads"), Loaded))
		{
			TestEqual(TEXT("level"), Loaded->StickSensitivity, 8);
		}
	});

	It("clamps a saved sensitivity on load", [this]()
	{
		UFlightSettingsSave* Save = NewObject<UFlightSettingsSave>();
		Save->StickSensitivity = 99;
		Settings->ReadFrom(Save);
		TestEqual(TEXT("high"), Settings->GetStickSensitivity(), 10);
		Save->StickSensitivity = -3;
		Settings->ReadFrom(Save);
		TestEqual(TEXT("low"), Settings->GetStickSensitivity(), 1);
		Settings->ReadFrom(nullptr);
		TestEqual(TEXT("no save"), Settings->GetStickSensitivity(), 5);
	});

	It("maps level 5 to the tuned exponent and a higher level to a smaller one", [this]()
	{
		TestEqual(TEXT("level 5"), UFlightInputSettings::SteerExponentScaleFor(5), 1.f, 1e-6f);
		TestTrue(TEXT("level 10 is smaller"), UFlightInputSettings::SteerExponentScaleFor(10) < 1.f);
		TestTrue(TEXT("level 1 is larger"), UFlightInputSettings::SteerExponentScaleFor(1) > 1.f);
		TestEqual(TEXT("level 10"), UFlightInputSettings::SteerExponentScaleFor(10), 0.5f, 1e-6f);
	});

	It("writes the current version", [this]()
	{
		UFlightSettingsSave* Save = NewObject<UFlightSettingsSave>();
		Settings->WriteTo(*Save);
		TestEqual(TEXT("version"), Save->SaveVersion, UFlightSettingsSave::CurrentVersion);
	});

	It("turns on Enhanced Input user settings for the project", [this]()
	{
		TestTrue(TEXT("bEnableUserSettings"), GetDefault<UEnhancedInputDeveloperSettings>()->bEnableUserSettings != 0);
	});
}

#endif
