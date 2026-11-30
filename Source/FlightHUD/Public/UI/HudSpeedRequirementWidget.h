#pragma once

#include "CoreMinimal.h"
#include "UI/HudElementWidget.h"
#include "HudSpeedRequirementWidget.generated.h"

struct FHudSpeedRequirement;
struct FHudSpeedRequirementState;

/**
 * The cargo requirement at the top of the HUD. After the pickup, the intro text; then a title, a horizontal bar and
 * the countdown; once failed, the failure text in place of the bar. The bar is an energy line: a tail tapering from
 * the bar's left end to an impulse head, with pulses flowing into the head on a steady beat.
 * With a speed requirement the head sits at the speed, a threshold tick marks the speed to keep and a countdown shows
 * under the bar while the ship is too slow: green with room over the threshold, yellow close to it, red and blinking
 * under it.
 * With a time limit the head sits at the share of the limit left and shrinks towards the left end: green, then
 * yellow, then red and blinking under the warning share; there is no tick and no countdown line.
 */
UCLASS()
class FLIGHTHUD_API UHudSpeedRequirementWidget : public UHudElementWidget
{
	GENERATED_BODY()

public:
	UHudSpeedRequirementWidget();

	/** The words for Requirement: the game's where it gave them, else this widget's own. */
	FText IntroTextOf(const FHudSpeedRequirement& Requirement) const;
	FText TitleTextOf(const FHudSpeedRequirement& Requirement) const;
	FText AlertTextOf(const FHudSpeedRequirement& Requirement, float GraceLeftS) const;
	FText FailedTextOf(const FHudSpeedRequirement& Requirement) const;

protected:
	virtual void PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const override;

private:
	void PaintBar(const FHudSpeedRequirementState& State, float Speed, FHudPainter& Painter, uint32 Layer, const FPlacement& Place, float Opacity) const;

private:
	/** Shown in place of the bar before the judging starts; {0} is the threshold speed. */
	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText IntroFormat;

	/** {0} is the threshold speed. */
	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText TitleFormat;

	/** {0} is the seconds left before the failure, one decimal. */
	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText AlertFormat;

	/** Shown in place of the bar from the failure until the cargo leaves the ship. */
	UPROPERTY(EditAnywhere, Category = "HUD|Text")
	FText FailedText;

	/** Shown in place of the bar before the countdown starts; {0} is the time limit in whole seconds. */
	UPROPERTY(EditAnywhere, Category = "HUD|Time Limit")
	FText TimeLimitIntroFormat;

	/** {0} is the seconds left, rounded up. */
	UPROPERTY(EditAnywhere, Category = "HUD|Time Limit")
	FText TimeLimitTitleFormat;

	/** Shown in place of the bar from the failure until the cargo leaves the ship. */
	UPROPERTY(EditAnywhere, Category = "HUD|Time Limit")
	FText TimeLimitFailedText;

	/** The speed at the bar's right end; faster speeds fill it. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 1))
	float MaxSpeed = 100.f;

	/** Design units. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 1))
	float BarWidth = 340.f;

	/** Under the threshold plus this, the bar turns from safe to risky. */
	UPROPERTY(EditAnywhere, Category = "HUD|Scale", meta = (ClampMin = 0))
	float RiskyMarginSpeed = 10.f;

	/** Design units: the solid core of the track. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float TrackThickness = 1.5f;

	/** Design units on each side of the track's core, fading to nothing. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float TrackGlowWidth = 1.f;

	/** Share of the bar's width over which each end of the track fades out. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0, ClampMax = 0.5))
	float TrackEndFadeShare = 0.1f;

	/** Design units: the solid core of the fill at the head; it tapers to TailThickness at the bar's left end. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float FillThickness = 3.f;

	/** Design units: the solid core of the fill at the bar's left end. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float TailThickness = 0.4f;

	/** Higher keeps the tail thin longer and swells it closer to the head. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 1))
	float TailTaperExponent = 2.2f;

	/** Design units on each side of the fill's core at the head, fading to nothing; it tapers with the core. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float FillGlowWidth = 3.f;

	/** Design units: half the length of the head's white core. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0))
	float HeadRadius = 3.f;

	/** Design units: half the length of the streak around the head, from white through the fill colour to nothing. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0))
	float HeadStreakLength = 14.f;

	/** Design units: half the height of the streak; the core is half as high. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0))
	float HeadStreakHalfHeight = 4.f;

	/** Design units: the round glow around the head fades out at this radius between pulses. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0))
	float HeadGlowRadius = 16.f;

	/** The round glow's opacity at its centre between pulses. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0, ClampMax = 1))
	float HeadGlowAlpha = 0.5f;

	/** How much a pulse reaching the head grows the round glow's radius, as a share of HeadGlowRadius. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0))
	float HeadPulseScale = 0.25f;

	/** Opacity a pulse reaching the head adds to the round glow's centre. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0, ClampMax = 1))
	float HeadPulseGlowAlpha = 0.3f;

	/** Per second: how fast the head's swell dies down after a pulse. */
	UPROPERTY(EditAnywhere, Category = "HUD|Head", meta = (ClampMin = 0))
	float HeadPulseDecay = 4.f;

	/** Pulses reaching the head per second; the head swells on each. */
	UPROPERTY(EditAnywhere, Category = "HUD|Flow", meta = (ClampMin = 0))
	float PulseRate = 0.8f;

	/** Design units between two pulses; they move at PulseSpacing * PulseRate, whatever the fill's length. */
	UPROPERTY(EditAnywhere, Category = "HUD|Flow", meta = (ClampMin = 1))
	float PulseSpacing = 120.f;

	/** Design units: each pulse fades in over this length behind its front. */
	UPROPERTY(EditAnywhere, Category = "HUD|Flow", meta = (ClampMin = 0))
	float PulseLength = 34.f;

	/** A pulse's opacity at the head; it fades towards the tail with the fill. */
	UPROPERTY(EditAnywhere, Category = "HUD|Flow", meta = (ClampMin = 0, ClampMax = 1))
	float PulseAlpha = 0.9f;

	/** Design units, centred on the bar. */
	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float ThresholdTickLength = 16.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Line", meta = (ClampMin = 0))
	float ThresholdTickThickness = 2.f;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TitleColor;

	/** The fill and the head's glow at or over the threshold plus RiskyMarginSpeed. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor SafeColor;

	/** The fill and the head's glow under the threshold plus RiskyMarginSpeed, before the warning. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor RiskyColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor HeadCoreColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor PulseColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TickColor;

	/** The fill under the threshold, the countdown and the failure text. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor WarningColor;

	/** The intro text. */
	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor IntroColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Color")
	FLinearColor TrackColor;

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo TitleFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName TitleFontRole = TEXT("Action");

	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo AlertFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName AlertFontRole = TEXT("Action");

	/** The intro and the failure text. */
	UPROPERTY(EditAnywhere, Category = "HUD|Font")
	FSlateFontInfo MessageFont;

	UPROPERTY(EditAnywhere, Category = "HUD|Font", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName MessageFontRole = TEXT("Headline");
};
