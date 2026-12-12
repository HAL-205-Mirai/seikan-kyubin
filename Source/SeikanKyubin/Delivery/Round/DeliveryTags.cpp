#include "Delivery/Round/DeliveryTags.h"

namespace DeliveryTags
{
	UE_DEFINE_GAMEPLAY_TAG(OrderOffered, "Order.Offered");
	UE_DEFINE_GAMEPLAY_TAG(OrderCompleted, "Order.Completed");
	UE_DEFINE_GAMEPLAY_TAG(OrderRuleFailed, "Order.RuleFailed");
	UE_DEFINE_GAMEPLAY_TAG(OrderRuleSatisfied, "Order.RuleSatisfied");
	UE_DEFINE_GAMEPLAY_TAG(OrderWithdrawn, "Order.Withdrawn");
	UE_DEFINE_GAMEPLAY_TAG(CargoPickedUp, "Cargo.PickedUp");
	UE_DEFINE_GAMEPLAY_TAG(CargoDropped, "Cargo.Dropped");
	UE_DEFINE_GAMEPLAY_TAG(CargoLaunched, "Cargo.Launched");
	UE_DEFINE_GAMEPLAY_TAG(CargoDelivered, "Cargo.Delivered");
	UE_DEFINE_GAMEPLAY_TAG(CargoTypeSpecial, "Cargo.Type.Special");
	UE_DEFINE_GAMEPLAY_TAG(CargoTypeGateShot, "Cargo.Type.GateShot");
	UE_DEFINE_GAMEPLAY_TAG(CargoTypeFrozen, "Cargo.Type.Frozen");
	UE_DEFINE_GAMEPLAY_TAG(CargoTypeExpress, "Cargo.Type.Express");
	UE_DEFINE_GAMEPLAY_TAG(CargoTypeFood, "Cargo.Type.Food");
	UE_DEFINE_GAMEPLAY_TAG(CargoTypeSeed, "Cargo.Type.Seed");
	UE_DEFINE_GAMEPLAY_TAG(CargoSlotSpecial, "Cargo.Slot.Special");
}
