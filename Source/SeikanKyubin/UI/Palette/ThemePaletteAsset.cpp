#include "UI/Palette/ThemePaletteAsset.h"

#include "ColorManagement/TransferFunctions.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogThemePalette, Log, All);

namespace
{
	FLinearColor LinearToSrgb(const FLinearColor& Linear)
	{
		return FLinearColor(UE::Color::EncodeSRGB(Linear.R), UE::Color::EncodeSRGB(Linear.G), UE::Color::EncodeSRGB(Linear.B), Linear.A);
	}

	FLinearColor SrgbToLinear(const FLinearColor& Srgb)
	{
		return FLinearColor(UE::Color::DecodeSRGB(Srgb.R), UE::Color::DecodeSRGB(Srgb.G), UE::Color::DecodeSRGB(Srgb.B), Srgb.A);
	}

	FLinearColor WithLightness(const FLinearColor& Linear, float Lightness)
	{
		FVector3f Hsl = ThemePaletteColor::SrgbToHsl(LinearToSrgb(Linear));
		Hsl.Z = Lightness;
		FLinearColor Srgb = ThemePaletteColor::HslToSrgb(Hsl);
		Srgb.A = Linear.A;
		return SrgbToLinear(Srgb);
	}

	FLinearColor ApplyRule(const FThemeToken& Token, const FLinearColor& From, const FLinearColor& MixWith)
	{
		switch (Token.Rule)
		{
		case EThemeTokenRule::Same:
			return From;
		case EThemeTokenRule::SetLightness:
			return WithLightness(From, Token.Amount);
		case EThemeTokenRule::SetAlpha:
			return FLinearColor(From.R, From.G, From.B, Token.Amount);
		case EThemeTokenRule::Mix:
			return SrgbToLinear(FMath::Lerp(LinearToSrgb(From), LinearToSrgb(MixWith), Token.Amount));
		}
		return From;
	}
}

TMap<FName, FLinearColor> UThemePaletteAsset::Resolve() const
{
	TMap<FName, FLinearColor> Colors;
	for (const FThemeSwatch& Swatch : Swatches)
	{
		Colors.Add(Swatch.Name, Swatch.Color);
	}
	for (const FThemeToken& Token : Tokens)
	{
		if (Token.bOverride)
		{
			Colors.Add(Token.Name, Token.Override);
			continue;
		}
		const FLinearColor* From = Colors.Find(Token.From);
		if (!From)
		{
			continue;
		}
		const FLinearColor* MixWith = Colors.Find(Token.MixWith);
		const FLinearColor Color = ApplyRule(Token, *From, MixWith ? *MixWith : *From);
		Colors.Add(Token.Name, Color);
	}
	return Colors;
}

TArray<FName> UThemePaletteAsset::GetTokenNameOptions() const
{
	TArray<FName> Names;
	for (const FThemeSwatch& Swatch : Swatches)
	{
		Names.Add(Swatch.Name);
	}
	for (const FThemeToken& Token : Tokens)
	{
		Names.Add(Token.Name);
	}
	return Names;
}

#if WITH_EDITOR
EDataValidationResult UThemePaletteAsset::IsDataValid(FDataValidationContext& Context) const
{
	bool bValid = true;
	auto AddError = [&Context, &bValid](const FString& Message)
	{
		Context.AddError(FText::FromString(Message));
		bValid = false;
	};

	TSet<FName> EarlierNames;
	auto AddName = [&EarlierNames, &AddError](FName Name, const FString& Entry)
	{
		if (Name.IsNone())
		{
			AddError(FString::Printf(TEXT("%s has no name."), *Entry));
			return;
		}
		bool bAlreadyUsed = false;
		EarlierNames.Add(Name, &bAlreadyUsed);
		if (bAlreadyUsed)
		{
			AddError(FString::Printf(TEXT("%s: the name '%s' is used more than once."), *Entry, *Name.ToString()));
		}
	};
	auto RequireEarlierName = [&EarlierNames, &AddError](FName Name, const TCHAR* Field, const FString& Entry)
	{
		if (!EarlierNames.Contains(Name))
		{
			AddError(FString::Printf(TEXT("%s: %s '%s' is not a swatch or an earlier token."), *Entry, Field, *Name.ToString()));
		}
	};

	for (int32 Index = 0; Index < Swatches.Num(); ++Index)
	{
		AddName(Swatches[Index].Name, FString::Printf(TEXT("Swatch %d"), Index));
	}
	for (int32 Index = 0; Index < Tokens.Num(); ++Index)
	{
		const FThemeToken& Token = Tokens[Index];
		const FString Entry = FString::Printf(TEXT("Token %d"), Index);
		if (!Token.bOverride)
		{
			RequireEarlierName(Token.From, TEXT("From"), Entry);
			if (Token.Rule == EThemeTokenRule::Mix)
			{
				if (Token.MixWith.IsNone())
				{
					AddError(FString::Printf(TEXT("%s: Mix needs MixWith."), *Entry));
				}
				else
				{
					RequireEarlierName(Token.MixWith, TEXT("MixWith"), Entry);
				}
			}
		}
		AddName(Token.Name, Entry);
	}

	return CombineDataValidationResults(Super::IsDataValid(Context),
		bValid ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif

FVector3f ThemePaletteColor::SrgbToHsl(const FLinearColor& Srgb)
{
	const float Max = FMath::Max3(Srgb.R, Srgb.G, Srgb.B);
	const float Min = FMath::Min3(Srgb.R, Srgb.G, Srgb.B);
	const float Lightness = (Max + Min) * 0.5f;
	const float Chroma = Max - Min;
	if (Chroma <= UE_SMALL_NUMBER)
	{
		return FVector3f(0.f, 0.f, Lightness);
	}
	const float Saturation = Chroma / (1.f - FMath::Abs(2.f * Lightness - 1.f));
	float HueSector;
	if (Max == Srgb.R)
	{
		HueSector = FMath::Fmod((Srgb.G - Srgb.B) / Chroma + 6.f, 6.f);
	}
	else if (Max == Srgb.G)
	{
		HueSector = (Srgb.B - Srgb.R) / Chroma + 2.f;
	}
	else
	{
		HueSector = (Srgb.R - Srgb.G) / Chroma + 4.f;
	}
	return FVector3f(HueSector * 60.f, Saturation, Lightness);
}

FLinearColor ThemePaletteColor::HslToSrgb(const FVector3f& Hsl)
{
	// The hslToRgb of CSS Color 4 (https://www.w3.org/TR/css-color-4/#hsl-to-rgb).
	const float Hue = Hsl.X;
	const float Lightness = Hsl.Z;
	const float Amplitude = Hsl.Y * FMath::Min(Lightness, 1.f - Lightness);
	auto Channel = [Hue, Lightness, Amplitude](float Offset)
	{
		const float K = FMath::Fmod(Offset + Hue / 30.f, 12.f);
		return Lightness - Amplitude * FMath::Max(-1.f, FMath::Min3(K - 3.f, 9.f - K, 1.f));
	};
	return FLinearColor(Channel(0.f), Channel(8.f), Channel(4.f), 1.f);
}

FLinearColor ThemePaletteColor::GetOrMagenta(const TMap<FName, FLinearColor>& Colors, FName Token)
{
	if (const FLinearColor* Color = Colors.Find(Token))
	{
		return *Color;
	}
	static TSet<FName> WarnedTokens;
	bool bAlreadyWarned = false;
	WarnedTokens.Add(Token, &bAlreadyWarned);
	if (!bAlreadyWarned)
	{
		UE_LOG(LogThemePalette, Warning, TEXT("Theme token '%s' is not in the palette; using magenta."), *Token.ToString());
	}
	return FLinearColor(1.f, 0.f, 1.f);
}
