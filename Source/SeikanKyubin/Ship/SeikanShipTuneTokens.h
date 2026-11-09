#pragma once

#include "CoreMinimal.h"

/**
 * The number tokens seikan.Tune and seikan.NudgeAttachPoint accept: one complete number and nothing else.
 *
 * The console's own parsers read the leading number and ignore the rest ("7O" becomes 7), so each token is checked
 * here first; a value that does not read back as the number it prints is not a tuning value.
 */
namespace SeikanShipConsole
{
	/**
	 * Is the token one number and nothing else: an optional sign, digits with an optional fraction, and an optional
	 * exponent. LexTryParseString reads the leading number and ignores the rest, so the tail is checked here instead.
	 */
	inline bool IsWholeNumberToken(const TCHAR* Text)
	{
		if (!Text)
		{
			return false;
		}
		const TCHAR* Cursor = Text;
		if (*Cursor == TEXT('+') || *Cursor == TEXT('-'))
		{
			++Cursor;
		}
		int32 Digits = 0;
		while (*Cursor >= TEXT('0') && *Cursor <= TEXT('9'))
		{
			++Cursor;
			++Digits;
		}
		if (*Cursor == TEXT('.'))
		{
			++Cursor;
			while (*Cursor >= TEXT('0') && *Cursor <= TEXT('9'))
			{
				++Cursor;
				++Digits;
			}
		}
		if (Digits == 0)
		{
			// "inf" and "nan" spell letters and are refused here, like their overflow to a non-finite value below.
			return false;
		}
		if (*Cursor == TEXT('e') || *Cursor == TEXT('E'))
		{
			++Cursor;
			if (*Cursor == TEXT('+') || *Cursor == TEXT('-'))
			{
				++Cursor;
			}
			int32 Exponent = 0;
			while (*Cursor >= TEXT('0') && *Cursor <= TEXT('9'))
			{
				++Cursor;
				++Exponent;
			}
			if (Exponent == 0)
			{
				return false; // "1.2e+" has an exponent sign but no digits
			}
		}
		return *Cursor == TEXT('\0');
	}

	/** Parses the whole token into a finite float; false with a trailing character or an overflow to inf. */
	inline bool ParseWholeTokenFloat(const TCHAR* Text, float& Out)
	{
		Out = 0.f;
		if (!IsWholeNumberToken(Text))
		{
			return false;
		}
		Out = static_cast<float>(FCString::Atod(Text));
		return FMath::IsFinite(Out);
	}

	/** Parses the whole token into a finite double; false with a trailing character or an overflow to inf. */
	inline bool ParseWholeTokenDouble(const TCHAR* Text, double& Out)
	{
		Out = 0.0;
		if (!IsWholeNumberToken(Text))
		{
			return false;
		}
		Out = FCString::Atod(Text);
		return FMath::IsFinite(Out);
	}

	/**
	 * Parses the whole token into an int32; base 10, so "0x10" is refused like a trailing character would be. A token
	 * outside the int32 range is refused rather than narrowed: the platform parser saturates or wraps on overflow and
	 * would otherwise accept a value no int field can hold.
	 */
	inline bool ParseWholeTokenInt(const TCHAR* Text, int32& Out)
	{
		Out = 0;
		if (!Text || !(*Text == TEXT('+') || *Text == TEXT('-') || (*Text >= TEXT('0') && *Text <= TEXT('9'))))
		{
			return false;
		}
		// The platform parser reads to the first character it cannot use and names it in End; a full read is the
		// whole-token check for the integer, whose grammar is the parser's own.
		TCHAR* End = nullptr;
		const int64 Value = FCString::Strtoi64(Text, &End, 10);
		if (!End || *End != TEXT('\0') || Value < MIN_int32 || Value > MAX_int32)
		{
			return false;
		}
		Out = static_cast<int32>(Value);
		return true;
	}
}
