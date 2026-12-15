#include "Record/SKKBRecordCodes.h"

#include "Misc/CommandLine.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/WindowsHWrapper.h"
#include <shellapi.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	/** The server's digits: 2-9 without 0 and 1. */
	const TCHAR RecordVenueDigits[] = TEXT("23456789");

	/** The server's letters: A-Z without I, L and O. */
	const TCHAR RecordVenueLetters[] = TEXT("ABCDEFGHJKMNPQRSTUVWXYZ");

	/** The whole switch name, without the leading - or /. */
	const TCHAR* const RecordMachineSwitch = TEXT("SKKBMachine=");

	bool RecordVenueSetContains(const TCHAR* RecordSet, TCHAR RecordChar)
	{
		// Strchr finds the terminator for a NUL, which must not count as a member of the alphabet.
		return RecordChar != 0 && FCString::Strchr(RecordSet, RecordChar) != nullptr;
	}

	/** X and Y are the only prefixes the server accepts, in either case. */
	bool RecordTryNormalizePrefix(const FString& RecordText, TCHAR& OutPrefix)
	{
		if (RecordText.Equals(TEXT("X"), ESearchCase::IgnoreCase))
		{
			OutPrefix = TEXT('X');
			return true;
		}
		if (RecordText.Equals(TEXT("Y"), ESearchCase::IgnoreCase))
		{
			OutPrefix = TEXT('Y');
			return true;
		}
		return false;
	}

	/** Keeps a rejected value on one line in the log and in OutProblem. */
	FString RecordEscapeLineBreaks(const FString& RecordText)
	{
		return RecordText.Replace(TEXT("\r"), TEXT("\\r")).Replace(TEXT("\n"), TEXT("\\n"));
	}

#if !PLATFORM_WINDOWS
	/**
	 * Non-Windows only. Splits a command line on whitespace that is outside double quotes. Quotes stay in the
	 * tokens. This cannot recover the original argument boundaries (a literal quote cannot be told from a
	 * delimiter), so Win64 uses the OS argument list instead.
	 */
	void RecordSplitCommandLineArguments(const TCHAR* CommandLine, TArray<FString>& OutArguments)
	{
		FString RecordArgument;
		bool bRecordInQuotes = false;
		for (const TCHAR* RecordCursor = CommandLine; *RecordCursor != 0; ++RecordCursor)
		{
			const TCHAR RecordChar = *RecordCursor;
			if (RecordChar == TEXT('"'))
			{
				bRecordInQuotes = !bRecordInQuotes;
				RecordArgument.AppendChar(RecordChar);
				continue;
			}
			if (!bRecordInQuotes && FChar::IsWhitespace(RecordChar))
			{
				if (!RecordArgument.IsEmpty())
				{
					OutArguments.Add(MoveTemp(RecordArgument));
					RecordArgument.Reset();
				}
				continue;
			}
			RecordArgument.AppendChar(RecordChar);
		}
		if (!RecordArgument.IsEmpty())
		{
			OutArguments.Add(MoveTemp(RecordArgument));
		}
	}
#endif

	/** The config value, used when no machine switch is present. */
	TCHAR RecordResolveConfigPrefix(const FString& ConfigPrefix, FString& OutProblem)
	{
		const FString RecordConfigValue = ConfigPrefix.TrimStartAndEnd();
		TCHAR RecordConfigPrefix = TEXT('X');
		if (RecordTryNormalizePrefix(RecordConfigValue, RecordConfigPrefix))
		{
			return RecordConfigPrefix;
		}
		if (RecordConfigValue.IsEmpty())
		{
			OutProblem = TEXT("MachinePrefix is empty; using X");
		}
		else
		{
			OutProblem = FString::Printf(TEXT("MachinePrefix \"%s\" is not X or Y; using X"),
				*RecordEscapeLineBreaks(ConfigPrefix));
		}
		return TEXT('X');
	}
}

bool SKKBRecordCodes::IsValidVenueCode(const FString& Code)
{
	if (Code.Len() != 6)
	{
		return false;
	}
	if (Code[0] != TEXT('X') && Code[0] != TEXT('Y'))
	{
		return false;
	}
	return RecordVenueSetContains(RecordVenueDigits, Code[1])
		&& RecordVenueSetContains(RecordVenueLetters, Code[2])
		&& RecordVenueSetContains(RecordVenueDigits, Code[3])
		&& RecordVenueSetContains(RecordVenueLetters, Code[4])
		&& RecordVenueSetContains(RecordVenueDigits, Code[5]);
}

FString SKKBRecordCodes::MakeVenueCode(TCHAR Prefix, FRandomStream& Random)
{
	// One character at a time, in the order digit, letter, digit, letter, digit.
	FString RecordCode;
	RecordCode.Reserve(6);
	RecordCode.AppendChar(Prefix);
	RecordCode.AppendChar(RecordVenueDigits[Random.RandRange(0, UE_ARRAY_COUNT(RecordVenueDigits) - 2)]);
	RecordCode.AppendChar(RecordVenueLetters[Random.RandRange(0, UE_ARRAY_COUNT(RecordVenueLetters) - 2)]);
	RecordCode.AppendChar(RecordVenueDigits[Random.RandRange(0, UE_ARRAY_COUNT(RecordVenueDigits) - 2)]);
	RecordCode.AppendChar(RecordVenueLetters[Random.RandRange(0, UE_ARRAY_COUNT(RecordVenueLetters) - 2)]);
	RecordCode.AppendChar(RecordVenueDigits[Random.RandRange(0, UE_ARRAY_COUNT(RecordVenueDigits) - 2)]);
	return RecordCode;
}

FString SKKBRecordCodes::IssueVenueCode(TCHAR Prefix, const TSet<FString>& Issued, FRandomStream& Random,
	int32 MaxTries)
{
	for (int32 RecordTry = 0; RecordTry < MaxTries; ++RecordTry)
	{
		const FString RecordCode = MakeVenueCode(Prefix, Random);
		// Check the generator's own output: a caller prefix that is not X or Y cannot escape as an invalid code.
		if (!IsValidVenueCode(RecordCode))
		{
			return FString();
		}
		if (!Issued.Contains(RecordCode))
		{
			return RecordCode;
		}
	}
	return FString();
}

TCHAR SKKBRecordCodes::ResolveMachinePrefixFromArgs(const TArray<FString>& RecordArgs,
	const FString& ConfigPrefix, FString& OutProblem)
{
	OutProblem.Reset();

	for (const FString& RecordArg : RecordArgs)
	{
		if (RecordArg.Len() <= 1 || (RecordArg[0] != TEXT('-') && RecordArg[0] != TEXT('/')))
		{
			continue;
		}
		const FString RecordSwitch = RecordArg.RightChop(1);
		if (!RecordSwitch.StartsWith(RecordMachineSwitch, ESearchCase::IgnoreCase))
		{
			continue;
		}
		// The first whole switch wins; a later one is ignored even when this value is invalid.
		FString RecordValue = RecordSwitch.RightChop(FCString::Strlen(RecordMachineSwitch));
		if (RecordValue.Len() >= 2 && RecordValue.StartsWith(TEXT("\"")) && RecordValue.EndsWith(TEXT("\"")))
		{
			RecordValue = RecordValue.Mid(1, RecordValue.Len() - 2);
		}
		TCHAR RecordCommandLinePrefix = TEXT('X');
		if (RecordTryNormalizePrefix(RecordValue, RecordCommandLinePrefix))
		{
			return RecordCommandLinePrefix;
		}
		OutProblem = FString::Printf(TEXT("-SKKBMachine=%s is not X or Y; using X"),
			*RecordEscapeLineBreaks(RecordValue));
		return TEXT('X');
	}

	return RecordResolveConfigPrefix(ConfigPrefix, OutProblem);
}

TCHAR SKKBRecordCodes::ResolveMachinePrefix(const TCHAR* CommandLine, const FString& ConfigPrefix,
	FString& OutProblem)
{
#if PLATFORM_WINDOWS
	// UE rebuilds FCommandLine from the parsed arguments without escaping embedded quotes
	// (LaunchWindows.cpp:147-174), so only the original OS argument list keeps the argument boundaries.
	(void)CommandLine;
	int32 RecordArgumentCount = 0;
	LPWSTR* RecordArgv = ::CommandLineToArgvW(::GetCommandLineW(), &RecordArgumentCount);
	if (RecordArgv == nullptr)
	{
		return ResolveMachinePrefixFromArgs(TArray<FString>(), ConfigPrefix, OutProblem);
	}
	TArray<FString> RecordArgs;
	RecordArgs.Reserve(RecordArgumentCount > 0 ? RecordArgumentCount - 1 : 0);
	for (int32 RecordArgIndex = 1; RecordArgIndex < RecordArgumentCount; ++RecordArgIndex)
	{
		RecordArgs.Add(FString(RecordArgv[RecordArgIndex]));
	}
	::LocalFree(RecordArgv);
	return ResolveMachinePrefixFromArgs(RecordArgs, ConfigPrefix, OutProblem);
#else
	// Compile-guarded fallback for platforms without CommandLineToArgvW; not exercised on Win64.
	if (CommandLine == nullptr)
	{
		// A null command line means no arguments; never read the global one behind the caller's back.
		return ResolveMachinePrefixFromArgs(TArray<FString>(), ConfigPrefix, OutProblem);
	}
	TArray<FString> RecordArgs;
	RecordSplitCommandLineArguments(CommandLine, RecordArgs);
	return ResolveMachinePrefixFromArgs(RecordArgs, ConfigPrefix, OutProblem);
#endif
}

bool SKKBRecordCodes::IsValidPlayerCode(const FString& RecordCode)
{
	if (RecordCode.Len() != 6)
	{
		return false;
	}
	const TCHAR* const RecordLetters = TEXT("ABCDEFGHJKMNPQRSTUVWXYZ");
	const TCHAR* const RecordDigits = TEXT("23456789");
	const TCHAR RecordFirst = RecordCode[0];
	const bool bRecordFirstIsLetter = RecordFirst != 0 && FCString::Strchr(RecordLetters, RecordFirst) != nullptr;
	const bool bRecordFirstIsDigit = RecordFirst != 0 && FCString::Strchr(RecordDigits, RecordFirst) != nullptr;
	if (!bRecordFirstIsLetter && !bRecordFirstIsDigit)
	{
		return false;
	}
	for (int32 RecordIndex = 0; RecordIndex < 6; ++RecordIndex)
	{
		const TCHAR RecordChar = RecordCode[RecordIndex];
		const bool bRecordLetterSlot = (RecordIndex % 2 == 0) == bRecordFirstIsLetter;
		const TCHAR* const RecordSet = bRecordLetterSlot ? RecordLetters : RecordDigits;
		if (RecordChar == 0 || FCString::Strchr(RecordSet, RecordChar) == nullptr)
		{
			return false;
		}
	}
	return true;
}
