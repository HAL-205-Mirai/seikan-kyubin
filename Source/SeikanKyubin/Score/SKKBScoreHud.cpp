#include "Score/SKKBScoreHud.h"

#include "Score/SKKBScoreComponent.h"
#include "UI/HudTypes.h"

namespace SKKBScoreHud
{
	void FillFrame(USKKBScoreComponent& Score, FHudFrameInput& Out)
	{
		// One gather is one moment: the notices stop at the first settle or reset, and the snapshot is that
		// boundary's, so the total and the settle notice cannot come from different steps.
		const FSKKBScoreDrain Drain = Score.TakeNotices();

		Out.Score = static_cast<float>(Drain.Snapshot.TotalScore);
		Out.Pool = static_cast<int32>(Drain.Snapshot.Pool);
		Out.Mult = Drain.Snapshot.Mult;
		Out.MultMax = Drain.Snapshot.MultMax;
		Out.bComboActive = Drain.Snapshot.bComboActive;
		Out.ComboTimeLeft = Drain.Snapshot.ComboTimeLeft;
		Out.ComboWindowSeconds = Drain.Snapshot.ComboWindowSeconds;
		Out.Energy01 = Drain.Snapshot.Energy01;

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
					Out.NewEvents.Add(Line);
				}
				break;

			case FSKKBScoreNotice::EType::Settle:
				Out.bSettle = true;
				Out.Settle.Score = static_cast<float>(Notice.Settle.Score);
				Out.Settle.bInterrupt = Notice.Settle.Kind == ESKKBSettleKind::Interrupt;
				break;

			case FSKKBScoreNotice::EType::Reset:
				Out.bReset = true;
				break;
			}
		}
	}
}
