#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/ConfigCacheIni.h"
#include "Record/SKKBRecordSettings.h"
#include "Record/SKKBRecordTypes.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "UObject/UnrealType.h"

BEGIN_DEFINE_SPEC(FSKKBRecordSettingsSpec, "SKKB.Record.Settings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBRecordSettingsSpec)

void FSKKBRecordSettingsSpec::Define()
{
	It("pins the project defaults", [this]()
	{
		const USKKBRecordSettings* RecordSettings = GetDefault<USKKBRecordSettings>();

		TestEqualSensitive(TEXT("DevBaseUrl"), RecordSettings->DevBaseUrl,
			FString(TEXT("https://ranking-dev.seikan-kyubin.top")));
		TestEqualSensitive(TEXT("ProdBaseUrl"), RecordSettings->ProdBaseUrl,
			FString(TEXT("https://ranking.seikan-kyubin.top")));
		TestEqualSensitive(TEXT("DevCardUrlTemplate"), RecordSettings->DevCardUrlTemplate,
			FString(TEXT("https://play-dev.seikan-kyubin.top/{PLAY_CODE}")));
		TestEqualSensitive(TEXT("ProdCardUrlTemplate"), RecordSettings->ProdCardUrlTemplate,
			FString(TEXT("https://play.seikan-kyubin.top/{PLAY_CODE}")));
		TestEqualSensitive(TEXT("MachinePrefix"), RecordSettings->MachinePrefix, FString(TEXT("X")));
		TestEqual(TEXT("ProbeIntervalS"), RecordSettings->ProbeIntervalS, 30.f, 1e-6f);
		TestEqual(TEXT("ProbeTimeoutS"), RecordSettings->ProbeTimeoutS, 5.f, 1e-6f);
		TestEqual(TEXT("SubmitAttemptTimeoutS"), RecordSettings->SubmitAttemptTimeoutS, 10.f, 1e-6f);
		TestEqual(TEXT("SubmitRetries"), RecordSettings->SubmitRetries, 2);
		TestEqual(TEXT("SubmitRetryDelayS"), RecordSettings->SubmitRetryDelayS, 1.f, 1e-6f);
		TestEqual(TEXT("SubmitDeadlineS"), RecordSettings->SubmitDeadlineS, 15.f, 1e-6f);
		TestEqual(TEXT("RoundViewName"), RecordSettings->RoundViewName, FName(TEXT("gameplay")));
	});

	It("marks every field as config", [this]()
	{
		const UClass* RecordClass = GetDefault<USKKBRecordSettings>()->GetClass();
		int32 RecordConfigProperties = 0;
		for (TFieldIterator<FProperty> RecordPropertyIt(RecordClass); RecordPropertyIt; ++RecordPropertyIt)
		{
			FProperty* RecordProperty = *RecordPropertyIt;
			++RecordConfigProperties;
			TestTrue(*FString::Printf(TEXT("%s is CPF_Config"), *RecordProperty->GetName()),
				RecordProperty->HasAnyPropertyFlags(CPF_Config));
		}
		TestEqual(TEXT("the settings class has twelve fields"), RecordConfigProperties, 12);
	});

	It("reads DevBaseUrl from DefaultGame.ini", [this]()
	{
		FString RecordDevBaseUrl;
		const bool bRecordFound = GConfig->GetString(TEXT("/Script/SeikanKyubin.SKKBRecordSettings"),
			TEXT("DevBaseUrl"), RecordDevBaseUrl, GGameIni);
		TestTrue(TEXT("the section and key exist"), bRecordFound);
		TestEqualSensitive(TEXT("DevBaseUrl"), RecordDevBaseUrl, GetDefault<USKKBRecordSettings>()->DevBaseUrl);
	});

	It("captures LogSKKBRecord with its real verbosity", [this]()
	{
		// The declaration matches one Error and one Warning line; it cannot tell the two levels apart, so the
		// capture below asserts the level. The capture stands in for GWarn, in front of the automation message
		// filter, which would lower both expected lines to Verbose before a device on GLog could see them.
		FFeedbackContext* const RecordWarnBefore = GWarn;
		AddExpectedErrorPlain(TEXT("capture-probe"), EAutomationExpectedErrorFlags::Contains, 2);
		{
			FSKKBRecordLogCapture RecordCapture;
			TestTrue(TEXT("the tap stands in for GWarn"), GWarn == &GetSKKBRecordLogTap());

			UE_LOG(LogSKKBRecord, Error, TEXT("capture-probe error"));
			UE_LOG(LogSKKBRecord, Warning, TEXT("capture-probe warning"));

			TestEqual(TEXT("one error line"), RecordCapture.Count(ELogVerbosity::Error, TEXT("capture-probe")), 1);
			TestEqual(TEXT("one warning line"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("capture-probe")), 1);
			TestEqual(TEXT("no log-level line"), RecordCapture.Count(ELogVerbosity::Log, TEXT("capture-probe")), 0);
			TestEqual(TEXT("a fragment that is not there"), RecordCapture.Count(ELogVerbosity::Error, TEXT("capture-probe-missing")), 0);
			TestEqual(TEXT("a case-only mismatch is not counted"),
				RecordCapture.Count(ELogVerbosity::Error, TEXT("CAPTURE-PROBE")), 0);
		}
		TestTrue(TEXT("GWarn is the pointer from before the capture"), GWarn == RecordWarnBefore);

		// A destroyed capture stops recording. The probe is a Warning so it really goes through GWarn; it must not
		// reach the new capture.
		AddExpectedErrorPlain(TEXT("late-probe"), EAutomationExpectedErrorFlags::Contains, 1);
		UE_LOG(LogSKKBRecord, Warning, TEXT("late-probe after the first capture"));
		FSKKBRecordLogCapture RecordLateCapture;
		TestEqual(TEXT("the new capture did not replay the old error lines"),
			RecordLateCapture.Count(ELogVerbosity::Error, TEXT("capture-probe")), 0);
		TestEqual(TEXT("the new capture did not replay the old warning lines"),
			RecordLateCapture.Count(ELogVerbosity::Warning, TEXT("capture-probe")), 0);
		TestEqual(TEXT("the late warning was not counted"),
			RecordLateCapture.Count(ELogVerbosity::Warning, TEXT("late-probe")), 0);
	});

	It("captures structured records at their real verbosity", [this]()
	{
		AddExpectedErrorPlain(TEXT("structured-probe"), EAutomationExpectedErrorFlags::Contains, 1);
		FSKKBRecordLogCapture RecordCapture;
		UE_LOGFMT(LogSKKBRecord, Warning, "structured-probe {Value}", 1);

		TestEqual(TEXT("one warning record"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("structured-probe")), 1);
		TestEqual(TEXT("no error record"), RecordCapture.Count(ELogVerbosity::Error, TEXT("structured-probe")), 0);
	});
}

#endif
