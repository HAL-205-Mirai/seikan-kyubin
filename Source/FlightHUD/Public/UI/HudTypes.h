#pragma once

#include "CoreMinimal.h"
#include "Layout/Geometry.h"
#include "HudTypes.generated.h"

/** What the camera and the ship are doing; decides which HUD layers draw. */
UENUM(BlueprintType)
enum class EHudMode : uint8
{
	Flight,
	Aiming,
	FreeCam,
};

/** Flavour of a score event: only a delivery shows its chain count, and NearMiss means any non-delivery event. A combo interrupt travels in FHudSettle::bInterrupt. */
enum class EHudEventKind : uint8
{
	Delivery,
	NearMiss,
};

/** Timing and motion of the combo row, the event list and the settle ghost. Times are seconds. */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudComboTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Combo Row", meta = (ClampMin = 0))
	float PoolCountTime = 0.3f;

	/** How long the mult punch takes to settle after the mult rises. */
	UPROPERTY(EditAnywhere, Category = "Combo Row", meta = (ClampMin = 0))
	float PunchTime = 0.15f;

	/** Extra mult scale at the start of a punch: 0.25 draws it 25 % larger. */
	UPROPERTY(EditAnywhere, Category = "Combo Row", meta = (ClampMin = 0))
	float PunchScale = 0.25f;

	/** The timer bar blinks once its time left is below this. */
	UPROPERTY(EditAnywhere, Category = "Combo Row", meta = (ClampMin = 0))
	float TimerBlinkBelow = 1.f;

	/** One on beat plus one off beat. */
	UPROPERTY(EditAnywhere, Category = "Combo Row", meta = (ClampMin = 0.01))
	float TimerBlinkPeriod = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Combo Row", meta = (ClampMin = 0, ClampMax = 1))
	float TimerBlinkOffAlpha = 0.2f;

	/** Gap between two queued events appearing. */
	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 0))
	float EventInterval = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 0.01))
	float EventEntryTime = 0.2f;

	/** A new row starts this much larger and shrinks to 1 over the entry. */
	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 0))
	float EventEntryScale = 1.5f;

	/** A new row starts this far below its slot, in design units. */
	UPROPERTY(EditAnywhere, Category = "Event List")
	float EventEntryOffset = 12.f;

	/** A row is removed this long after it appears; it fades out over the last EventFadeTime. */
	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 0))
	float EventLife = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 0.01))
	float EventFadeTime = 0.3f;

	/** Time constant of a row gliding to its new slot. */
	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 0.001))
	float EventSlideTime = 0.0667f;

	UPROPERTY(EditAnywhere, Category = "Event List", meta = (ClampMin = 1))
	int32 MaxEvents = 3;

	/** Per slot from the newest; slots past the end use the last entry. */
	UPROPERTY(EditAnywhere, Category = "Event List")
	TArray<float> LadderScale = { 1.f, 0.85f, 0.7f };

	UPROPERTY(EditAnywhere, Category = "Event List")
	TArray<float> LadderOpacity = { 1.f, 0.7f, 0.45f };

	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float GhostCountTime = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float GhostFlyStart = 0.6f;

	/** The ghost lands now; the total starts counting only then. */
	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float GhostLife = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float TotalCountTime = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float InterruptShakeTime = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float InterruptShakeHz = 25.f;

	/** In design units. */
	UPROPERTY(EditAnywhere, Category = "Settle", meta = (ClampMin = 0))
	float InterruptShakeAmplitude = 3.f;
};

/** Which pop-up title the banner above the combo row slams in. */
enum class EHudBannerKind : uint8
{
	Pickup,
	Delivery,
	PerfectDelivery,
	/** The pickup of cargo with a requirement. */
	RulePickup,
	/** The delivery of cargo whose requirement failed. */
	RuleFailedDelivery,
	/** The pickup of cargo with a time limit. */
	TimeLimitPickup,
};

/** A banner the game asks for: the style, and optionally the word instead of the style's own. */
struct FHudBannerRequest
{
	EHudBannerKind Kind = EHudBannerKind::Delivery;
	/** Empty: the kind's own text from the widget. */
	FText Text;

	FHudBannerRequest() = default;
	FHudBannerRequest(EHudBannerKind InKind, FText InText = FText()) : Kind(InKind), Text(MoveTemp(InText)) {}
};

/** How hard one banner kind lands; a more rewarding event slams from larger and shakes more. */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudBannerIntensity
{
	GENERATED_BODY()

	/** The title shrinks from this scale to 1 over the slam. */
	UPROPERTY(EditAnywhere, Category = "Banner", meta = (ClampMin = 1))
	float SlamStartScale = 3.f;

	/** In design units; 0 lands without a shake. */
	UPROPERTY(EditAnywhere, Category = "Banner", meta = (ClampMin = 0))
	float ShakeAmplitude = 4.f;
};

/** Motion of the banner's slam-in title. Times are seconds from the banner's start, in real time. */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudBannerTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Intensity")
	FHudBannerIntensity Pickup = { 2.f, 0.f };

	UPROPERTY(EditAnywhere, Category = "Intensity")
	FHudBannerIntensity Delivery = { 3.f, 4.f };

	UPROPERTY(EditAnywhere, Category = "Intensity")
	FHudBannerIntensity PerfectDelivery = { 3.5f, 6.f };

	/** The title shrinks to scale 1 over this; it lands at the end. */
	UPROPERTY(EditAnywhere, Category = "Slam", meta = (ClampMin = 0.01))
	float SlamTime = 0.2f;

	/** Ease-in power of the shrink: higher holds the title large longer, then slams it down faster. */
	UPROPERTY(EditAnywhere, Category = "Slam", meta = (ClampMin = 1))
	float SlamEaseExponent = 3.f;

	UPROPERTY(EditAnywhere, Category = "Slam", meta = (ClampMin = 0))
	float FadeInTime = 0.2f;

	/** Ease-in power of the fade-in: the large title stays faint and turns solid as it lands. */
	UPROPERTY(EditAnywhere, Category = "Slam", meta = (ClampMin = 1))
	float FadeInEaseExponent = 2.f;

	/** Copies that trail the shrinking title as its motion blur; they go when it lands. */
	UPROPERTY(EditAnywhere, Category = "Trail", meta = (ClampMin = 0))
	int32 TrailCount = 3;

	/** Each copy lags the one before by this share of the slam. */
	UPROPERTY(EditAnywhere, Category = "Trail", meta = (ClampMin = 0, ClampMax = 1))
	float TrailLag = 0.14f;

	/** The copy nearest the title has TrailCount times this share of the title's opacity; each further copy one step less. */
	UPROPERTY(EditAnywhere, Category = "Trail", meta = (ClampMin = 0, ClampMax = 1))
	float TrailOpacityStep = 0.1f;

	/** The shake holds each random offset for one step of 1 / ShakeStepsPerSecond, decaying to 0 over the steps. */
	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = 0))
	int32 ShakeSteps = 4;

	UPROPERTY(EditAnywhere, Category = "Shake", meta = (ClampMin = 1))
	float ShakeStepsPerSecond = 24.f;

	UPROPERTY(EditAnywhere, Category = "Fade Out", meta = (ClampMin = 0))
	float FadeOutStart = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Fade Out", meta = (ClampMin = 0.01))
	float FadeOutTime = 0.3f;
};

/**
 * The round opening's timeline. Times are seconds from the opening's start, in game time; every part fades out over
 * the opening's last FadeOutTime. The title slams in with the banner's slam motion at Title's intensity.
 */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudRoundIntroTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Subtitle", meta = (ClampMin = 0))
	float SubtitleFadeInStart = 0.f;

	UPROPERTY(EditAnywhere, Category = "Subtitle", meta = (ClampMin = 0))
	float SubtitleFadeInTime = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Title", meta = (ClampMin = 0))
	float TitleStart = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Title")
	FHudBannerIntensity Title = { 3.f, 4.f };

	/** The time limit line. */
	UPROPERTY(EditAnywhere, Category = "Info", meta = (ClampMin = 0))
	float InfoFadeInStart = 1.f;

	UPROPERTY(EditAnywhere, Category = "Info", meta = (ClampMin = 0))
	float InfoFadeInTime = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Hint", meta = (ClampMin = 0))
	float HintFadeInStart = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Hint", meta = (ClampMin = 0))
	float HintFadeInTime = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Fade Out", meta = (ClampMin = 0))
	float FadeOutTime = 1.f;

	/** The rest of the HUD fades in over this once the opening ends. */
	UPROPERTY(EditAnywhere, Category = "HUD Reveal", meta = (ClampMin = 0))
	float HudRevealTime = 1.f;
};

/**
 * The round's closing timeline. Times are seconds from the countdown reaching zero, in game time. The title slams in with
 * the banner's slam motion at Title's intensity. The closing fades out and the HUD comes back until an ending scene
 * takes over from it.
 */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudRoundEndTuning
{
	GENERATED_BODY()

	/** The rest of the HUD fades out over this from the end. */
	UPROPERTY(EditAnywhere, Category = "HUD Hide", meta = (ClampMin = 0))
	float HudHideTime = 1.f;

	UPROPERTY(EditAnywhere, Category = "Subtitle", meta = (ClampMin = 0))
	float SubtitleFadeInStart = 1.f;

	UPROPERTY(EditAnywhere, Category = "Subtitle", meta = (ClampMin = 0))
	float SubtitleFadeInTime = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Title", meta = (ClampMin = 0))
	float TitleStart = 1.2f;

	UPROPERTY(EditAnywhere, Category = "Title")
	FHudBannerIntensity Title = { 3.f, 4.f };

	UPROPERTY(EditAnywhere, Category = "Message", meta = (ClampMin = 0))
	float MessageFadeInStart = 2.f;

	UPROPERTY(EditAnywhere, Category = "Message", meta = (ClampMin = 0))
	float MessageFadeInTime = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Fade Out", meta = (ClampMin = 0))
	float FadeOutStart = 4.f;

	UPROPERTY(EditAnywhere, Category = "Fade Out", meta = (ClampMin = 0))
	float FadeOutTime = 1.f;

	/** The rest of the HUD fades back in from this time, over HudRevealTime. */
	UPROPERTY(EditAnywhere, Category = "HUD Reveal", meta = (ClampMin = 0))
	float HudRevealStart = 5.f;

	UPROPERTY(EditAnywhere, Category = "HUD Reveal", meta = (ClampMin = 0))
	float HudRevealTime = 1.f;
};

/** The speed requirement bar's timing, in real time. */
USTRUCT(BlueprintType)
struct FLIGHTHUD_API FHudSpeedRequirementTuning
{
	GENERATED_BODY()

	/** One on-off cycle of the bar while the ship is under the threshold. */
	UPROPERTY(EditAnywhere, Category = "Warning", meta = (ClampMin = 0))
	float BlinkPeriod = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Warning", meta = (ClampMin = 0, ClampMax = 1))
	float BlinkOffAlpha = 0.2f;

	/** The ease-out fade of the intro text, the bar, the countdown and the failure text, in and out. */
	UPROPERTY(EditAnywhere, Category = "Fade", meta = (ClampMin = 0.01))
	float FadeTime = 0.15f;

	/** At or over this share of the time limit left the fill is green; under it, yellow. */
	UPROPERTY(EditAnywhere, Category = "Time Limit", meta = (ClampMin = 0, ClampMax = 1))
	float TimeLimitSafeFraction = 0.7f;

	/** Under this share of the time limit left the fill is red and blinks. */
	UPROPERTY(EditAnywhere, Category = "Time Limit", meta = (ClampMin = 0, ClampMax = 1))
	float TimeLimitWarningFraction = 0.3f;
};

/** A cargo requirement to keep a speed or to deliver in time, as the game hands it to the HUD; inactive hides the bar. */
struct FHudSpeedRequirement
{
	bool bActive = false;
	/** Before the judging starts: the HUD shows the intro text instead of the bar. */
	bool bArming = false;
	float ThresholdSpeed = 0.f;
	/** Seconds left before the failure while the ship is judged under the threshold; unset otherwise. */
	TOptional<float> GraceLeftS;
	bool bFailed = false;
	/** The title takes the bar's place: no bar, no tick and no alert line. */
	bool bTextOnly = false;
	/** Set in time-limit mode: seconds left of the countdown. ThresholdSpeed and GraceLeftS are unused then. */
	TOptional<float> TimeLeftS;
	/** The countdown's length in time-limit mode. */
	float TimeLimitS = 0.f;
	/** The finished words; empty keeps the widget's own (Designer preview). */
	FText IntroText;
	FText TitleText;
	FText FailedText;
	/** Under the bar while the ship is too slow; {0} is the seconds left, which the HUD holds through the fade. */
	FText AlertFormat;
};

/** A carried order's special objective as two lines, as the game hands it to the HUD; hidden when it has none. */
struct FHudObjectiveText
{
	bool bVisible = false;
	FText Title;
	FText Detail;
};

/** One score event as handed to the HUD. The HUD only formats it; it never scores. */
struct FHudEventLine
{
	FString Label;
	float Base = 0.f;
	EHudEventKind Kind = EHudEventKind::Delivery;
	int32 Chain = 1;
	/** Below 1 when a failed cargo requirement cut the points; Base already includes it. */
	float PenaltyScale = 1.f;
};

/** A settle worth showing: the score that arrived, and whether a planet collision interrupted the combo. The score is paid either way. */
struct FHudSettle
{
	float Score = 0.f;
	bool bInterrupt = false;
};

/** A tracked target already projected to screen pixels by the feeding system. */
struct FHudAimRing
{
	FVector2f ScreenPos = FVector2f::ZeroVector;
	float ProjectedRadiusPx = 0.f;

	/** Seconds since the target was acquired; the feed owns it, so the ring shows the same lock the gameplay fires on. */
	float Age = 0.f;
};

/** The TRACK frame round the viewport centre, in design units; targeting and the overlay share it. */
struct FHudAimFrame
{
	static constexpr float HalfWidth = 180.f;
	static constexpr float HalfHeight = 101.25f;
	static constexpr float Corner = 14.f;
};

/**
 * Everything the HUD reads for one frame. Values the game does not have yet keep these defaults: the HUD shows
 * them as they are and never invents its own.
 */
struct FHudFrameInput
{
	EHudMode Mode = EHudMode::Flight;
	float HeadingDeg = 0.f;
	float Speed = 0.f;
	float Distance = 18.f;

	/** The ship's world Z in metres: not AltitudeM, which is above the ground. The HUD turns it into Distance. */
	float ShipWorldZM = 0.f;
	float DistanceToSystemCentreM = 0.f;

	float Energy01 = 1.f;
	int32 CargoCount = 5;
	int32 CargoMax = 5;

	/** Loaded is not count >= max: the stub shows 5 of 5 while nothing is loaded. A real cargo system sets this. */
	bool bCargoFull = false;

	float Score = 0.f;
	int32 Pool = 0;
	float Mult = 1.f;
	float ComboTimeLeft = 0.f;
	bool bComboActive = false;

	/** The combo window the timer bar fills against; a game rule, fed with the other score values. */
	float ComboWindowSeconds = 3.f;

	/** Highest mult the rules allow; the row shows the mult at cap when it reaches this. */
	float MultMax = 5.f;

	/** A new session: the combo row, the rows, the ghost, the rings and the energy bar start over from Energy01. */
	bool bReset = false;

	FString Status;

	TArray<FHudEventLine> NewEvents;

	/** Banners triggered this frame, oldest first; the last one is shown. */
	TArray<FHudBannerRequest> NewBanners;

	FHudSpeedRequirement SpeedRequirement;

	/** The carried order's special objective; hidden without one. */
	FHudObjectiveText Objective;

	/** The game round's time left; the full length while the round countdown is off. */
	float RoundTimeLeftS = 0.f;

	/** The round's full length, for the opening's time limit line. */
	float RoundDurationS = 0.f;

	/** Seconds since the round opening began, in game time; it keeps counting after the opening. Unset: no opening. */
	TOptional<float> RoundIntroAgeS;
	float RoundIntroDurationS = 0.f;

	/** The round waits to begin; the HUD that follows the round stays hidden. */
	bool bRoundWaiting = false;

	/** Seconds since the round's countdown reached zero, in game time. Unset: the round has not ended. */
	TOptional<float> RoundEndAgeS;

	/** The game moves on after the round's closing, so the HUD that follows the round does not come back. */
	bool bRoundEndHoldsHudHidden = false;

	bool bSettle = false;
	FHudSettle Settle;
	TArray<FHudAimRing> Rings;
};

/**
 * The HUD's three coordinate spaces and the conversions between them.
 *
 * design   960 x 540, origin top left; scaled by S and letterboxed by Offset.
 * screen   viewport pixels; S is not involved.
 * local    what Slate's MakeText / MakeLines / vertices actually take.
 */
struct FHudMetrics
{
	static constexpr float DesignW = 960.f;
	static constexpr float DesignH = 540.f;

	/** Absolute pixels. */
	FVector2f ViewportPx = FVector2f::ZeroVector;

	/** AllottedGeometry.Scale: the project sets no UIScaleRule, so this is not 1. */
	float SlateScale = 1.f;

	/** min(w / 960, h / 540). */
	float S = 1.f;

	FVector2f Offset = FVector2f::ZeroVector;

	/** Absolute position of the HUD root; absolute space is the desktop, so a PIE viewport does not start at zero. */
	FVector2f ViewportOriginPx = FVector2f::ZeroVector;

	void Update(const FGeometry& Geo)
	{
		const FVector2f Size(Geo.GetAbsoluteSize());
		ViewportPx = Size;
		ViewportOriginPx = FVector2f(Geo.GetAbsolutePosition());
		SlateScale = FMath::Max(Geo.GetAccumulatedLayoutTransform().GetScale(), KINDA_SMALL_NUMBER);
		S = FMath::Min(Size.X / DesignW, Size.Y / DesignH);
		Offset = (Size - FVector2f(DesignW, DesignH) * S) * 0.5f;
	}

	FVector2f FromDesign(float X, float Y) const { return (Offset + FVector2f(X, Y) * S) / SlateScale; }
	FVector2f FromScreen(float X, float Y) const { return FVector2f(X, Y) / SlateScale; }
	/** Viewport pixels to absolute space, for FGeometry::AbsoluteToLocal. */
	FVector2D ScreenToAbsolute(float X, float Y) const { return FVector2D(ViewportOriginPx + FVector2f(X, Y)); }
	float DesignLen(float Units) const { return Units * S / SlateScale; }
	float ScreenLen(float Px) const { return Px / SlateScale; }
	float FontSize(float DesignPx) const { return DesignPx * S / SlateScale; }
};
