#include "Delivery/Presentation/DestinationArrowLook.h"

#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult UDestinationArrowLook::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	if (FillOpacity <= 0.f && EdgeOpacity <= 0.f)
	{
		Context.AddError(FText::FromString(TEXT("FillOpacity and EdgeOpacity are both 0: the arrow is invisible.")));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
