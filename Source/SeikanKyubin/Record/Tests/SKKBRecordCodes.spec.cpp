#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Math/RandomStream.h"
#include "Record/SKKBRecordCodes.h"

BEGIN_DEFINE_SPEC(FSKKBRecordCodesSpec, "SKKB.Record.Codes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBRecordCodesSpec)

void FSKKBRecordCodesSpec::Define()
{
	It("draws valid codes from every position", [this]()
	{
		FRandomStream RecordRandom(20260702);
		// Every generated position must actually vary; a constant generator would still pass a format check.
		TSet<TCHAR> RecordPositionChars[5];
		for (int32 RecordIndex = 0; RecordIndex < 1000; ++RecordIndex)
		{
			const FString RecordCode = SKKBRecordCodes::MakeVenueCode(TEXT('Y'), RecordRandom);
			if (!TestEqual(*FString::Printf(TEXT("code %d has six characters"), RecordIndex), RecordCode.Len(), 6))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("code %s passes the server pattern"), *RecordCode),
				SKKBRecordCodes::IsValidVenueCode(RecordCode));
			TestTrue(*FString::Printf(TEXT("code %s starts with Y"), *RecordCode), RecordCode[0] == TEXT('Y'));
			TestTrue(*FString::Printf(TEXT("code %s has a digit at 1"), *RecordCode),
				FCString::Strchr(TEXT("23456789"), RecordCode[1]) != nullptr);
			TestTrue(*FString::Printf(TEXT("code %s has a digit at 3"), *RecordCode),
				FCString::Strchr(TEXT("23456789"), RecordCode[3]) != nullptr);
			TestTrue(*FString::Printf(TEXT("code %s has a digit at 5"), *RecordCode),
				FCString::Strchr(TEXT("23456789"), RecordCode[5]) != nullptr);
			for (int32 RecordPosition = 1; RecordPosition < 6; ++RecordPosition)
			{
				RecordPositionChars[RecordPosition - 1].Add(RecordCode[RecordPosition]);
			}
		}
		for (int32 RecordPosition = 1; RecordPosition < 6; ++RecordPosition)
		{
			TestTrue(*FString::Printf(TEXT("position %d varies"), RecordPosition),
				RecordPositionChars[RecordPosition - 1].Num() > 3);
		}
	});

	It("matches the server pattern", [this]()
	{
		TestTrue(TEXT("X2A3B4"), SKKBRecordCodes::IsValidVenueCode(TEXT("X2A3B4")));
		TestTrue(TEXT("Y9Z8W7"), SKKBRecordCodes::IsValidVenueCode(TEXT("Y9Z8W7")));
		TestFalse(TEXT("A2B3C4 has the wrong prefix"), SKKBRecordCodes::IsValidVenueCode(TEXT("A2B3C4")));
		TestFalse(TEXT("X2I3B4 uses the excluded letter I"), SKKBRecordCodes::IsValidVenueCode(TEXT("X2I3B4")));
		TestFalse(TEXT("X2L3B4 uses the excluded letter L"), SKKBRecordCodes::IsValidVenueCode(TEXT("X2L3B4")));
		TestFalse(TEXT("X2A3B is short"), SKKBRecordCodes::IsValidVenueCode(TEXT("X2A3B")));
		TestFalse(TEXT("2X3A4B starts with a digit"), SKKBRecordCodes::IsValidVenueCode(TEXT("2X3A4B")));
		TestFalse(TEXT("x2a3b4 is lower case"), SKKBRecordCodes::IsValidVenueCode(TEXT("x2a3b4")));
	});

	It("retries a code that was already issued", [this]()
	{
		FRandomStream RecordFirstSeed(777);
		const FString RecordFirstCode = SKKBRecordCodes::MakeVenueCode(TEXT('Y'), RecordFirstSeed);
		TestTrue(TEXT("the first code is valid"), SKKBRecordCodes::IsValidVenueCode(RecordFirstCode));

		TSet<FString> RecordIssued;
		RecordIssued.Add(RecordFirstCode);
		FRandomStream RecordSecondSeed(777);
		const FString RecordSecondCode = SKKBRecordCodes::IssueVenueCode(TEXT('Y'), RecordIssued, RecordSecondSeed);
		TestTrue(TEXT("the issued code is valid"), SKKBRecordCodes::IsValidVenueCode(RecordSecondCode));
		TestFalse(TEXT("the issued code differs from the taken one"), RecordSecondCode == RecordFirstCode);

		// The same seed draws the taken code first; one try may not get past it.
		FRandomStream RecordSingleSeed(777);
		const FString RecordSingleCode = SKKBRecordCodes::IssueVenueCode(TEXT('Y'), RecordIssued, RecordSingleSeed, 1);
		TestTrue(TEXT("one try that collides returns empty"), RecordSingleCode.IsEmpty());
	});

	It("resolves the machine prefix from arguments", [this]()
	{
		FString RecordProblem;

		TArray<FString> RecordArgs;
		RecordArgs.Add(TEXT("-SKKBMachine=Y"));
		TCHAR RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("the switch wins over the config"), RecordPrefix == TEXT('Y'));
		TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());

		RecordArgs.Reset();
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("y"), RecordProblem);
		TestTrue(TEXT("the config value is accepted in lower case"), RecordPrefix == TEXT('Y'));
		TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());

		RecordArgs.Add(TEXT("-SKKBMachine=Z"));
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("an invalid switch value falls back to X"), RecordPrefix == TEXT('X'));
		TestFalse(TEXT("the invalid switch value is reported"), RecordProblem.IsEmpty());

		RecordArgs.Reset();
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT(""), RecordProblem);
		TestTrue(TEXT("an empty config falls back to X"), RecordPrefix == TEXT('X'));
		TestFalse(TEXT("the empty config problem is reported"), RecordProblem.IsEmpty());

		RecordArgs.Add(TEXT("-skkbmachine=y"));
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("the switch is case insensitive"), RecordPrefix == TEXT('Y'));
		TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());
	});

	It("matches only a whole machine switch argument", [this]()
	{
		FString RecordProblem;

		// A switch that is only a suffix of another argument is ignored.
		TArray<FString> RecordArgs;
		RecordArgs.Add(TEXT("-Other=SKKBMachine=Y"));
		TCHAR RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("a lookalike argument does not set the prefix"), RecordPrefix == TEXT('X'));
		TestTrue(TEXT("no problem, the config is valid"), RecordProblem.IsEmpty());

		// Win64 parses -Other="label \" -SKKBMachine=Y suffix" -SKKBMachine=X into an argument that holds a
		// literal quote, followed by the genuine switch. The invalid config proves the genuine switch was used.
		RecordArgs.Reset();
		RecordArgs.Add(TEXT("-Other=label \" -SKKBMachine=Y suffix"));
		RecordArgs.Add(TEXT("-SKKBMachine=X"));
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("Z"), RecordProblem);
		TestTrue(TEXT("a switch after an argument with a literal quote wins"), RecordPrefix == TEXT('X'));
		TestTrue(TEXT("no problem, the genuine switch was found"), RecordProblem.IsEmpty());

		// A literal quote in an earlier argument must not absorb the genuine switch that follows.
		RecordArgs.Reset();
		RecordArgs.Add(TEXT("-Other=label\"suffix"));
		RecordArgs.Add(TEXT("-SKKBMachine=Y"));
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("a literal quote does not hide the switch"), RecordPrefix == TEXT('Y'));
		TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());

		// The first switch wins when two are present.
		RecordArgs.Reset();
		RecordArgs.Add(TEXT("-SKKBMachine=Y"));
		RecordArgs.Add(TEXT("-SKKBMachine=X"));
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("the first switch wins"), RecordPrefix == TEXT('Y'));
		TestTrue(TEXT("no problem"), RecordProblem.IsEmpty());

		RecordArgs.Reset();
		RecordArgs.Add(TEXT("-SKKBMachine=YX"));
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("X"), RecordProblem);
		TestTrue(TEXT("the whole value must be X or Y"), RecordPrefix == TEXT('X'));
		TestFalse(TEXT("the invalid switch value is reported"), RecordProblem.IsEmpty());

		RecordArgs.Reset();
		RecordPrefix = SKKBRecordCodes::ResolveMachinePrefixFromArgs(RecordArgs, TEXT("Z\rY"), RecordProblem);
		TestTrue(TEXT("the invalid config falls back to X"), RecordPrefix == TEXT('X'));
		TestFalse(TEXT("the config problem is reported"), RecordProblem.IsEmpty());
		TestFalse(TEXT("the problem has no CR"), RecordProblem.Contains(TEXT("\r")));
		TestFalse(TEXT("the problem has no LF"), RecordProblem.Contains(TEXT("\n")));
		TestTrue(TEXT("the CR is shown escaped"), RecordProblem.Contains(TEXT("\\r")));
	});

	It("rejects NUL characters and a prefix that is not X or Y", [this]()
	{
		FString RecordNulDigit(TEXT("X2A3B4"));
		RecordNulDigit[5] = TEXT('\0');
		TestFalse(TEXT("a NUL is not a digit"), SKKBRecordCodes::IsValidVenueCode(RecordNulDigit));

		FString RecordNulLetter(TEXT("X2A3B4"));
		RecordNulLetter[2] = TEXT('\0');
		TestFalse(TEXT("a NUL is not a letter"), SKKBRecordCodes::IsValidVenueCode(RecordNulLetter));

		FString RecordNulPrefix(TEXT("X2A3B4"));
		RecordNulPrefix[0] = TEXT('\0');
		TestFalse(TEXT("a NUL is not a prefix"), SKKBRecordCodes::IsValidVenueCode(RecordNulPrefix));

		FRandomStream RecordRandom(20260702);
		TSet<FString> RecordIssued;
		TestTrue(TEXT("a bad prefix yields no code"),
			SKKBRecordCodes::IssueVenueCode(TEXT('Z'), RecordIssued, RecordRandom).IsEmpty());
		TestTrue(TEXT("a NUL prefix yields no code"),
			SKKBRecordCodes::IssueVenueCode(TEXT('\0'), RecordIssued, RecordRandom).IsEmpty());
		TestTrue(TEXT("a good prefix still yields a valid code"),
			SKKBRecordCodes::IsValidVenueCode(SKKBRecordCodes::IssueVenueCode(TEXT('X'), RecordIssued, RecordRandom)));
	});
}

#endif
