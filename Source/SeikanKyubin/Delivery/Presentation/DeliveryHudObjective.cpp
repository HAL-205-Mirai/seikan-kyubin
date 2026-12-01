#include "Delivery/Presentation/DeliveryHudObjective.h"

#include "Delivery/Orders/DeliveryOrder.h"

namespace DeliveryHudObjective
{
	FHudObjectiveText ForOrder(const UDeliveryOrder& Order)
	{
		FHudObjectiveText Text;
		switch (Order.GetObjective())
		{
		case EOrderObjective::MaxSpeed:
			Text.bVisible = true;
			Text.Title = FText::FromString(TEXT("パーフェクト要件"));
			// The record is floored for the display; the objective itself judges the raw value.
			Text.Detail = FText::FromString(FString::Printf(TEXT("最高速度 %d/ %d"),
				FMath::FloorToInt(Order.GetSpeedRecordMs()), FMath::FloorToInt(Order.GetTargetSpeedMs())));
			break;
		case EOrderObjective::ShootingGate:
			Text.bVisible = true;
			Text.Title = FText::FromString(TEXT("パーフェクト要件"));
			Text.Detail = FText::FromString(TEXT("ゲート射出"));
			break;
		default:
			break;
		}
		return Text;
	}
}
