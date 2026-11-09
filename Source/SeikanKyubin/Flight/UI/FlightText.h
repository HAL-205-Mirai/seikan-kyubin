#pragma once

#include "CoreMinimal.h"
#include "FlightText.generated.h"

/** Language of the pause menu. English serves every system language except Japanese. */
UENUM(BlueprintType)
enum class EFlightLanguage : uint8
{
	English,
	Japanese,
};

/** The pause menu's fixed texts (title, Language caption, Resume); the comment is the English text. Language names
 * come from LanguageName, the graphics labels from PauseMenuWidget.cpp. */
enum class EFlightText : uint8
{
	Paused,   // PAUSED
	Language, // Language
	Resume,   // RESUME
	Count
};

/** The UI's strings in English and Japanese. */
namespace FlightText
{
	/** Id's string in Language. Every id has a non-empty string in both languages. */
	SEIKANKYUBIN_API FString Get(EFlightText Id, EFlightLanguage Language);

	/** A language's name in itself, for its button: "English", "日本語". */
	SEIKANKYUBIN_API FString LanguageName(EFlightLanguage Language);

	/** Japanese for a Japanese culture name ("ja", "ja-JP"), English for any other. */
	SEIKANKYUBIN_API EFlightLanguage FromCulture(const FString& CultureName);
}
