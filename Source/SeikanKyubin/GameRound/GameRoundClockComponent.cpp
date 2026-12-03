#include "GameRound/GameRoundClockComponent.h"

#include "GameFramework/Actor.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogGameRound);

namespace
{
	TAutoConsoleVariable<int32> CVarGameRoundEnabled(
		TEXT("skkb.Round.Enabled"),
		-1,
		TEXT("Game round countdown, read when a round starts: -1 follows Project Settings > Game > SKKB Game Round, ")
		TEXT("0 forces it off, 1 forces it on."),
		ECVF_Default);
}

UGameRoundClockComponent::UGameRoundClockComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
	// The round ends after the frame's deliveries: ServeAndComplete refuses a delivery once the round is out of play.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UGameRoundClockComponent::BeginPlay()
{
	Super::BeginPlay();

	// The HUD shows the full time until the countdown starts.
	RoundDurationS = GetDefault<USKKBGameRoundSettings>()->RoundDurationS;
	Clock.TimeLeftS = RoundDurationS;
}

bool UGameRoundClockComponent::IsRoundInPlayOn(const AActor& Holder)
{
	const UGameRoundClockComponent* RoundClock = Holder.FindComponentByClass<UGameRoundClockComponent>();
	return !RoundClock || RoundClock->IsInPlay();
}

void UGameRoundClockComponent::BeginRound()
{
	const USKKBGameRoundSettings* Settings = GetDefault<USKKBGameRoundSettings>();
	BeginRoundWith(GameRoundClock::ResolveEnabled(CVarGameRoundEnabled.GetValueOnGameThread(), Settings->bRoundEnabled),
		Settings->IntroDurationS);
}

void UGameRoundClockComponent::ResetRound()
{
	bWaitingForRound = true;
	RoundDurationS = GetDefault<USKKBGameRoundSettings>()->RoundDurationS;
	Clock = FGameRoundClockState();
	Clock.TimeLeftS = RoundDurationS;
	Intro = FGameRoundIntroState();
	UE_LOG(LogGameRound, Log, TEXT("Round reset: waiting for the next round."));
}

#if WITH_DEV_AUTOMATION_TESTS
void UGameRoundClockComponent::BeginRoundForTest(bool bEnabled, float IntroDurationS)
{
	BeginRoundWith(bEnabled, IntroDurationS);
}
#endif

void UGameRoundClockComponent::BeginRoundWith(bool bEnabled, float IntroDurationS)
{
	bWaitingForRound = false;
	bRoundEnabled = bEnabled;
	RoundDurationS = GetDefault<USKKBGameRoundSettings>()->RoundDurationS;
	Clock.TimeLeftS = RoundDurationS;
	if (!bEnabled || IntroDurationS <= 0.f)
	{
		StartCountdown();
		return;
	}
	GameRoundClock::BeginIntro(Intro, IntroDurationS);
	UE_LOG(LogGameRound, Log, TEXT("Round opening: %.1f s."), IntroDurationS);
}

void UGameRoundClockComponent::StartCountdown()
{
	GameRoundClock::Start(Clock, RoundDurationS, bRoundEnabled);
	UE_LOG(LogGameRound, Log, TEXT("Round started: %.1f s, countdown %s."), Clock.TimeLeftS, bRoundEnabled ? TEXT("on") : TEXT("off"));
}

void UGameRoundClockComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Advance(DeltaTime);
}

void UGameRoundClockComponent::Advance(float Dt)
{
	if (GameRoundClock::StepIntro(Intro, Dt))
	{
		StartCountdown();
		return;
	}
	if (GameRoundClock::Step(Clock, Dt))
	{
		UE_LOG(LogGameRound, Log, TEXT("Round ended."));
		OnRoundEnded.Broadcast();
	}
}
