#include "UI/Hud/SKKBHudShiftCardMotion.h"

namespace
{
	constexpr float LandUnderAt = 0.48f;
	constexpr float PopOpacityShare = 0.6f;
	constexpr float ContactPeakOpacity = 0.9f;

	float ShiftCardEaseOutCubic(float X)
	{
		return 1.f - FMath::Cube(1.f - FMath::Clamp(X, 0.f, 1.f));
	}

	float Smoothstep(float X)
	{
		const float Clamped = FMath::Clamp(X, 0.f, 1.f);
		return Clamped * Clamped * (3.f - 2.f * Clamped);
	}

	/** A stamp's landing: from `From` down past 1 to `Under` at 48 %, then back to 1. */
	float Land(float X, float From, float Under)
	{
		return X < LandUnderAt
			? FMath::Lerp(From, Under, ShiftCardEaseOutCubic(X / LandUnderAt))
			: FMath::Lerp(Under, 1.f, Smoothstep((X - LandUnderAt) / (1.f - LandUnderAt)));
	}

	FSKKBHudShiftCardRootFrame PopFrame(float AgeS, int32 RootIndex, float ExitFade, const FSKKBHudShiftCardTuning& Tuning)
	{
		const float X = FMath::Clamp((AgeS - RootIndex * Tuning.PopStaggerS) / Tuning.PopDurationS, 0.f, 1.f);
		FSKKBHudShiftCardRootFrame Frame;
		Frame.Scale = Land(X, Tuning.PopFromScale, Tuning.PopUnderScale);
		Frame.Opacity = ShiftCardEaseOutCubic(X / PopOpacityShare) * ExitFade;
		return Frame;
	}

	/** True on the one Update in which Age passed Time, for a sound request. A card first seen 0.25 s or more after Time requests nothing: a late sound is worse than silence. */
	bool HasJustPassed(const TOptional<float>& Age, const TOptional<float>& LastAge, float Time)
	{
		constexpr float LateStartLimitS = 0.25f;
		if (!Age || *Age < Time)
		{
			return false;
		}
		return LastAge ? *LastAge < Time : *Age - Time < LateStartLimitS;
	}
}

FSKKBHudShiftCardSample SKKBHudShiftCardMotion::Sample(TOptional<float> AgeS, const FSKKBHudShiftCardTuning& Tuning)
{
	FSKKBHudShiftCardSample Sample;
	const float TotalS = Tuning.GetTotalS();
	if (!AgeS.IsSet() || AgeS.GetValue() < 0.f || AgeS.GetValue() >= TotalS)
	{
		return Sample;
	}
	const float Age = AgeS.GetValue();
	Sample.bShown = true;

	const float ExitProgress = (Age - (TotalS - Tuning.ExitDurationS)) / Tuning.ExitDurationS;
	const float ExitFade = 1.f - Smoothstep(ExitProgress);
	Sample.Hero = PopFrame(Age, 0, ExitFade, Tuning);
	Sample.Card = PopFrame(Age, 1, ExitFade, Tuning);
	Sample.Footer = PopFrame(Age, 2, ExitFade, Tuning);

	Sample.bScanShown = Age >= Tuning.ScanStartS && Age < Tuning.StampStartS;
	Sample.Scan01 = FMath::Clamp((Age - Tuning.ScanStartS) / (Tuning.StampStartS - Tuning.ScanStartS), 0.f, 1.f);

	const float Stamp01 = FMath::Clamp((Age - Tuning.StampStartS) / Tuning.StampDurationS, 0.f, 1.f);
	Sample.bStamped = Stamp01 > 0.f;
	Sample.StampScale = Land(Stamp01, Tuning.StampFromScale, Tuning.StampUnderScale);
	Sample.ContactOpacity = Stamp01 > 0.f && Stamp01 < 1.f ? ContactPeakOpacity * FMath::Sin(UE_PI * Stamp01) : 0.f;
	Sample.StatusOpacity = ShiftCardEaseOutCubic((Age - (Tuning.StampStartS + Tuning.StampDurationS)) / Tuning.StatusFadeS);
	return Sample;
}

FString SKKBHudShiftCardMotion::FormatDate(const FDateTime& Time)
{
	static const TCHAR* const Weekdays[] = { TEXT("MON"), TEXT("TUE"), TEXT("WED"), TEXT("THU"), TEXT("FRI"), TEXT("SAT"), TEXT("SUN") };
	static const TCHAR* const Months[] = { TEXT("JAN"), TEXT("FEB"), TEXT("MAR"), TEXT("APR"), TEXT("MAY"), TEXT("JUN"),
		TEXT("JUL"), TEXT("AUG"), TEXT("SEP"), TEXT("OCT"), TEXT("NOV"), TEXT("DEC") };
	return FString::Printf(TEXT("%s %s %02d"), Weekdays[static_cast<int32>(Time.GetDayOfWeek())], Months[Time.GetMonth() - 1], Time.GetDay());
}

FString SKKBHudShiftCardMotion::FormatTime(const FDateTime& Time)
{
	return FString::Printf(TEXT("%02d:%02d JST"), Time.GetHour(), Time.GetMinute());
}

FString SKKBHudShiftCardMotion::FormatDuration(float Seconds)
{
	const int32 WholeSeconds = FMath::Max(0, FMath::CeilToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"), WholeSeconds / 60, WholeSeconds % 60);
}

void FSKKBHudShiftCardAge::Update(TOptional<float> NewAgeS)
{
	LastAgeS = AgeS;
	AgeS = NewAgeS;
}

bool FSKKBHudShiftCardAge::HasTitleJustStarted() const
{
	return HasJustPassed(AgeS, LastAgeS, 0.f);
}

bool FSKKBHudShiftCardAge::HasTitleJustLanded(const FSKKBHudShiftCardTuning& Tuning) const
{
	return HasJustPassed(AgeS, LastAgeS, Tuning.PopDurationS);
}

bool FSKKBHudShiftCardAge::HasCardJustLanded(const FSKKBHudShiftCardTuning& Tuning) const
{
	return HasJustPassed(AgeS, LastAgeS, Tuning.PopStaggerS + Tuning.PopDurationS);
}

bool FSKKBHudShiftCardAge::HasStampJustLanded(const FSKKBHudShiftCardTuning& Tuning) const
{
	return HasJustPassed(AgeS, LastAgeS, Tuning.StampStartS + Tuning.StampDurationS);
}
