#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameRound/GameRoundClock.h"
#include "GameRoundClockComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogGameRound, Log, All);

DECLARE_MULTICAST_DELEGATE(FOnGameRoundEnded);

/**
 * The game round's countdown, in game time: slow motion slows it and a pause stops it. It holds the full time until
 * StartRound, and stops at zero; the game goes on after that.
 */
UCLASS(ClassGroup = (GameRound))
class SEIKANKYUBIN_API UGameRoundClockComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGameRoundClockComponent();

	/** Reads the flag and the duration once and starts the countdown. ASKKBGameState calls it from BeginPlay. */
	void StartRound();

	float GetTimeLeftS() const { return Clock.TimeLeftS; }
	bool IsRunning() const { return Clock.bRunning; }
	bool HasEnded() const { return Clock.bEnded; }

	/** Fires once, when the countdown reaches zero. The end-of-game logic binds here; nothing does yet. */
	FOnGameRoundEnded OnRoundEnded;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	FGameRoundClockState Clock;
};
