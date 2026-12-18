#include "UI/Hud/SKKBHudComboState.h"

#include "UI/Hud/SKKBHudFormat.h"

namespace
{
	float EaseOutCubic(float T)
	{
		return 1.f - FMath::Cube(1.f - FMath::Clamp(T, 0.f, 1.f));
	}

	float LadderStep(const TArray<float>& Ladder, int32 Index)
	{
		return Ladder.IsEmpty() ? 1.f : Ladder[FMath::Clamp(Index, 0, Ladder.Num() - 1)];
	}
}

float FHudCountUp::Value() const
{
	return FMath::Lerp(From, To, EaseOutCubic(Duration > 0.f ? Age / Duration : 1.f));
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
	const float Entry = FMath::Lerp(Tuning.EventEntryScale, 1.f, EaseOutCubic(Event.Age / Tuning.EventEntryTime));
	return Entry * LadderStep(Tuning.LadderScale, Event.Index);
}

float FHudComboState::EventOffset(const FHudComboEvent& Event) const
{
	return FMath::Lerp(Tuning.EventEntryOffset, 0.f, EaseOutCubic(Event.Age / Tuning.EventEntryTime));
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

bool FHudComboState::HasSettleGhostJustLanded() const
{
	return bGhostJustLanded;
}
