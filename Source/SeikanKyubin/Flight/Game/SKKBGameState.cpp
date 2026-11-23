#include "Flight/Game/SKKBGameState.h"

#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Presentation/SlowMotionComponent.h"
#include "Delivery/SpecialCargoRunComponent.h"

ASKKBGameState::ASKKBGameState()
{
	DeliveryEvents = CreateDefaultSubobject<UDeliveryEventsComponent>(TEXT("DeliveryEvents"));
	OrderBoard = CreateDefaultSubobject<UOrderBoardComponent>(TEXT("OrderBoard"));
	DeliveryRouter = CreateDefaultSubobject<UDeliveryRouterComponent>(TEXT("DeliveryRouter"));
	OrderDirector = CreateDefaultSubobject<UOrderDirectorComponent>(TEXT("OrderDirector"));
	SpecialCargoRun = CreateDefaultSubobject<USpecialCargoRunComponent>(TEXT("SpecialCargoRun"));
	SlowMotion = CreateDefaultSubobject<USlowMotionComponent>(TEXT("SlowMotion"));
}
