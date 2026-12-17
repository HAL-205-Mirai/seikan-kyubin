#include "UI/Hud/SKKBHudFormat.h"

#include "UI/Hud/SKKBHudComboState.h"

namespace
{
	FString Thousands(int64 Value)
	{
		const bool bNegative = Value < 0;
		const FString Digits = FString::Printf(TEXT("%lld"), bNegative ? -Value : Value);
		FString Out;
		Out.Reserve(Digits.Len() + Digits.Len() / 3);
		for (int32 Index = 0; Index < Digits.Len(); ++Index)
		{
			if (Index > 0 && (Digits.Len() - Index) % 3 == 0)
			{
				Out.AppendChar(TEXT(','));
			}
			Out.AppendChar(Digits[Index]);
		}
		return bNegative ? TEXT("-") + Out : Out;
	}

	int64 Floored(float Value)
	{
		return int64(FMath::FloorToDouble(double(Value)));
	}
}

FString FHudFormat::Score(float Value)
{
	return Thousands(Floored(Value));
}

FString FHudFormat::Mult(float Value)
{
	// Printf breaks exact ties to even (1.25 prints 1.2), so round to the shown tenth first, as the prototype does.
	return FString::Printf(TEXT("%.1f"), FMath::RoundToFloat(Value * 10.f) / 10.f);
}

FString FHudFormat::Ghost(float Value)
{
	return FString::Printf(TEXT("+%s"), *Thousands(Floored(Value)));
}

FString FHudFormat::EventLine(const FHudEventLine& Line)
{
	const FString Base = FString::Printf(TEXT("+%s"), *Thousands(Floored(Line.Base)));
	const FString Penalty = Line.PenaltyScale < 1.f ? FString::Printf(TEXT(" (×%s)"), *Mult(Line.PenaltyScale)) : FString();
	if (Line.Kind == EHudEventKind::Delivery && Line.Chain >= 2)
	{
		return FString::Printf(TEXT("%s %s ×%d%s"), *Line.Label, *Base, Line.Chain, *Penalty);
	}
	return FString::Printf(TEXT("%s %s%s"), *Line.Label, *Base, *Penalty);
}
