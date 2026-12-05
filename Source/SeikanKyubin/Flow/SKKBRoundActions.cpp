#include "Flow/SKKBRoundActions.h"

#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameRound/GameRoundClockComponent.h"
#include "ViewFlowDirector.h"

namespace
{
	ASKKBGameState* GameStateOf(const FViewFlowActionContext& Context)
	{
		const UWorld* World = Context.Director ? Context.Director->GetWorld() : nullptr;
		return World ? World->GetGameState<ASKKBGameState>() : nullptr;
	}
}

void USKKBResetRoundAction::Execute_Implementation(const FViewFlowActionContext& Context)
{
	if (ASKKBGameState* GameState = GameStateOf(Context))
	{
		GameState->ResetRound();
	}
}

void USKKBAbsorbCargoAction::Execute_Implementation(const FViewFlowActionContext& Context)
{
	if (ASKKBGameState* GameState = GameStateOf(Context))
	{
		GameState->AbsorbShipCargo();
	}
}

void USKKBBeginRoundAction::Execute_Implementation(const FViewFlowActionContext& Context)
{
	if (const ASKKBGameState* GameState = GameStateOf(Context))
	{
		GameState->GetGameRoundClock()->BeginRound();
	}
}
