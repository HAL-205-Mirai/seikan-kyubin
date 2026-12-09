#include "UI/HudState.h"

float FHudMath::Wrap180(float Deg)
{
	float Wrapped = FMath::Fmod(Deg + 180.f, 360.f);
	if (Wrapped <= 0.f)
	{
		Wrapped += 360.f;
	}
	return Wrapped - 180.f;
}

float FHudEase::CubicOut(float T)
{
	const float Clamped = FMath::Clamp(T, 0.f, 1.f);
	const float Remaining = 1.f - Clamped;
	return 1.f - Remaining * Remaining * Remaining;
}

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

FString FHudFormat::Heading(float Deg)
{
	float Yaw = FMath::Fmod(FMath::Fmod(Deg, 360.f) + 360.f, 360.f);
	int32 Shown = FMath::RoundToInt(Yaw) % 360;
	if (Shown < 0)
	{
		Shown += 360;
	}
	return FString::Printf(TEXT("%03d"), Shown);
}

FString FHudFormat::Speed(float Value)
{
	return FString::Printf(TEXT("%.1f"), Value);
}

FString FHudFormat::Radius(float Distance)
{
	return FString::Printf(TEXT("%03d"), FMath::RoundToInt(Distance));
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

FString FHudFormat::Compass(float Deg)
{
	static const TCHAR* const Names[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
	// Round the quotient, not the degrees: the sector boundaries are at ±22.5, ±67.5, ...
	const int32 Index = ((FMath::RoundToInt(Deg / 45.f) % 8) + 8) % 8;
	return Names[Index];
}

FString FHudFormat::RoundTime(float Seconds)
{
	// Nearest, not floor: a float such as 134.221 is stored just below it and would show 134.220.
	const int64 Ms = FMath::Max<int64>(0, int64(FMath::RoundToDouble(double(Seconds) * 1000.0)));
	return FString::Printf(TEXT("%02lld:%02lld.%03lld"), Ms / 60000, Ms / 1000 % 60, Ms % 1000);
}

FString FHudFormat::TimeLimit(float Seconds)
{
	const int32 Total = FMath::Max(0, FMath::RoundToInt32(Seconds));
	const int32 Minutes = Total / 60;
	const int32 Rest = Total % 60;
	if (Minutes == 0)
	{
		return FString::Printf(TEXT("%d秒"), Rest);
	}
	return Rest == 0 ? FString::Printf(TEXT("%d分"), Minutes) : FString::Printf(TEXT("%d分%02d秒"), Minutes, Rest);
}

void FHudInstrumentState::Update(float Ratio01, float Dt)
{
	const float Ratio = FMath::Clamp(Ratio01, 0.f, 1.f);
	DisplayEnergy += (Ratio - DisplayEnergy) * (1.f - FMath::Exp(-Dt / 0.25f));
	if (FMath::Abs(Ratio - DisplayEnergy) < 0.0005f)
	{
		DisplayEnergy = Ratio;
	}
}

namespace
{
	float LadderStep(const TArray<float>& Ladder, int32 Index)
	{
		return Ladder.IsEmpty() ? 1.f : Ladder[FMath::Clamp(Index, 0, Ladder.Num() - 1)];
	}
}

float FHudCountUp::Value() const
{
	return FMath::Lerp(From, To, FHudEase::CubicOut(Duration > 0.f ? Age / Duration : 1.f));
}

void FHudCountUp::Retarget(float Target)
{
	if (Target < To)
	{
		Snap(Target);
	}
	else if (Target > To)
	{
		From = Value();
		To = Target;
		Age = 0.f;
	}
}

void FHudCountUp::Snap(float Target)
{
	From = Target;
	To = Target;
	Age = 0.f;
}

void FHudComboState::Reset()
{
	Pool.Snap(0.f);
	Total.Snap(0.f);
	GhostCount.Snap(0.f);
	TotalHold = 0.f;
	Punch = 0.f;
	Blink = 0.f;
	LastMult = 1.f;
	Events.Reset();
	PendingEvents.Reset();
	EventCooldown = 0.f;
	bGhost = false;
	GhostAge = 0.f;
	bGhostInterrupt = false;
	bGhostJustLanded = false;
	bGhostFading = false;
	GhostFadeAge = 0.f;
}

void FHudComboState::Push(const FHudEventLine& Line)
{
	// A combo opened behind a ghost shows from its current state at the landing; its events are not shown.
	if (bGhost)
	{
		return;
	}
	PendingEvents.Add(Line);
}

void FHudComboState::HoldEventsEntered()
{
	for (FHudComboEvent& Event : Events)
	{
		Event.Age = Tuning.EventEntryTime;
		Event.Y = EventTop + Event.Index * EventStep;
	}
}

void FHudComboState::ShowNextPendingEvent(float Dt)
{
	EventCooldown = FMath::Max(0.f, EventCooldown - Dt);
	if (EventCooldown <= 0.f && !PendingEvents.IsEmpty())
	{
		ShowEvent(PendingEvents[0]);
		PendingEvents.RemoveAt(0);
		EventCooldown = Tuning.EventInterval;
	}
}

void FHudComboState::ShowEvent(const FHudEventLine& Line)
{
	for (FHudComboEvent& Existing : Events)
	{
		++Existing.Index;
	}
	FHudComboEvent& Event = Events.InsertDefaulted_GetRef(0);
	Event.Text = FHudFormat::EventLine(Line);
	Event.Index = 0;
	Event.Y = EventTop;
	while (Events.Num() > FMath::Max(1, Tuning.MaxEvents))
	{
		Events.RemoveAt(Events.Num() - 1);
	}
}

void FHudComboState::Settle(float InScore, bool bInterrupt)
{
	// The rows belong to the combo that ends here; a new combo starts a fresh list.
	Events.Reset();
	PendingEvents.Reset();
	EventCooldown = 0.f;

	bGhost = true;
	GhostAge = 0.f;
	bGhostFading = false;
	GhostCount.Duration = Tuning.GhostCountTime;
	GhostCount.Snap(Pool.Value());
	GhostCount.Retarget(InScore);
	bGhostInterrupt = bInterrupt;
	TotalHold = Tuning.GhostLife;
}

void FHudComboState::Update(float Dt, float TotalScore, float InPool, float Mult)
{
	Pool.Duration = Tuning.PoolCountTime;
	Total.Duration = Tuning.TotalCountTime;
	GhostCount.Duration = Tuning.GhostCountTime;

	// A combo opened behind a ghost is not on screen yet, so it shows its current pool at the landing.
	if (bGhost)
	{
		Pool.Snap(InPool);
	}
	else
	{
		Pool.Retarget(InPool);
		Pool.Age += Dt;
	}

	// The hold eats the frame's time first, so the total starts counting only once the ghost has landed.
	float Remaining = Dt;
	if (TotalHold > 0.f)
	{
		const float Used = FMath::Min(TotalHold, Remaining);
		TotalHold -= Used;
		Remaining -= Used;
	}
	if (TotalScore < Total.To || TotalHold <= 0.f)
	{
		Total.Retarget(TotalScore);
	}
	Total.Age += Remaining;

	if (Mult > LastMult + KINDA_SMALL_NUMBER)
	{
		Punch = 1.f;
	}
	LastMult = Mult;
	Punch = Tuning.PunchTime > 0.f ? FMath::Max(0.f, Punch - Dt / Tuning.PunchTime) : 0.f;

	Blink += Dt;

	ShowNextPendingEvent(Dt);
	for (int32 Index = Events.Num() - 1; Index >= 0; --Index)
	{
		FHudComboEvent& Event = Events[Index];
		Event.Age += Dt;
		if (Event.Age >= Tuning.EventLife)
		{
			Events.RemoveAt(Index);
		}
	}
	for (FHudComboEvent& Event : Events)
	{
		const float Target = EventTop + Event.Index * EventStep;
		Event.Y += (Target - Event.Y) * (1.f - FMath::Exp(-Dt / Tuning.EventSlideTime));
	}

	bGhostJustLanded = false;
	if (bGhostFading)
	{
		GhostFadeAge += Dt;
		bGhostFading = GhostFadeAge < Tuning.GhostFadeTime;
	}
	if (bGhost)
	{
		GhostAge += Dt;
		GhostCount.Age += Dt;
		if (GhostAge >= Tuning.GhostLife)
		{
			bGhost = false;
			bGhostJustLanded = true;
			GhostAge = 0.f;
			bGhostFading = Tuning.GhostFadeTime > 0.f;
			GhostFadeAge = 0.f;
		}
	}
}

float FHudComboState::EventScale(const FHudComboEvent& Event) const
{
	const float Entry = FMath::Lerp(Tuning.EventEntryScale, 1.f, FHudEase::CubicOut(Event.Age / Tuning.EventEntryTime));
	return Entry * LadderStep(Tuning.LadderScale, Event.Index);
}

float FHudComboState::EventOffset(const FHudComboEvent& Event) const
{
	return FMath::Lerp(Tuning.EventEntryOffset, 0.f, FHudEase::CubicOut(Event.Age / Tuning.EventEntryTime));
}

float FHudComboState::EventOpacity(const FHudComboEvent& Event) const
{
	const float FadeStart = Tuning.EventLife - Tuning.EventFadeTime;
	const float Fade = 1.f - FMath::Clamp((Event.Age - FadeStart) / Tuning.EventFadeTime, 0.f, 1.f);
	return Fade * LadderStep(Tuning.LadderOpacity, Event.Index);
}

float FHudComboState::TimerAlpha(float TimeLeft) const
{
	if (Tuning.TimerBlinkPeriod <= 0.f)
	{
		return 1.f; // No period, no blink; FMath::Fmod would ensure and return 0 every frame.
	}
	const bool bBlinkOn = FMath::Fmod(Blink, Tuning.TimerBlinkPeriod) < Tuning.TimerBlinkPeriod * 0.5f;
	return TimeLeft < Tuning.TimerBlinkBelow && !bBlinkOn ? Tuning.TimerBlinkOffAlpha : 1.f;
}

float FHudComboState::GhostFly() const
{
	if (!bGhost)
	{
		return bGhostFading ? 1.f : 0.f;
	}
	const float FlyTime = Tuning.GhostLife - Tuning.GhostFlyStart;
	return FlyTime > 0.f ? FMath::Clamp((GhostAge - Tuning.GhostFlyStart) / FlyTime, 0.f, 1.f) : float(GhostAge >= Tuning.GhostFlyStart);
}

float FHudComboState::GhostOpacity() const
{
	if (bGhost)
	{
		return 1.f;
	}
	return bGhostFading ? 1.f - FMath::Clamp(GhostFadeAge / Tuning.GhostFadeTime, 0.f, 1.f) : 0.f;
}

float FHudComboState::GhostShake() const
{
	if (!bGhostInterrupt || GhostAge >= Tuning.InterruptShakeTime)
	{
		return 0.f;
	}
	const float Decay = 1.f - GhostAge / Tuning.InterruptShakeTime;
	return FMath::Sin(GhostAge * 2.f * PI * Tuning.InterruptShakeHz) * Tuning.InterruptShakeAmplitude * Decay;
}

void HudResetForNewSession(FHudComboState& Combo, FHudInstrumentState& Instrument, float Energy01)
{
	Combo.Reset();
	Instrument.Reset(Energy01);
}

namespace
{
	/** A fixed pseudo-random value in [-1, 1] per shake step, so every frame of one step holds the same offset. */
	float ShakeNoise(float Seed)
	{
		return FMath::Frac(FMath::Sin(Seed * 127.1f + 311.7f) * 43758.5453f) * 2.f - 1.f;
	}
}

EHudSpeedMargin FHudSpeedMargin::Of(bool bWarning, float Speed, float ThresholdSpeed, float RiskyMarginSpeed)
{
	if (bWarning)
	{
		return EHudSpeedMargin::Warning;
	}
	return Speed >= ThresholdSpeed + RiskyMarginSpeed ? EHudSpeedMargin::Safe : EHudSpeedMargin::Risky;
}

EHudSpeedMargin FHudSpeedMargin::OfTimeLeft(float Fraction, float SafeFraction, float WarningFraction)
{
	if (Fraction >= SafeFraction)
	{
		return EHudSpeedMargin::Safe;
	}
	return Fraction < WarningFraction ? EHudSpeedMargin::Warning : EHudSpeedMargin::Risky;
}

TArray<float> FHudEnergyFlow::PulseFronts(float Clock, float Rate, float Spacing, float TailX, float HeadX)
{
	TArray<float> Fronts;
	if (Spacing <= 0.f)
	{
		return Fronts;
	}
	const float BeatLeft = 1.f - FMath::Frac(Clock * Rate);
	for (float Front = HeadX - BeatLeft * Spacing; Front > TailX; Front -= Spacing)
	{
		Fronts.Add(Front);
	}
	return Fronts;
}

float FHudEnergyFlow::SinceArrival(float Clock, float Rate)
{
	return Rate > 0.f ? FMath::Frac(Clock * Rate) / Rate : Clock;
}

void FHudFade::Update(bool bShown, float Dt, float FadeTime)
{
	// An exponential approach eases out both ways and stays continuous when the target flips mid-fade.
	constexpr float GapLeftAtFadeTime = 0.01f;
	constexpr float SnapGap = 0.02f;
	const float Target = bShown ? 1.f : 0.f;
	const float Rate = -FMath::Loge(GapLeftAtFadeTime) / FMath::Max(FadeTime, KINDA_SMALL_NUMBER);
	Opacity = FMath::Lerp(Opacity, Target, 1.f - FMath::Exp(-Rate * Dt));
	if (FMath::Abs(Target - Opacity) < SnapGap)
	{
		Opacity = Target;
	}
}

void FHudSpeedRequirementState::Reset()
{
	Shown = FHudSpeedRequirement();
	ShownGraceLeftS = 0.f;
	Clock = 0.f;
	Intro = Bar = Alert = Failed = FHudFade();
}

void FHudSpeedRequirementState::Update(const FHudSpeedRequirement& In, float Dt)
{
	Clock += Dt;
	if (In.bActive)
	{
		Shown = In;
		ShownGraceLeftS = In.GraceLeftS.Get(ShownGraceLeftS);
	}
	const bool bJudging = In.bActive && !In.bArming && !In.bFailed;
	Intro.Update(In.bActive && In.bArming && !In.bFailed, Dt, Tuning.FadeTime);
	Bar.Update(bJudging, Dt, Tuning.FadeTime);
	Alert.Update(bJudging && In.GraceLeftS.IsSet(), Dt, Tuning.FadeTime);
	Failed.Update(In.bActive && In.bFailed, Dt, Tuning.FadeTime);
}

bool FHudSpeedRequirementState::IsVisible() const
{
	return Intro.Opacity > 0.f || Bar.Opacity > 0.f || Alert.Opacity > 0.f || Failed.Opacity > 0.f;
}

bool FHudSpeedRequirementState::IsWarning() const
{
	const bool bUnderWarning = Shown.TimeLeftS.IsSet() ? TimeLeftFraction() < Tuning.TimeLimitWarningFraction : Shown.GraceLeftS.IsSet();
	return bUnderWarning && !Shown.bArming && !Shown.bFailed;
}

float FHudSpeedRequirementState::TimeLeftFraction() const
{
	if (Shown.TimeLimitS <= 0.f)
	{
		return 1.f;
	}
	return FMath::Clamp(Shown.TimeLeftS.Get(Shown.TimeLimitS) / Shown.TimeLimitS, 0.f, 1.f);
}

float FHudSpeedRequirementState::FillBlinkAlpha() const
{
	if (!IsWarning() || Tuning.BlinkPeriod <= 0.f)
	{
		return 1.f;
	}
	const bool bBlinkOn = FMath::Fmod(Clock, Tuning.BlinkPeriod) < Tuning.BlinkPeriod * 0.5f;
	return bBlinkOn ? 1.f : Tuning.BlinkOffAlpha;
}

void FHudBannerState::Reset()
{
	Kind.Reset();
	Text = FText();
	Age = 0.f;
	bSlamStartPending = false;
	bSlamJustStarted = false;
	bSlamJustLanded = false;
}

void FHudBannerState::Show(const FHudBannerRequest& Request)
{
	Kind = Request.Kind;
	Text = Request.Text;
	Age = 0.f;
	bSlamStartPending = true;
}

void FHudBannerState::Update(float Dt)
{
	bSlamJustStarted = false;
	bSlamJustLanded = false;
	if (!Kind)
	{
		return;
	}
	bSlamJustStarted = bSlamStartPending;
	bSlamStartPending = false;
	const float AgeBefore = Age;
	Age += Dt;
	bSlamJustLanded = AgeBefore < Tuning.SlamTime && Age >= Tuning.SlamTime;
	if (Age >= Tuning.FadeOutStart + Tuning.FadeOutTime)
	{
		Reset();
	}
}

const FHudBannerIntensity& FHudBannerState::Intensity() const
{
	switch (Kind.Get(EHudBannerKind::Delivery))
	{
	case EHudBannerKind::Pickup:
	case EHudBannerKind::RulePickup:
	case EHudBannerKind::TimeLimitPickup:
		return Tuning.Pickup;
	case EHudBannerKind::PerfectDelivery:
		return Tuning.PerfectDelivery;
	default:
		return Tuning.Delivery;
	}
}

namespace
{
	float SlamProgress(const FHudBannerTuning& Tuning, float Age)
	{
		return FMath::Clamp(Age / Tuning.SlamTime, 0.f, 1.f);
	}

	float SlamScaleAtProgress(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Progress)
	{
		const float Eased = FMath::Pow(FMath::Clamp(Progress, 0.f, 1.f), Tuning.SlamEaseExponent);
		return FMath::Lerp(Intensity.SlamStartScale, 1.f, Eased);
	}

	/** Ease-in cubic from 1 to 0 over FadeTime from FadeStart, the closing fade both titles use. */
	float FadeOutFrom(float Age, float FadeStart, float FadeTime)
	{
		const float FadeOut = FadeTime > 0.f ? FMath::Clamp((Age - FadeStart) / FadeTime, 0.f, 1.f) : float(Age >= FadeStart);
		return 1.f - FadeOut * FadeOut * FadeOut;
	}
}

float FHudSlamIn::Scale(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Age)
{
	return SlamScaleAtProgress(Tuning, Intensity, SlamProgress(Tuning, Age));
}

float FHudSlamIn::FadeIn(const FHudBannerTuning& Tuning, float Age)
{
	const float FadeInProgress = Tuning.FadeInTime > 0.f ? FMath::Clamp(Age / Tuning.FadeInTime, 0.f, 1.f) : float(Age >= 0.f);
	return FMath::Pow(FadeInProgress, Tuning.FadeInEaseExponent);
}

float FHudSlamIn::TrailScale(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Age, int32 Copy)
{
	return SlamScaleAtProgress(Tuning, Intensity, SlamProgress(Tuning, Age) - Copy * Tuning.TrailLag);
}

float FHudSlamIn::TrailShare(const FHudBannerTuning& Tuning, float Age, int32 Copy)
{
	if (Copy < 1 || Copy > Tuning.TrailCount || SlamProgress(Tuning, Age) >= 1.f)
	{
		return 0.f;
	}
	return Tuning.TrailOpacityStep * float(Tuning.TrailCount + 1 - Copy);
}

FVector2f FHudSlamIn::ShakeOffset(const FHudBannerTuning& Tuning, const FHudBannerIntensity& Intensity, float Age)
{
	const float SinceLanding = Age - Tuning.SlamTime;
	if (SinceLanding < 0.f)
	{
		return FVector2f::ZeroVector;
	}
	const int32 Step = FMath::FloorToInt32(SinceLanding * Tuning.ShakeStepsPerSecond);
	if (Step >= Tuning.ShakeSteps)
	{
		return FVector2f::ZeroVector;
	}
	const float Decay = 1.f - float(Step) / float(Tuning.ShakeSteps);
	return FVector2f(ShakeNoise(Step * 3.1f + 1.f), ShakeNoise(Step * 5.7f + 10.f)) * Intensity.ShakeAmplitude * Decay;
}

float FHudBannerState::Scale() const
{
	return FHudSlamIn::Scale(Tuning, Intensity(), Age);
}

float FHudBannerState::Opacity() const
{
	if (!Kind)
	{
		return 0.f;
	}
	return FHudSlamIn::FadeIn(Tuning, Age) * FadeOutFrom(Age, Tuning.FadeOutStart, Tuning.FadeOutTime);
}

float FHudBannerState::TrailScale(int32 Copy) const
{
	return FHudSlamIn::TrailScale(Tuning, Intensity(), Age, Copy);
}

float FHudBannerState::TrailOpacity(int32 Copy) const
{
	return Kind ? FHudSlamIn::TrailShare(Tuning, Age, Copy) * Opacity() : 0.f;
}

FVector2f FHudBannerState::ShakeOffset() const
{
	return Kind ? FHudSlamIn::ShakeOffset(Tuning, Intensity(), Age) : FVector2f::ZeroVector;
}

void FHudRoundIntroState::Update(const TOptional<float>& InAge, float InDuration)
{
	LastAge = Age;
	Age = InAge;
	Duration = InDuration;
}

namespace
{
	/** A HUD first seen later than this after a time requests nothing: a late sound is worse than silence. */
	constexpr float LateStartLimitS = 0.25f;

	bool HasJustPassed(const TOptional<float>& Age, const TOptional<float>& LastAge, float Time)
	{
		if (!Age || *Age < Time)
		{
			return false;
		}
		return LastAge ? *LastAge < Time : *Age - Time < LateStartLimitS;
	}
}

bool FHudRoundIntroState::HasTitleSlamJustStarted() const
{
	return HasJustPassed(Age, LastAge, Tuning.TitleStart);
}

bool FHudRoundIntroState::HasTitleSlamJustLanded() const
{
	return HasJustPassed(Age, LastAge, Tuning.TitleStart + Slam.SlamTime);
}

bool FHudRoundEndState::HasTitleSlamJustStarted() const
{
	return HasJustPassed(Age, LastAge, Tuning.TitleStart);
}

bool FHudRoundEndState::HasTitleSlamJustLanded() const
{
	return HasJustPassed(Age, LastAge, Tuning.TitleStart + Slam.SlamTime);
}

bool FHudBannerState::HasSlamJustStarted() const
{
	return bSlamJustStarted;
}

bool FHudBannerState::HasSlamJustLanded() const
{
	return bSlamJustLanded;
}

EHudSound FHudBannerState::SlamStartSound() const
{
	return Kind.Get(EHudBannerKind::Delivery) == EHudBannerKind::PerfectDelivery ? EHudSound::PerfectDeliveryBannerSlamStart : EHudSound::BannerSlamStart;
}

EHudSound FHudBannerState::SlamLandSound() const
{
	return Kind.Get(EHudBannerKind::Delivery) == EHudBannerKind::PerfectDelivery ? EHudSound::PerfectDeliveryBannerSlamLand : EHudSound::BannerSlamLand;
}

bool FHudComboState::HasSettleGhostJustLanded() const
{
	return bGhostJustLanded;
}

bool FHudRoundIntroState::IsShown() const
{
	return Age && *Age < Duration;
}

float FHudRoundIntroState::SubtitleOpacity() const
{
	return PartOpacity(Tuning.SubtitleFadeInStart, Tuning.SubtitleFadeInTime);
}

float FHudRoundIntroState::TitleScale() const
{
	return FHudSlamIn::Scale(Slam, Tuning.Title, TitleAge());
}

float FHudRoundIntroState::TitleOpacity() const
{
	return IsShown() ? FHudSlamIn::FadeIn(Slam, TitleAge()) * ClosingFade() : 0.f;
}

float FHudRoundIntroState::TitleTrailScale(int32 Copy) const
{
	return FHudSlamIn::TrailScale(Slam, Tuning.Title, TitleAge(), Copy);
}

float FHudRoundIntroState::TitleTrailOpacity(int32 Copy) const
{
	return FHudSlamIn::TrailShare(Slam, TitleAge(), Copy) * TitleOpacity();
}

FVector2f FHudRoundIntroState::TitleShakeOffset() const
{
	return IsShown() ? FHudSlamIn::ShakeOffset(Slam, Tuning.Title, TitleAge()) : FVector2f::ZeroVector;
}

float FHudRoundIntroState::InfoOpacity() const
{
	return PartOpacity(Tuning.InfoFadeInStart, Tuning.InfoFadeInTime);
}

float FHudRoundIntroState::HintOpacity() const
{
	return PartOpacity(Tuning.HintFadeInStart, Tuning.HintFadeInTime);
}

float FHudRoundIntroState::HudReveal() const
{
	if (bRoundWaiting)
	{
		return 0.f;
	}
	if (!Age)
	{
		return 1.f;
	}
	if (*Age < Duration)
	{
		return 0.f;
	}
	return Tuning.HudRevealTime > 0.f ? FHudEase::CubicOut((*Age - Duration) / Tuning.HudRevealTime) : 1.f;
}

float FHudRoundIntroState::PartOpacity(float Start, float Time) const
{
	if (!IsShown())
	{
		return 0.f;
	}
	const float FadeIn = Time > 0.f ? FHudEase::CubicOut((*Age - Start) / Time) : float(*Age >= Start);
	return FadeIn * ClosingFade();
}

float FHudRoundIntroState::ClosingFade() const
{
	return FadeOutFrom(Age.Get(0.f), Duration - Tuning.FadeOutTime, Tuning.FadeOutTime);
}

float FHudRoundIntroState::TitleAge() const
{
	return Age.Get(0.f) - Tuning.TitleStart;
}

bool FHudRoundEndState::IsShown() const
{
	return Age && *Age < Tuning.FadeOutStart + Tuning.FadeOutTime;
}

float FHudRoundEndState::SubtitleOpacity() const
{
	return PartOpacity(Tuning.SubtitleFadeInStart, Tuning.SubtitleFadeInTime);
}

float FHudRoundEndState::TitleScale() const
{
	return FHudSlamIn::Scale(Slam, Tuning.Title, TitleAge());
}

float FHudRoundEndState::TitleOpacity() const
{
	return IsShown() && TitleAge() >= 0.f ? FHudSlamIn::FadeIn(Slam, TitleAge()) * ClosingFade() : 0.f;
}

float FHudRoundEndState::TitleTrailScale(int32 Copy) const
{
	return FHudSlamIn::TrailScale(Slam, Tuning.Title, TitleAge(), Copy);
}

float FHudRoundEndState::TitleTrailOpacity(int32 Copy) const
{
	return FHudSlamIn::TrailShare(Slam, TitleAge(), Copy) * TitleOpacity();
}

FVector2f FHudRoundEndState::TitleShakeOffset() const
{
	return IsShown() ? FHudSlamIn::ShakeOffset(Slam, Tuning.Title, TitleAge()) : FVector2f::ZeroVector;
}

float FHudRoundEndState::MessageOpacity() const
{
	return PartOpacity(Tuning.MessageFadeInStart, Tuning.MessageFadeInTime);
}

float FHudRoundEndState::HudVisibility() const
{
	if (!Age)
	{
		return 1.f;
	}
	if (*Age < Tuning.HudRevealStart)
	{
		return FadeOutFrom(*Age, 0.f, Tuning.HudHideTime);
	}
	if (bHoldHudHidden)
	{
		return 0.f;
	}
	return Tuning.HudRevealTime > 0.f ? FHudEase::CubicOut((*Age - Tuning.HudRevealStart) / Tuning.HudRevealTime) : 1.f;
}

float FHudRoundEndState::PartOpacity(float Start, float Time) const
{
	if (!IsShown())
	{
		return 0.f;
	}
	const float FadeIn = Time > 0.f ? FHudEase::CubicOut((*Age - Start) / Time) : float(*Age >= Start);
	return FadeIn * ClosingFade();
}

float FHudRoundEndState::ClosingFade() const
{
	return FadeOutFrom(Age.Get(0.f), Tuning.FadeOutStart, Tuning.FadeOutTime);
}

float FHudRoundEndState::TitleAge() const
{
	return Age.Get(0.f) - Tuning.TitleStart;
}
