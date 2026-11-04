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
	return FString::Printf(TEXT("%.1f"), Value);
}

FString FHudFormat::Ghost(float Value)
{
	return FString::Printf(TEXT("+%s"), *Thousands(Floored(Value)));
}

FString FHudFormat::EventLine(const FHudEventLine& Line)
{
	const FString Base = FString::Printf(TEXT("+%s"), *Thousands(Floored(Line.Base)));
	if (Line.Kind == EHudEventKind::Delivery && Line.Chain >= 2)
	{
		return FString::Printf(TEXT("%s %s ×%d"), *Line.Label, *Base, Line.Chain);
	}
	return FString::Printf(TEXT("%s %s"), *Line.Label, *Base);
}

FString FHudFormat::MergeEvents(TConstArrayView<FHudEventLine> Lines)
{
	if (Lines.IsEmpty())
	{
		return FString();
	}
	FString Labels;
	float Total = 0.f;
	for (const FHudEventLine& Line : Lines)
	{
		Labels += Labels.IsEmpty() ? Line.Label : FString::Printf(TEXT(" + %s"), *Line.Label);
		Total += Line.Base;
	}
	return FString::Printf(TEXT("%s +%s"), *Labels, *Thousands(Floored(Total)));
}

FString FHudFormat::Compass(float Deg)
{
	static const TCHAR* const Names[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
	// Round the quotient, not the degrees: the sector boundaries are at ±22.5, ±67.5, ...
	const int32 Index = ((FMath::RoundToInt(Deg / 45.f) % 8) + 8) % 8;
	return Names[Index];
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
}

void FHudComboState::Push(const FHudEventLine& Line)
{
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
	bGhost = true;
	GhostAge = 0.f;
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

	Pool.Retarget(InPool);
	Pool.Age += Dt;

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

	if (bGhost)
	{
		GhostAge += Dt;
		GhostCount.Age += Dt;
		if (GhostAge >= Tuning.GhostLife)
		{
			bGhost = false;
			GhostAge = 0.f;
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
	const bool bBlinkOn = FMath::Fmod(Blink, Tuning.TimerBlinkPeriod) < Tuning.TimerBlinkPeriod * 0.5f;
	return TimeLeft < Tuning.TimerBlinkBelow && !bBlinkOn ? Tuning.TimerBlinkOffAlpha : 1.f;
}

float FHudComboState::GhostFly() const
{
	if (!bGhost)
	{
		return 0.f;
	}
	const float FlyTime = Tuning.GhostLife - Tuning.GhostFlyStart;
	return FlyTime > 0.f ? FMath::Clamp((GhostAge - Tuning.GhostFlyStart) / FlyTime, 0.f, 1.f) : float(GhostAge >= Tuning.GhostFlyStart);
}

float FHudComboState::GhostOpacity() const
{
	return 1.f - GhostFly();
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

void FHudAimState::Update(float Dt, TConstArrayView<FHudAimRing> Feed)
{
	TArray<FHudAimRing> Next;
	Next.Reserve(Feed.Num());
	for (const FHudAimRing& Incoming : Feed)
	{
		const FHudAimRing* Existing = Rings.FindByPredicate([&Incoming](const FHudAimRing& Ring) { return Ring.Id == Incoming.Id; });
		FHudAimRing Ring = Incoming;
		Ring.Age = Existing ? Existing->Age + Dt : Incoming.Age;
		Next.Add(MoveTemp(Ring));
	}
	Rings = MoveTemp(Next);
}

float FHudAimState::Scale(float Age)
{
	const float T = FMath::Clamp(Age, 0.f, 1.f);
	const float Shrink = 1.f - T;
	return 1.f + 4.f * Shrink * Shrink * Shrink * Shrink;
}

float FHudAimState::Opacity(float Age)
{
	const float Fade = FMath::Clamp(Age / 0.2f, 0.f, 1.f);
	return 1.f - (1.f - Fade) * (1.f - Fade);
}

float FHudAimState::Spin(float Age)
{
	return Age * 180.f;
}

bool FHudAimState::IsLocked(float Age)
{
	return Age >= 1.f;
}
