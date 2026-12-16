#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/**
 * Venue codes: the first character is X or Y, then digit, letter, digit, letter, digit. The letter and digit
 * sets match the server's regular expression ^([A-HJKMNP-Z][2-9]){3}$, so a locally generated code is accepted
 * by the server without a round trip.
 */
namespace SKKBRecordCodes
{
	/** True for the server's pattern and an X/Y first character; upper case only. */
	SEIKANKYUBIN_API bool IsValidVenueCode(const FString& Code);

	/** The documented player code: six upper-case characters alternating between the server's letter and digit sets. */
	SEIKANKYUBIN_API bool IsValidPlayerCode(const FString& RecordCode);

	/** A code with Prefix and five characters drawn one by one from the server's digit and letter sets. */
	SEIKANKYUBIN_API FString MakeVenueCode(TCHAR Prefix, FRandomStream& Random);

	/** A code not in Issued; empty after MaxTries tries. */
	SEIKANKYUBIN_API FString IssueVenueCode(TCHAR Prefix, const TSet<FString>& Issued, FRandomStream& Random,
		int32 MaxTries = 1000);

	/**
	 * -SKKBMachine=X|Y among Args wins over ConfigPrefix. The first argument that starts with the whole switch
	 * wins; an invalid value uses X and fills OutProblem with one line. A valid value is returned upper case.
	 */
	SEIKANKYUBIN_API TCHAR ResolveMachinePrefixFromArgs(const TArray<FString>& RecordArgs,
		const FString& ConfigPrefix, FString& OutProblem);

	/**
	 * The machine prefix of this process: ResolveMachinePrefixFromArgs over the original OS arguments (Win64) or
	 * over the whitespace/quote scan of CommandLine elsewhere. An invalid value uses X and fills OutProblem with
	 * one line; a valid value is returned upper case.
	 */
	SEIKANKYUBIN_API TCHAR ResolveMachinePrefix(const TCHAR* CommandLine, const FString& ConfigPrefix,
		FString& OutProblem);
}
