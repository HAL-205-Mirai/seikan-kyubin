#include "Delivery/World/ShootingGateTuning.h"

#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult UShootingGateTuning::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (OpeningRadiusCm <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("OpeningRadiusCm is 0: no ship can cross this gate.")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
