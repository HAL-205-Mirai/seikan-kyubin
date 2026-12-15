#pragma once

#include "CoreMinimal.h"
#include "Record/SKKBRecordTypes.h"

class USKKBRecordSettings;

/**
 * Config/Secrets.ini: the environment and the Cloudflare Access token. The game target refuses to build without a
 * complete file; the editor and the editor tests run without one. The same rules are written twice on purpose:
 * Parse below (C++) and SeikanKyubin.Build.cs (C#), because FConfigFile's quoting and +/- prefixes cannot be
 * reproduced in C#. Keep them in sync; Record/README.md documents the rules.
 */
namespace SKKBRecordSecrets
{
	/** Parses the text of a Secrets.ini. On false OutProblem holds a one-line reason with no value from the file. */
	bool Parse(const FString& IniText, FSKKBRecordSecrets& Out, FString& OutProblem);

	/** Loads and parses Path. A missing or unreadable file is reported as "file not found". */
	bool Load(const FString& Path, FSKKBRecordSecrets& Out, FString& OutProblem);

	/** <Project>/Config/Secrets.ini. In a packaged build this reads the copy staged into the pak. */
	FString DefaultPath();

	/** The URL pair of one environment. */
	FSKKBRecordEndpoint ResolveEndpoint(const USKKBRecordSettings& Settings, ESKKBRecordEnvironment Environment);
}
