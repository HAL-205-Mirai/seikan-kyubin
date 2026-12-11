#include "UI/Hud/SKKBHudComboFrame.h"

#include "Score/SKKBScoreComponent.h"

float SKKBHudCombo::TimerRatio(float TimeLeft, float WindowSeconds)
{
	return WindowSeconds > 0.f ? FMath::Clamp(TimeLeft / WindowSeconds, 0.f, 1.f) : 0.f;
}

FVector2D SKKBHudCombo::GhostLandingOffset(const FVector2D& GhostInkCentreAbsolute, const FVector2D& TargetAbsolute, float GhostLayoutScale, float InkWidth)
{
	if (GhostLayoutScale <= 0.f)
	{
		return FVector2D::ZeroVector;
	}
	return (TargetAbsolute - GhostInkCentreAbsolute) / GhostLayoutScale - FVector2D(InkWidth * 0.5, 0.0);
}

void FSKKBHudComboTimerBar::Advance(float TrueRatio, float DeltaSeconds, float TrueRiseSeconds, float DelayedRiseSeconds)
{
	if (TrueRatio < True || TrueRiseSeconds <= 0.f)
	{
		True = TrueRatio;
	}
	else
	{
		True = FMath::Min(TrueRatio, True + DeltaSeconds / TrueRiseSeconds);
	}

	if (True >= TrueRatio)
	{
		Delayed = DelayedRiseSeconds > 0.f ? FMath::Min(True, Delayed + DeltaSeconds / DelayedRiseSeconds) : True;
	}
	Delayed = FMath::Min(Delayed, True);
}

void FSKKBHudComboTimerBar::Reset()
{
	True = 0.f;
	Delayed = 0.f;
}

FSKKBHudComboFrame FSKKBHudComboFrame::FromDrain(const FSKKBScoreDrain& Drain)
{
	FSKKBHudComboFrame Frame;
	Frame.Pool = Drain.Snapshot.Pool;
	Frame.Mult = Drain.Snapshot.Mult;
	Frame.MultMax = Drain.Snapshot.MultMax;
	Frame.ComboTimeLeft = Drain.Snapshot.ComboTimeLeft;
	Frame.ComboWindowSeconds = Drain.Snapshot.ComboWindowSeconds;
	Frame.bComboActive = Drain.Snapshot.bComboActive;

	for (const FSKKBScoreNotice& Notice : Drain.Notices)
	{
		switch (Notice.Type)
		{
		case FSKKBScoreNotice::EType::Event:
			{
				FHudEventLine Line;
				Line.Label = Notice.Event.Label;
				Line.Base = Notice.Event.Base;
				// Only a delivery shows a chain; every other trick is a near miss to the HUD.
				Line.Kind = Notice.Event.Kind == ESKKBScoreEventKind::Delivery
					? EHudEventKind::Delivery
					: EHudEventKind::NearMiss;
				Line.Chain = Notice.Event.Chain;
				Line.PenaltyScale = Notice.Event.PenaltyScale;
				Frame.NewEvents.Add(Line);
			}
			break;

		case FSKKBScoreNotice::EType::Settle:
			Frame.Settle = FHudSettle{ static_cast<float>(Notice.Settle.Score), Notice.Settle.Kind == ESKKBSettleKind::Interrupt };
			break;

		case FSKKBScoreNotice::EType::Reset:
			Frame.bReset = true;
			break;
		}
	}
	return Frame;
}
