#include "Score/SeikanScoreHud.h"

#include "Score/SeikanScoreComponent.h"
#include "UI/HudTypes.h"

namespace SeikanScoreHud
{
	void FillFrame(USeikanScoreComponent& Score, FHudFrameInput& Out)
	{
		// One gather is one moment: the notices stop at the first settle or reset, and the snapshot is that
		// boundary's, so the total and the settle notice cannot come from different steps.
		const FSeikanScoreDrain Drain = Score.TakeNotices();

		Out.Score = static_cast<float>(Drain.Snapshot.TotalScore);
		Out.Pool = static_cast<int32>(Drain.Snapshot.Pool);
		Out.Mult = Drain.Snapshot.Mult;
		Out.MultMax = Drain.Snapshot.MultMax;
		Out.bComboActive = Drain.Snapshot.bComboActive;
		Out.ComboTimeLeft = Drain.Snapshot.ComboTimeLeft;
		Out.ComboWindowSeconds = Drain.Snapshot.ComboWindowSeconds;
		Out.Energy01 = Drain.Snapshot.Energy01;

		for (const FSeikanScoreNotice& Notice : Drain.Notices)
		{
			switch (Notice.Type)
			{
			case FSeikanScoreNotice::EType::Event:
				{
					FHudEventLine Line;
					Line.Label = Notice.Event.Label;
					Line.Base = Notice.Event.Base;
					// Only a delivery shows a chain; every other trick is a near miss to the HUD.
					Line.Kind = Notice.Event.Kind == ESeikanScoreEventKind::Delivery
						? EHudEventKind::Delivery
						: EHudEventKind::NearMiss;
					Line.Chain = Notice.Event.Chain;
					Out.NewEvents.Add(Line);
				}
				break;

			case FSeikanScoreNotice::EType::Settle:
				Out.bSettle = true;
				Out.Settle.Score = static_cast<float>(Notice.Settle.Score);
				Out.Settle.bInterrupt = Notice.Settle.Kind == ESeikanSettleKind::Interrupt;
				break;

			case FSeikanScoreNotice::EType::Reset:
				Out.bReset = true;
				break;
			}
		}
	}
}
