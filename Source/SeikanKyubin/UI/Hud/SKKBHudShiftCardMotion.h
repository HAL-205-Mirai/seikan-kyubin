#pragma once

#include "CoreMinimal.h"
#include "SKKBHudShiftCardMotion.generated.h"

/** The SHIFT card's timing in seconds from the card's start (the prototype's `shiftMotion` mode P). */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudShiftCardTuning
{
	GENERATED_BODY()

	/** Each root (hero, card, footer) lands on its place in this time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.001", Units = "s"))
	float PopDurationS = 0.3f;

	/** The next root starts to land this long after the one before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.0", Units = "s"))
	float PopStaggerS = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card")
	float PopFromScale = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card")
	float PopUnderScale = 0.97f;

	/** The scan line crosses the mark from here to StampStartS. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.0", Units = "s"))
	float ScanStartS = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.0", Units = "s"))
	float StampStartS = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.001", Units = "s"))
	float StampDurationS = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card")
	float StampFromScale = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card")
	float StampUnderScale = 0.97f;

	/** The status text fades in this long after the stamp has landed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.001", Units = "s"))
	float StatusFadeS = 0.3f;

	/** The complete card stays this long after the status text is in, then fades out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.0", Units = "s"))
	float HoldS = 3.f;

	/** The card fades out over this time, ending at the total time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shift Card", meta = (ClampMin = "0.001", Units = "s"))
	float ExitDurationS = 0.45f;

	float GetCompleteAtS() const { return StampStartS + StampDurationS + StatusFadeS; }

	float GetTotalS() const { return GetCompleteAtS() + HoldS + ExitDurationS; }
};

struct FSKKBHudShiftCardRootFrame
{
	float Scale = 1.f;
	float Opacity = 0.f;
};

struct FSKKBHudShiftCardSample
{
	bool bShown = false;
	FSKKBHudShiftCardRootFrame Hero;
	FSKKBHudShiftCardRootFrame Card;
	FSKKBHudShiftCardRootFrame Footer;
	bool bScanShown = false;
	/** 0 at ScanStartS, 1 at StampStartS. */
	float Scan01 = 0.f;
	bool bStamped = false;
	float StampScale = 1.f;
	float ContactOpacity = 0.f;
	float StatusOpacity = 0.f;
};

/** The card's age on this HUD tick and the one before: when the hero title, the card's large word, starts and lands. */
struct SEIKANKYUBIN_API FSKKBHudShiftCardAge
{
	TOptional<float> AgeS;
	TOptional<float> LastAgeS;

	void Update(TOptional<float> NewAgeS);

	bool HasTitleJustStarted() const;

	/** The hero's pop ends, PopDurationS after the card starts. */
	bool HasTitleJustLanded(const FSKKBHudShiftCardTuning& Tuning) const;
	bool HasCardJustLanded(const FSKKBHudShiftCardTuning& Tuning) const;
	bool HasStampJustLanded(const FSKKBHudShiftCardTuning& Tuning) const;
};

namespace SKKBHudShiftCardMotion
{
	/** The card at AgeS; not shown without an age, before the start and from the tuning's total on. */
	SEIKANKYUBIN_API FSKKBHudShiftCardSample Sample(TOptional<float> AgeS, const FSKKBHudShiftCardTuning& Tuning);

	/** "FRI NOV 27". */
	SEIKANKYUBIN_API FString FormatDate(const FDateTime& Time);

	/** "05:56 JST": the time as it is, 24 h; JST is a fixed text. */
	SEIKANKYUBIN_API FString FormatTime(const FDateTime& Time);

	/** "mm:ss", rounded up as the TIME widget does. */
	SEIKANKYUBIN_API FString FormatDuration(float Seconds);
}
