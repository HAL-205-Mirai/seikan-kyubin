#include "Flight/Game/SKKBGameState.h"

#include "Audio/SKKBBgmComponent.h"
#include "Audio/SKKBRoundSfxComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Cargo/CargoRing.h"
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
#include "GameRound/SKKBGameRoundSettings.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Progression/SKKBRewardFxComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "TimerManager.h"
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
	Progression = CreateDefaultSubobject<USKKBProgressionComponent>(TEXT("Progression"));
	Bgm = CreateDefaultSubobject<USKKBBgmComponent>(TEXT("Bgm"));
	RoundSfx = CreateDefaultSubobject<USKKBRoundSfxComponent>(TEXT("RoundSfx"));
	RewardFx = CreateDefaultSubobject<USKKBRewardFxComponent>(TEXT("RewardFx"));
}

void ASKKBGameState::BeginPlay()
{
	Super::BeginPlay();

	GameRoundClock->OnRoundEnded.AddUObject(OrderBoard.Get(), &UOrderBoardComponent::WithdrawAll);
	GameRoundClock->OnRoundEnded.AddUObject(this, &ASKKBGameState::AbsorbShipCargo);
	FlowDirector = FindRunningFlowDirector();
	// A running flow begins the round on its transition into gameplay and shows the ending after the round's closing.
	if (IsViewFlowRunning())
	{
		GameRoundClock->OnRoundEnded.AddUObject(this, &ASKKBGameState::ScheduleEndingView);
		GameRoundClock->ResetRound();
	}
	else
	{
		BeginRound();
	}
}

void ASKKBGameState::BeginRound()
{
	OrderDirector->BeginRound();
	GameRoundClock->BeginRound(IsViewFlowRunning());
}

AViewFlowDirector* ASKKBGameState::FindRunningFlowDirector() const
{
	for (TActorIterator<AViewFlowDirector> Director(GetWorld()); Director; ++Director)
	{
		if (Director->WillRun())
		{
			return *Director;
		}
	}
	return nullptr;
}

void ASKKBGameState::ScheduleEndingView()
{
	const float DelayS = GetDefault<USKKBGameRoundSettings>()->EndingViewDelayS;
	if (DelayS <= 0.f)
	{
		GoToEndingView();
		return;
	}
	GetWorldTimerManager().SetTimer(EndingViewTimer, this, &ASKKBGameState::GoToEndingView, DelayS, false);
}

void ASKKBGameState::GoToEndingView()
{
	if (AViewFlowDirector* Director = FlowDirector.Get())
	{
		Director->Next();
	}
}

void ASKKBGameState::AbsorbShipCargo()
{
	const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	if (ACargoRing* Ring = Ship ? Ship->GetCargoRing() : nullptr)
	{
		Ring->AbsorbAll();
	}
}

void ASKKBGameState::ResetRound()
{
	GetWorldTimerManager().ClearTimer(EndingViewTimer);
	GameRoundClock->ResetRound();
	// The ship's reset returns its cargo and its shots in flight to the board first, so the withdrawal clears them too.
	if (ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
	{
		Ship->ResetToSpawn();
	}
	OrderBoard->WithdrawAll();
	SlowMotion->Stop();
	GetWorld()->GetSubsystem<UCargoReceiverSubsystem>()->ResetAllSatisfaction();
	Progression->Reset();
	RewardFx->StopAll();
}
