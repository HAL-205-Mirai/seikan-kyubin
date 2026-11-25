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
 * the countdown starts, and stops at zero; the game goes on after that.
 */
UCLASS(ClassGroup = (GameRound))
class SEIKANKYUBIN_API UGameRoundClockComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGameRoundClockComponent();

	/** Reads the flag and the lengths once and starts the opening, or the countdown when there is none. ASKKBGameState calls it from BeginPlay. */
	void BeginRound();

	float GetTimeLeftS() const { return Clock.TimeLeftS; }
	bool IsRunning() const { return Clock.bRunning; }
	bool HasEnded() const { return Clock.bEnded; }
	float GetRoundDurationS() const { return RoundDurationS; }

	bool IsIntroPlaying() const { return Intro.bPlaying; }

	/** Seconds since the opening began; unset when the round has no opening. */
	TOptional<float> GetIntroAgeS() const { return Intro.bStarted ? Intro.AgeS : TOptional<float>(); }
	float GetIntroDurationS() const { return Intro.DurationS; }

	/** Fires once, when the countdown reaches zero. The end-of-game logic binds here; nothing does yet. */
	FOnGameRoundEnded OnRoundEnded;

#if WITH_DEV_AUTOMATION_TESTS
	/** BeginRound with the flag and the opening's length given, and the round length from the settings. */
	void BeginRoundForTest(bool bEnabled, float IntroDurationS);

	void AdvanceForTest(float Dt) { Advance(Dt); }
#endif

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BeginRoundWith(bool bEnabled, float IntroDurationS);
	void StartCountdown();
	void Advance(float Dt);

	FGameRoundClockState Clock;
	FGameRoundIntroState Intro;
	bool bRoundEnabled = false;
	float RoundDurationS = 0.f;
};
