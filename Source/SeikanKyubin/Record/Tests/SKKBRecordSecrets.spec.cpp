#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Record/SKKBRecordSecrets.h"
#include "Record/SKKBRecordSettings.h"

BEGIN_DEFINE_SPEC(FSKKBRecordSecretsSpec, "SKKB.Record.Secrets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FString RecordTempDir;

	FString MakeSecretsPath(const TCHAR* FileName) const
	{
		return FPaths::Combine(RecordTempDir, FileName);
	}

	FString WriteSecretsFile(const FString& IniText,
		FFileHelper::EEncodingOptions EncodingOptions = FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
	{
		const FString RecordPath = FPaths::Combine(RecordTempDir,
			FString::Printf(TEXT("%s.ini"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		FFileHelper::SaveStringToFile(IniText, *RecordPath, EncodingOptions);
		return RecordPath;
	}

	void ExpectProblem(const TCHAR* What, const FString& Actual, const TCHAR* Expected)
	{
		TestEqualSensitive(What, Actual, FString(Expected));
	}
END_DEFINE_SPEC(FSKKBRecordSecretsSpec)

void FSKKBRecordSecretsSpec::Define()
{
	BeforeEach([this]()
	{
		RecordTempDir = FPaths::Combine(FPaths::AutomationTransientDir(),
			FString::Printf(TEXT("SKKBRecordSecrets-%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		IFileManager::Get().MakeDirectory(*RecordTempDir, true);
	});

	AfterEach([this]()
	{
		IFileManager::Get().DeleteDirectory(*RecordTempDir, false, true);
		RecordTempDir.Reset();
	});

	Describe("Parse", [this]()
	{
		It("reads a normal file", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=Prod\nClientId=normal-id\nClientSecret=normal-secret\n");

			TestTrue(TEXT("parsed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());
			TestEqual(TEXT("environment"), static_cast<int32>(RecordSecrets.Environment),
				static_cast<int32>(ESKKBRecordEnvironment::Prod));
			TestEqualSensitive(TEXT("client id"), RecordSecrets.ClientId, FString(TEXT("normal-id")));
			TestEqualSensitive(TEXT("client secret"), RecordSecrets.ClientSecret, FString(TEXT("normal-secret")));
		});

		It("accepts a UTF-8 BOM, CRLF, spaces around the key and a quoted value", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText =
				TEXT("\uFEFF[RecordServer]\r\nEnvironment = DEV \r\nClientId=\"abc\"\r\nClientSecret= s3= \r\n");

			TestTrue(TEXT("parsed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());
			TestEqual(TEXT("environment"), static_cast<int32>(RecordSecrets.Environment),
				static_cast<int32>(ESKKBRecordEnvironment::Dev));
			TestEqualSensitive(TEXT("client id"), RecordSecrets.ClientId, FString(TEXT("abc")));
			TestEqualSensitive(TEXT("client secret keeps its inner equals"), RecordSecrets.ClientSecret, FString(TEXT("s3=")));
		});

		It("removes at most one leading U+FEFF", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("\uFEFF\uFEFF[RecordServer]\nEnvironment=dev\nClientId=a\nClientSecret=b\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("no [RecordServer] section"));
		});

		It("accepts a file separated by lone CR line breaks", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\rEnvironment=dev\rClientId=a\rClientSecret=b\r");

			TestTrue(TEXT("parsed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());
			TestEqualSensitive(TEXT("client id"), RecordSecrets.ClientId, FString(TEXT("a")));
			TestEqualSensitive(TEXT("client secret"), RecordSecrets.ClientSecret, FString(TEXT("b")));
		});

		It("keeps a leading non-breaking space in a value", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=dev\nClientId=\u00A0abc\nClientSecret=b\n");

			TestTrue(TEXT("parsed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			TestEqualSensitive(TEXT("the NBSP is not trimmed"), RecordSecrets.ClientId, FString(TEXT("\u00A0abc")));
		});

		It("skips indented comments and section headers", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("  ; note\n  # note\n  [RecordServer]\n  Environment=prod\n  ClientId=a\n  ClientSecret=b\n");

			TestTrue(TEXT("parsed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			TestEqual(TEXT("environment"), static_cast<int32>(RecordSecrets.Environment),
				static_cast<int32>(ESKKBRecordEnvironment::Prod));
			TestEqualSensitive(TEXT("client id"), RecordSecrets.ClientId, FString(TEXT("a")));
			TestEqualSensitive(TEXT("client secret"), RecordSecrets.ClientSecret, FString(TEXT("b")));
		});

		It("leaves the section at another section header", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=dev\nClientSecret=b\n[Other]\nClientId=zzz\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("ClientId is empty"));
		});

		It("keeps the last value of a repeated key", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=dev\nClientId=first\nClientId=second\nClientSecret=b\n");

			TestTrue(TEXT("parsed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			TestEqualSensitive(TEXT("client id"), RecordSecrets.ClientId, FString(TEXT("second")));
		});

		It("rejects an empty ClientId", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=dev\nClientId=\"\"\nClientSecret=b\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("ClientId is empty"));
		});

		It("rejects a file without a [RecordServer] section", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("Environment=dev\nClientId=a\nClientSecret=b\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("no [RecordServer] section"));
		});

		It("rejects an unknown environment without naming its value", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=staging\nClientId=a\nClientSecret=b\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("Environment must be dev or prod"));
			TestFalse(TEXT("the problem does not contain the value"), RecordProblem.Contains(TEXT("staging")));
		});

		It("rejects a missing environment", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nClientId=a\nClientSecret=b\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("Environment must be dev or prod"));
		});

		It("rejects an empty ClientSecret", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			const FString RecordText = TEXT("[RecordServer]\nEnvironment=dev\nClientId=a\n");

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Parse(RecordText, RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("ClientSecret is empty"));
		});
	});

	Describe("Load", [this]()
	{
		It("reports a missing file", [this]()
		{
			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;

			TestFalse(TEXT("failed"), SKKBRecordSecrets::Load(MakeSecretsPath(TEXT("missing.ini")), RecordSecrets, RecordProblem));
			ExpectProblem(TEXT("problem"), RecordProblem, TEXT("file not found"));
		});

		It("reads a real UTF-8 BOM file", [this]()
		{
			const FString RecordText = TEXT("[RecordServer]\r\nEnvironment=prod\r\nClientId=load-id\r\nClientSecret=load-secret\r\n");
			const FString RecordPath = WriteSecretsFile(RecordText, FFileHelper::EEncodingOptions::ForceUTF8);

			TArray<uint8> RecordBytes;
			if (TestTrue(TEXT("read back"), FFileHelper::LoadFileToArray(RecordBytes, *RecordPath)))
			{
				if (TestTrue(TEXT("three BOM bytes"), RecordBytes.Num() >= 3))
				{
					TestEqual(TEXT("BOM 1"), RecordBytes[0], static_cast<uint8>(0xEF));
					TestEqual(TEXT("BOM 2"), RecordBytes[1], static_cast<uint8>(0xBB));
					TestEqual(TEXT("BOM 3"), RecordBytes[2], static_cast<uint8>(0xBF));
				}
			}

			FSKKBRecordSecrets RecordSecrets;
			FString RecordProblem;
			TestTrue(TEXT("loaded"), SKKBRecordSecrets::Load(RecordPath, RecordSecrets, RecordProblem));
			TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());
			TestEqual(TEXT("environment"), static_cast<int32>(RecordSecrets.Environment),
				static_cast<int32>(ESKKBRecordEnvironment::Prod));
			TestEqualSensitive(TEXT("client id"), RecordSecrets.ClientId, FString(TEXT("load-id")));
			TestEqualSensitive(TEXT("client secret"), RecordSecrets.ClientSecret, FString(TEXT("load-secret")));
		});
	});

	It("builds the default path from the project config directory", [this]()
	{
		TestEqualSensitive(TEXT("default path"), SKKBRecordSecrets::DefaultPath(),
			FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("Secrets.ini")));
	});

	It("resolves the endpoint for each environment", [this]()
	{
		USKKBRecordSettings* RecordSettings = NewObject<USKKBRecordSettings>();
		RecordSettings->DevBaseUrl = TEXT("https://dev.example.test");
		RecordSettings->ProdBaseUrl = TEXT("https://prod.example.test");
		RecordSettings->DevCardUrlTemplate = TEXT("https://play-dev.example.test/{PLAY_CODE}");
		RecordSettings->ProdCardUrlTemplate = TEXT("https://play.example.test/{PLAY_CODE}");

		const FSKKBRecordEndpoint RecordDevEndpoint =
			SKKBRecordSecrets::ResolveEndpoint(*RecordSettings, ESKKBRecordEnvironment::Dev);
		TestEqual(TEXT("dev environment"), static_cast<int32>(RecordDevEndpoint.Environment),
			static_cast<int32>(ESKKBRecordEnvironment::Dev));
		TestEqualSensitive(TEXT("dev base url"), RecordDevEndpoint.BaseUrl, FString(TEXT("https://dev.example.test")));
		TestEqualSensitive(TEXT("dev card url"), RecordDevEndpoint.CardUrlTemplate,
			FString(TEXT("https://play-dev.example.test/{PLAY_CODE}")));

		const FSKKBRecordEndpoint RecordProdEndpoint =
			SKKBRecordSecrets::ResolveEndpoint(*RecordSettings, ESKKBRecordEnvironment::Prod);
		TestEqual(TEXT("prod environment"), static_cast<int32>(RecordProdEndpoint.Environment),
			static_cast<int32>(ESKKBRecordEnvironment::Prod));
		TestEqualSensitive(TEXT("prod base url"), RecordProdEndpoint.BaseUrl, FString(TEXT("https://prod.example.test")));
		TestEqualSensitive(TEXT("prod card url"), RecordProdEndpoint.CardUrlTemplate,
			FString(TEXT("https://play.example.test/{PLAY_CODE}")));
	});
}

#endif
