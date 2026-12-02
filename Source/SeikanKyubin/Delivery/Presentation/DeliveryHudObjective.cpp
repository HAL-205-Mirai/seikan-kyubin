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
			Text.Detail = FText::FromString(FString::Printf(TEXT("最高速度 %d/ %d"),
				FMath::FloorToInt32(Order.GetSpeedRecordMs()), FMath::FloorToInt32(Order.GetTargetSpeedMs())));
			break;
		case EOrderObjective::AverageSpeed:
			Text.Detail = FText::FromString(FString::Printf(TEXT("平均速度 %d/ %d"),
				FMath::FloorToInt32(Order.GetAverageSpeedMs()), FMath::FloorToInt32(Order.GetTargetSpeedMs())));
			break;
		case EOrderObjective::ShootingGate:
			Text.Detail = FText::FromString(TEXT("ゲート射出"));
			break;
		default:
			return Text;
		}
		Text.bVisible = true;
		Text.Title = FText::FromString(TEXT("パーフェクト要件"));
		return Text;
	}
}
