#include "Delivery/Presentation/SpinHandoverMotion.h"

#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult USpinHandoverMotion::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (SpinDurationS <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("SpinDurationS is 0: the ship does not spin.")));
		Result = EDataValidationResult::Invalid;
	}
	if (bWindUp && (WindUpDeg <= 0.f || WindUpDurationS <= 0.f))
	{
		Context.AddError(FText::FromString(TEXT("bWindUp is on but WindUpDeg or WindUpDurationS is 0: there is no wind-up.")));
		Result = EDataValidationResult::Invalid;
	}
	if (CargoTravelDurationS <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("CargoTravelDurationS is 0: the cargo does not travel.")));
		Result = EDataValidationResult::Invalid;
	}
	if ((HullRimOnCargoLeft > 0.f || HullRimOnCargoArrived > 0.f) && HullRimFadeS <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("A hull rim strength is set but HullRimFadeS is 0: the rim does not light.")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
