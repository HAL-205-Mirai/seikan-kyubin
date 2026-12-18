#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "SKKBGameState.generated.h"

class UCargoShotComponent;
class UCargoShotVisualComponent;
class UDeliveryEventsComponent;
class UDeliveryRouterComponent;
class UGameRoundClockComponent;
class UOrderBoardComponent;
class UOrderDirectorComponent;
class UOrderRuleComponent;
class USKKBBgmComponent;
class USKKBProgressionComponent;
class USKKBRewardFxComponent;
class USKKBRoundSfxComponent;
class USlowMotionComponent;
class USpecialCargoRunComponent;
class AViewFlowDirector;

/** The match-wide state; it carries the delivery round and the special cargo run. */
UCLASS()
class SEIKANKYUBIN_API ASKKBGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ASKKBGameState();

	UDeliveryEventsComponent* GetDeliveryEvents() const { return DeliveryEvents; }
	UOrderBoardComponent* GetOrderBoard() const { return OrderBoard; }
	UDeliveryRouterComponent* GetDeliveryRouter() const { return DeliveryRouter; }
	UOrderDirectorComponent* GetOrderDirector() const { return OrderDirector; }
	UCargoShotComponent* GetCargoShot() const { return CargoShot; }
	UCargoShotVisualComponent* GetCargoShotVisual() const { return CargoShotVisual; }
	USpecialCargoRunComponent* GetSpecialCargoRun() const { return SpecialCargoRun; }
	USlowMotionComponent* GetSlowMotion() const { return SlowMotion; }
	UOrderRuleComponent* GetOrderRules() const { return OrderRules; }
	UGameRoundClockComponent* GetGameRoundClock() const { return GameRoundClock; }
	USKKBProgressionComponent* GetProgression() const { return Progression; }
	USKKBRewardFxComponent* GetRewardFx() const { return RewardFx; }

	/**
	 * Ends what the last round left and waits for the next BeginRound: the player's ship back at its spawn with its
	 * cargo and score cleared, no order on the board and no slow motion.
	 */
	void ResetRound();

	/** Begins the next round. It counts down while a view flow runs; without one the player flies freely. */
	void BeginRound();

	/** Draws the cargo on the player's ship's ring into the ship (ACargoRing::AbsorbAll): when the countdown ends, and from the flow on its way to the ending view. */
	void AbsorbShipCargo();

	/**
	 * A ViewFlow director in the world runs its flow, which then owns the start of each round and moves on to its
	 * ending view after the round's closing.
	 */
	bool IsViewFlowRunning() const { return FlowDirector.IsValid(); }

	/** Finds the director now: the components' BeginPlay runs before this actor's BeginPlay sets FlowDirector. */
	AViewFlowDirector* GetRunningFlowDirector() const { return FindRunningFlowDirector(); }

protected:
	virtual void BeginPlay() override;

private:
	AViewFlowDirector* FindRunningFlowDirector() const;
	void ScheduleEndingView();
	void GoToEndingView();

	TWeakObjectPtr<AViewFlowDirector> FlowDirector;
	FTimerHandle EndingViewTimer;

	UPROPERTY(VisibleAnywhere, Category = "GameRound")
	TObjectPtr<UGameRoundClockComponent> GameRoundClock;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UDeliveryEventsComponent> DeliveryEvents;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UOrderBoardComponent> OrderBoard;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UDeliveryRouterComponent> DeliveryRouter;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UOrderDirectorComponent> OrderDirector;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UCargoShotComponent> CargoShot;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UCargoShotVisualComponent> CargoShotVisual;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<USpecialCargoRunComponent> SpecialCargoRun;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<USlowMotionComponent> SlowMotion;

	UPROPERTY(VisibleAnywhere, Category = "Delivery")
	TObjectPtr<UOrderRuleComponent> OrderRules;

	UPROPERTY(VisibleAnywhere, Category = "Progression")
	TObjectPtr<USKKBProgressionComponent> Progression;

	UPROPERTY(VisibleAnywhere, Category = "Progression")
	TObjectPtr<USKKBRewardFxComponent> RewardFx;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	TObjectPtr<USKKBBgmComponent> Bgm;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	TObjectPtr<USKKBRoundSfxComponent> RoundSfx;
};
