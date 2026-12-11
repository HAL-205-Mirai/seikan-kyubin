#include "Score/SKKBScoreHud.h"

#include "Score/SKKBScoreComponent.h"
#include "UI/HudTypes.h"

namespace SKKBScoreHud
{
	void FillFrame(const USKKBScoreComponent& Score, FHudFrameInput& Out)
	{
		const FSKKBScoreSnapshot Snapshot = Score.GetSnapshot();
		Out.Score = static_cast<float>(Snapshot.TotalScore);
		Out.Pool = static_cast<int32>(Snapshot.Pool);
		Out.Mult = Snapshot.Mult;
		Out.MultMax = Snapshot.MultMax;
		Out.bComboActive = Snapshot.bComboActive;
		Out.ComboTimeLeft = Snapshot.ComboTimeLeft;
		Out.ComboWindowSeconds = Snapshot.ComboWindowSeconds;
		Out.Energy01 = Snapshot.Energy01;
	}
}
