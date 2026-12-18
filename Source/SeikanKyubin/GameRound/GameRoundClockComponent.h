#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameRound/GameRoundClock.h"
#include "GameRoundClockComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogGameRound, Log, All);

DECLARE_MULTICAST_DELEGATE(FOnGameRoundEnded);

/**
 * The game round's opening and countdown, in game time: slow motion slows them and a pause stops them. An enabled
 * round plays its opening first, with no orders and no score, then counts down. The clock holds the full time until
 * the countdown starts, and stops at zero; the ship flies on after that, with no orders, deliveries or score.
 */
UCLASS(ClassGroup = (GameRound))
class SEIKANKYUBIN_API UGameRoundClockComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGameRoundClockComponent();

	/**
	 * Reads the lengths once and starts the opening, or the countdown when there is none. Ends the wait. The round counts
	 * down only when bViewFlowRunning. Game code calls ASKKBGameState::BeginRound.
	 */
	void BeginRound(bool bViewFlowRunning);

	/** Waits for the next BeginRound with the full time, no opening and no end, out of play. Broadcasts nothing. */
	void ResetRound();

	bool IsWaitingForRound() const { return bWaitingForRound; }

	float GetTimeLeftS() const { return Clock.TimeLeftS; }
	bool IsRunning() const { return Clock.bRunning; }
	bool HasEnded() const { return Clock.bEnded; }
	float GetRoundDurationS() const { return RoundDurationS; }

	bool IsIntroPlaying() const { return Intro.bPlaying; }

	/** Orders, deliveries and score count only while this holds: not waiting, after the opening and before the end. */
	bool IsInPlay() const { return !IsWaitingForRound() && !IsIntroPlaying() && !HasEnded(); }

	/** IsInPlay of the clock on Holder; true when Holder carries none, as a world without a round plays freely. */
	static bool IsRoundInPlayOn(const AActor& Holder);

	/** Seconds since the countdown reached zero; unset before the end. */
	TOptional<float> GetEndAgeS() const { return Clock.bEnded ? Clock.EndAgeS : TOptional<float>(); }

	/** Seconds since the opening began; unset when the round has no opening. */
	TOptional<float> GetIntroAgeS() const { return Intro.bStarted ? Intro.AgeS : TOptional<float>(); }
	float GetIntroDurationS() const { return Intro.DurationS; }

	/** Fires once, when the countdown reaches zero: the game state withdraws the orders and each score settles its combo. */
	FOnGameRoundEnded OnRoundEnded;

#if WITH_DEV_AUTOMATION_TESTS
	/** BeginRound with the flag and the opening's length given. */
	void BeginRoundForTest(bool bEnabled, float IntroDurationS);

	void AdvanceForTest(float Dt) { Advance(Dt); }
#endif

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BeginRoundWith(bool bEnabled, float IntroDurationS);
	/** The length of the next round: skkb.Round.DurationS when it is above 0, else the player's round time. */
	float ResolveRoundDurationS() const;
	void StartCountdown();
	void Advance(float Dt);

	FGameRoundClockState Clock;
	FGameRoundIntroState Intro;
	bool bRoundEnabled = false;
	bool bWaitingForRound = false;
	float RoundDurationS = 0.f;
};
