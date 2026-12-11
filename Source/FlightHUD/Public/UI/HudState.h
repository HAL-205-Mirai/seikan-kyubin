#pragma once

#include "CoreMinimal.h"
#include "UI/HudTypes.h"

/** Wrap to (-180, 180], the range the heading ruler and the compass index work in. */
namespace FHudMath
{
	float Wrap180(float Deg);
}

namespace FHudEase
{
	float CubicOut(float T);
}

/** Every string the HUD writes. Pure, so the eyeball rules stay testable without Slate. */
namespace FHudFormat
{
	FString Heading(float Deg);
	FString Speed(float Speed);
	FString Radius(float Distance);

	/** Floor, with thousands separators. */
	FLIGHTHUD_API FString Score(float Value);

	FLIGHTHUD_API FString Mult(float Value);
	FLIGHTHUD_API FString Ghost(float Value);

	/** "納品 +200 ×3": chain only for a delivery of two or more. */
	FLIGHTHUD_API FString EventLine(const FHudEventLine& Line);

	/** N NE E SE S SW W NW for a heading. */
	FString Compass(float Deg);

	/** "MM:SS.sss", to the nearest millisecond; a negative time shows as zero. */
	FString RoundTime(float Seconds);

	/** "3分", "1分05秒" or "45秒", to the nearest second. */
	FString TimeLimit(float Seconds);
}

/**
 * A title slamming in: it shrinks from the intensity's start scale with an eased fade-in and a trail of copies, then
 * shakes as it lands. Age is seconds from the slam's start; the banner and the round opening's title share it.
 */
namespace FHudSlamIn
{
	float Scale(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Age);
	float FadeIn(const FHudBannerTuning& Tuning, float Age);

	/** Trail copy 1 is nearest the title. */
	float TrailScale(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Age, int32 Copy);

	/** A trail copy's share of the title's opacity: 0 for a copy not drawn, and for every copy once the title has landed. */
	float TrailShare(const FHudBannerTuning& Tuning, float Age, int32 Copy);

	/** Design-unit offset; zero outside the shake after the landing. */
	FVector2f ShakeOffset(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Age);
}

/** The energy bar's lagged fill. */
struct FHudInstrumentState
{
	float DisplayEnergy = 1.f;

	void Reset(float Ratio01) { DisplayEnergy = Ratio01; }

	/** One exponential step towards Ratio01; snaps once the gap is under 0.0005. */
	void Update(float Ratio01, float Dt);
};

/** One row of the score event list, with its own animation clock. */
struct FLIGHTHUD_API FHudComboEvent
{
	FString Text;
	float Age = 0.f;

	/** Slot from the top, 0 = newest. Its y chases the slot so a shift glides. */
	int32 Index = 0;

	/** Layout of the event list, in design units; FHudComboState repeats them for its callers. */
	static constexpr float EventTop = 452.8f;
	static constexpr float EventStep = 12.f;

	float Y = EventTop;
};

/** A number shown counting from its previous value to a new one, easing out over Duration. */
struct FLIGHTHUD_API FHudCountUp
{
	float Duration = 0.5f;
	float From = 0.f;
	float To = 0.f;
	float Age = 0.f;

	float Value() const;

	/** Counts up to a larger target from the value shown now; a smaller one is shown at once. */
	void Retarget(float Target);
	void Snap(float Target);
};

/** The score layer: the counted pool and total, the combo row's punch, the event list, the settle ghost. */
struct FLIGHTHUD_API FHudComboState
{
	/** Layout of the event list, in design units. */
	static constexpr float EventTop = FHudComboEvent::EventTop;
	static constexpr float EventStep = FHudComboEvent::EventStep;

	/** Where the combo row and the ghost start, in design units. */
	static constexpr float RowX = 474.75f;
	static constexpr float RowY = 426.1f;

	/** Caps the demo and preview mults; the game's cap arrives as FHudFrameInput::MultMax. */
	static constexpr float MultCap = 5.f;

	/** The ghost counts from the pool to the settled score, holds, then flies to the total, which counts up after it lands. */
	FHudComboTuning Tuning;

	FHudCountUp Pool;
	FHudCountUp Total;
	FHudCountUp GhostCount;
	float TotalHold = 0.f;
	float Punch = 0.f;
	float Blink = 0.f;
	float LastMult = 1.f;

	TArray<FHudComboEvent> Events;
	TArray<FHudEventLine> PendingEvents;
	float EventCooldown = 0.f;

	bool bGhost = false;
	float GhostAge = 0.f;
	bool bGhostInterrupt = false;
	bool bGhostJustLanded = false;

	/** The landed ghost is still drawn while it fades; the combo logic already treats it as gone. */
	bool bGhostFading = false;
	float GhostFadeAge = 0.f;

	bool IsGhostShown() const { return bGhost || bGhostFading; }

	void Reset();

	/** True only on the Update in which the ghost reached GhostLife. */
	bool HasSettleGhostJustLanded() const;

	/**
	 * Queues the line; Update shows one queued line every EventInterval. A line pushed while a ghost is up is
	 * dropped: the next combo shows from its current state at the landing.
	 */
	void Push(const FHudEventLine& Line);

	/** Stops the shown rows at the end of their entry, so the designer can hold them still. */
	void HoldEventsEntered();

	/**
	 * Clears the event rows, freezes the total until the ghost lands and sends a ghost counting from the pool's
	 * current display value, hidden or not, to InScore.
	 */
	void Settle(float InScore, bool bInterrupt);

	void Update(float Dt, float TotalScore, float InPool, float Mult);

	float DisplayTotal() const { return Total.Value(); }
	float DisplayPool() const { return Pool.Value(); }
	float GhostValue() const { return GhostCount.Value(); }

	/** A row's entry and fade, combined with its slot on the ladder. */
	float EventScale(const FHudComboEvent& Event) const;
	float EventOffset(const FHudComboEvent& Event) const;
	float EventOpacity(const FHudComboEvent& Event) const;

	float PunchScale() const { return 1.f + Tuning.PunchScale * Punch; }

	/** Alpha of the timer bar's fill: dimmed on the off beats once the time left is short. */
	float TimerAlpha(float TimeLeft) const;

	/** 0 before GhostFlyStart, 1 at GhostLife and while the landed ghost fades. */
	float GhostFly() const;
	/** 1 while the ghost counts and flies, 1 to 0 over GhostFadeTime after the landing; 0 when no ghost is shown. */
	float GhostOpacity() const;

	/** Horizontal design-unit jitter of an interrupt ghost during its first InterruptShakeTime. */
	float GhostShake() const;

private:
	/** Newest first; the fourth one pushes the oldest out without a fade. */
	void ShowEvent(const FHudEventLine& Line);
	void ShowNextPendingEvent(float Dt);
};

/** The pop-up title above the combo row: it slams in from large with a trail, shakes as it lands, holds, then fades. */
struct FHudBannerState
{
	FHudBannerTuning Tuning;

	/** Unset while no banner is shown. */
	TOptional<EHudBannerKind> Kind;
	/** The shown request's word; empty shows the kind's own. */
	FText Text;
	float Age = 0.f;

	bool bSlamStartPending = false;
	bool bSlamJustStarted = false;
	bool bSlamJustLanded = false;

	void Reset();

	/** Starts Request from the beginning, replacing any banner shown. */
	void Show(const FHudBannerRequest& Request);

	void Update(float Dt);

	/** True only on the Update that follows a Show. */
	bool HasSlamJustStarted() const;
	/** True only on the Update in which the age reached SlamTime. */
	bool HasSlamJustLanded() const;

	EHudSound SlamStartSound() const;
	EHudSound SlamLandSound() const;

	/** The title's scale: the kind's SlamStartScale at the start, 1 once it has landed. */
	float Scale() const;

	/** The title's opacity; 0 while no banner is shown. */
	float Opacity() const;

	/** Trail copy 1 is nearest the title. Opacity is 0 for a copy not drawn, and for every copy once the title has landed. */
	float TrailScale(int32 Copy) const;
	float TrailOpacity(int32 Copy) const;

	/** Design-unit offset of the title and its trail; zero outside the shake after the landing. */
	FVector2f ShakeOffset() const;

private:
	/** The shown kind's intensity; Delivery's while no banner is shown. */
	const FHudBannerIntensity& Intensity() const;
};

/**
 * True on the one Update in which an animation's Age passed Time, for a HUD sound request. A HUD first seen 0.25 s or
 * more after Time requests nothing: a late sound is worse than silence.
 */
FLIGHTHUD_API bool HudHasJustPassed(const TOptional<float>& Age, const TOptional<float>& LastAge, float Time);

/**
 * The round opening: the shift title and the time limit over the view, then the rest of the HUD fading in. The game
 * feeds its age every frame, so the opening follows game time and freezes with a pause.
 */
struct FHudRoundIntroState
{
	FHudRoundIntroTuning Tuning;

	/** The banner's slam motion; the title lands with Tuning.Title's intensity. */
	FHudBannerTuning Slam;

	/** Seconds since the opening began; unset when the round has none. */
	TOptional<float> Age;
	/** The Age of the Update before; unset after an Update with no age. */
	TOptional<float> LastAge;
	float Duration = 0.f;

	/** The round waits to begin: the rest of the HUD stays hidden for the opening that follows. */
	bool bRoundWaiting = false;

	void Update(const TOptional<float>& InAge, float InDuration);

	/** True only on the Update in which the age passed the title's slam start. */
	bool HasTitleSlamJustStarted() const;
	/** True only on the Update in which the age passed the title's landing. */
	bool HasTitleSlamJustLanded() const;

	bool IsShown() const;

	float SubtitleOpacity() const;

	float TitleScale() const;
	float TitleOpacity() const;
	float TitleTrailScale(int32 Copy) const;
	float TitleTrailOpacity(int32 Copy) const;
	FVector2f TitleShakeOffset() const;

	/** The time limit line. */
	float InfoOpacity() const;
	float HintOpacity() const;

	/** The rest of the HUD: 0 through the opening, then easing in to 1; 1 without an opening. */
	float HudReveal() const;

private:
	/** Eases a part in from Start over Time, times the opening's closing fade; 0 when the opening is not shown. */
	float PartOpacity(float Start, float Time) const;
	float ClosingFade() const;
	float TitleAge() const;
};

/**
 * The round's closing: the rest of the HUD fades out, the shift title and the closing message come over the view and
 * fade out, then the HUD comes back. The game feeds its age every frame, so it follows game time.
 */
struct FHudRoundEndState
{
	FHudRoundEndTuning Tuning;

	/** The banner's slam motion; the title lands with Tuning.Title's intensity. */
	FHudBannerTuning Slam;

	/** Seconds since the countdown reached zero; unset before the end. */
	TOptional<float> Age;
	/** The Age of the Update before; unset after an Update with no age. */
	TOptional<float> LastAge;

	/** The game moves on after the closing (the flow's ending view), so the rest of the HUD does not come back. */
	bool bHoldHudHidden = false;

	void Update(const TOptional<float>& InAge)
	{
		LastAge = Age;
		Age = InAge;
	}

	/** True only on the Update in which the age passed the title's slam start. */
	bool HasTitleSlamJustStarted() const;
	/** True only on the Update in which the age passed the title's landing. */
	bool HasTitleSlamJustLanded() const;

	bool IsShown() const;

	float SubtitleOpacity() const;

	float TitleScale() const;
	float TitleOpacity() const;
	float TitleTrailScale(int32 Copy) const;
	float TitleTrailOpacity(int32 Copy) const;
	FVector2f TitleShakeOffset() const;

	float MessageOpacity() const;

	/** The rest of the HUD: 1 before the end, fading out, hidden through the closing, then easing back in to 1. */
	float HudVisibility() const;

private:
	/** Eases a part in from Start over Time, times the closing's fade-out; 0 when the closing is not shown. */
	float PartOpacity(float Start, float Time) const;
	float ClosingFade() const;
	float TitleAge() const;
};

/** How much room the ship has over a speed requirement; it picks the bar's colour. */
enum class EHudSpeedMargin : uint8
{
	/** At or over the threshold plus the risky margin. */
	Safe,
	/** Under the threshold plus the risky margin, not yet judged under the threshold. */
	Risky,
	/** Judged under the threshold, or under the warning share of a time limit. */
	Warning,
};

namespace FHudSpeedMargin
{
	EHudSpeedMargin Of(bool bWarning, float Speed, float ThresholdSpeed, float RiskyMarginSpeed);

	/** For a time limit: Fraction is the share of the limit left. */
	EHudSpeedMargin OfTimeLeft(float Fraction, float SafeFraction, float WarningFraction);
}

/**
 * Energy pulses that flow along a fill to its head at one beat per 1 / Rate seconds. They sit Spacing apart, counted
 * back from the head, so their speed (Spacing * Rate) and the beat do not depend on the fill's length.
 */
namespace FHudEnergyFlow
{
	/** The x of each pulse's front between TailX and HeadX, nearest the head first. */
	TArray<float> PulseFronts(float Clock, float Rate, float Spacing, float TailX, float HeadX);

	/** Seconds since the last pulse reached the head. */
	float SinceArrival(float Clock, float Rate);
}

/** An opacity that eases out towards shown or hidden and lands there after about FadeTime. */
struct FHudFade
{
	float Opacity = 0.f;

	void Update(bool bShown, float Dt, float FadeTime);
};

/**
 * The speed requirement at the top of the HUD. While arming it shows the intro text; while judged, the bar and, under
 * the threshold, the countdown; once failed, the failure text until the cargo leaves the ship. Each part fades.
 */
struct FHudSpeedRequirementState
{
	FHudSpeedRequirementTuning Tuning;

	/** The last active requirement; it stays drawn while its parts fade out. */
	FHudSpeedRequirement Shown;
	/** The last countdown value, drawn while the countdown fades out. */
	float ShownGraceLeftS = 0.f;
	/** Real seconds; drives the fill's blink and its energy flow. */
	float Clock = 0.f;

	FHudFade Intro;
	FHudFade Bar;
	FHudFade Alert;
	FHudFade Failed;

	void Reset();
	void Update(const FHudSpeedRequirement& In, float Dt);

	bool IsVisible() const;

	/** Judged under the threshold and not failed yet (or, with a time limit, under the warning share of it): the bar blinks red. */
	bool IsWarning() const;

	/** The share of the time limit left, 0 to 1; 1 without a limit. */
	float TimeLeftFraction() const;

	/** The fill's blink while warning; 1 otherwise. */
	float FillBlinkAlpha() const;
};

/** A new session starts from nothing: the combo row, its rows and ghost go; the energy bar starts at Energy01. */
void HudResetForNewSession(FHudComboState& Combo, FHudInstrumentState& Instrument, float Energy01);
