#pragma once

#include "CoreMinimal.h"

struct FHudEventLine;

/** The strings of the score layer. Pure, so the rounding rules stay testable without Slate. */
namespace FHudFormat
{
	/** Floor, with thousands separators. */
	SEIKANKYUBIN_API FString Score(float Value);

	SEIKANKYUBIN_API FString Mult(float Value);
	SEIKANKYUBIN_API FString Ghost(float Value);

	/** "納品 +200 ×3": chain only for a delivery of two or more. */
	SEIKANKYUBIN_API FString EventLine(const FHudEventLine& Line);
}
