#include "Delivery/Presentation/CargoShotMotion.h"

#include "Misc/DataValidation.h"

float UCargoShotMotion::GetFlightDurationS(double DistanceCm) const
{
	const float UnclampedS = SpeedCmS > 0.f ? static_cast<float>(DistanceCm / SpeedCmS) : 0.f;
	return FMath::Clamp(UnclampedS, MinDurationS, MaxDurationS);
}

#if WITH_EDITOR
EDataValidationResult UCargoShotMotion::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (SpeedCmS <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("SpeedCmS is 0: the cargo lands at once.")));
		Result = EDataValidationResult::Invalid;
	}
	if (MaxDurationS <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("MaxDurationS is 0: the cargo lands at once.")));
		Result = EDataValidationResult::Invalid;
	}
	if (MaxDurationS < MinDurationS)
	{
		Context.AddError(FText::FromString(TEXT("MaxDurationS is below MinDurationS.")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
