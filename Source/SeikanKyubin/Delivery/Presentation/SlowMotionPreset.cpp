#include "Delivery/Presentation/SlowMotionPreset.h"

#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult USlowMotionPreset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (TimeScale >= 1.f)
	{
		Context.AddError(FText::FromString(TEXT("TimeScale is 1: this preset has no effect.")));
		Result = EDataValidationResult::Invalid;
	}
	if (GetTotalDurationS() <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("The durations are all 0: this preset has no effect.")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
