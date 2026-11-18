#include "Expressway/SKKBExpresswayTuning.h"

USKKBExpresswayTuning::USKKBExpresswayTuning()
{
	// The pull strengthens as a ship nears the corridor: nothing at the field's edge, a quarter at half depth, full at
	// the profile. An asset's unedited curve follows these keys; SKKBExpresswayTuningDefaults.spec.cpp pins them.
	FRichCurve* PullKeys = PullCurve.GetRichCurve();
	if (!PullKeys)
	{
		return;
	}
	PullKeys->Reset();
	PullKeys->AddKey(0.f, 0.f);
	PullKeys->AddKey(0.5f, 0.25f);
	PullKeys->AddKey(1.f, 1.f);
}

const FRichCurve* USKKBExpresswayTuning::GetPullCurve() const
{
	return PullCurve.GetRichCurveConst();
}
