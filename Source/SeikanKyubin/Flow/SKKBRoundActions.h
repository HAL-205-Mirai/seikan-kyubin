#pragma once

#include "CoreMinimal.h"
#include "ViewFlowActions.h"
#include "SKKBRoundActions.generated.h"

/** Ends the last round and waits for the next one (ASKKBGameState::ResetRound). On the start of the transition into gameplay. */
UCLASS(DisplayName = "SKKB Reset Round")
class SEIKANKYUBIN_API USKKBResetRoundAction : public UViewFlowAction
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FViewFlowActionContext& Context) override;
};

/**
 * Draws the ship's ring cargo into the ship (ASKKBGameState::AbsorbShipCargo). On the start of the transition into the
 * ending view, for a way there that the countdown did not end: a round with no countdown, or a debug skip.
 */
UCLASS(DisplayName = "SKKB Absorb Cargo")
class SEIKANKYUBIN_API USKKBAbsorbCargoAction : public UViewFlowAction
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FViewFlowActionContext& Context) override;
};

/** Begins the round: its opening, then the countdown. On the arrival of the transition into gameplay. */
UCLASS(DisplayName = "SKKB Begin Round")
class SEIKANKYUBIN_API USKKBBeginRoundAction : public UViewFlowAction
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FViewFlowActionContext& Context) override;
};
