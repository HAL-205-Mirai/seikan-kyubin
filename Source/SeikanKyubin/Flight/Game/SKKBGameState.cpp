#include "Flight/Game/SKKBGameState.h"

#include "Delivery/Presentation/CargoShotVisualComponent.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Delivery/Presentation/SlowMotionComponent.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "EngineUtils.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "ViewFlowDirector.h"

ASKKBGameState::ASKKBGameState()
{
	// AInfo hides itself, and a hidden actor's components are not drawn: CargoShotVisual's meshes and effects live here.
	SetHidden(false);
	DeliveryEvents = CreateDefaultSubobject<UDeliveryEventsComponent>(TEXT("DeliveryEvents"));
	OrderBoard = CreateDefaultSubobject<UOrderBoardComponent>(TEXT("OrderBoard"));
	DeliveryRouter = CreateDefaultSubobject<UDeliveryRouterComponent>(TEXT("DeliveryRouter"));
	OrderDirector = CreateDefaultSubobject<UOrderDirectorComponent>(TEXT("OrderDirector"));
	CargoShot = CreateDefaultSubobject<UCargoShotComponent>(TEXT("CargoShot"));
	CargoShotVisual = CreateDefaultSubobject<UCargoShotVisualComponent>(TEXT("CargoShotVisual"));
	SpecialCargoRun = CreateDefaultSubobject<USpecialCargoRunComponent>(TEXT("SpecialCargoRun"));
	SlowMotion = CreateDefaultSubobject<USlowMotionComponent>(TEXT("SlowMotion"));
	OrderRules = CreateDefaultSubobject<UOrderRuleComponent>(TEXT("OrderRules"));
	GameRoundClock = CreateDefaultSubobject<UGameRoundClockComponent>(TEXT("GameRoundClock"));
}

void ASKKBGameState::BeginPlay()
{
	Super::BeginPlay();

	GameRoundClock->OnRoundEnded.AddUObject(OrderBoard.Get(), &UOrderBoardComponent::WithdrawAll);
	// A running flow begins the round on its transition into gameplay.
	if (IsViewFlowRunning())
	{
		GameRoundClock->ResetRound();
	}
	else
	{
		GameRoundClock->BeginRound();
	}
}

bool ASKKBGameState::IsViewFlowRunning() const
{
	for (TActorIterator<AViewFlowDirector> Director(GetWorld()); Director; ++Director)
	{
		if (Director->WillRun())
		{
			return true;
		}
	}
	return false;
}

void ASKKBGameState::ResetRound()
{
	GameRoundClock->ResetRound();
	// The ship's reset returns its cargo and its shots in flight to the board first, so the withdrawal clears them too.
	if (ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
	{
		Ship->ResetToSpawn();
	}
	OrderBoard->WithdrawAll();
	SlowMotion->Stop();
}
