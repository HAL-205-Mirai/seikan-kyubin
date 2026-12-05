#include "Delivery/Presentation/DestinationArrowConfig.h"

#include "Delivery/Presentation/DestinationArrowLook.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult UDestinationArrowConfig::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	const auto RequireThat = [&Context, &Result](bool bCondition, const TCHAR* Error)
	{
		if (!bCondition)
		{
			Context.AddError(FText::FromString(Error));
			Result = EDataValidationResult::Invalid;
		}
	};
	RequireThat(ArrowMesh != nullptr, TEXT("ArrowMesh is not set: there is no arrow."));
	RequireThat(ArrowMaterial != nullptr, TEXT("ArrowMaterial is not set: the arrow has no look."));
	RequireThat(DefaultLook != nullptr, TEXT("DefaultLook is not set: the arrow has no colour."));
	RequireThat(DepthCm > 0.f, TEXT("DepthCm is 0: the arrow sits on the camera."));
	RequireThat(LengthInSlot > 0.f, TEXT("LengthInSlot is 0: the arrow has no size."));
	return Result;
}
#endif
