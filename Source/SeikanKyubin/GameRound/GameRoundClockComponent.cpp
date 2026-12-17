#include "GameRound/GameRoundClockComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogGameRound);

namespace
{
	TAutoConsoleVariable<float> CVarGameRoundDurationS(
		TEXT("skkb.Round.DurationS"),
		0.f,
		TEXT("Length of the round in seconds, read when a round starts: 0 follows the player's round time setting."),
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
	RoundDurationS = ResolveRoundDurationS();
	Clock.TimeLeftS = RoundDurationS;
}

bool UGameRoundClockComponent::IsRoundInPlayOn(const AActor& Holder)
{
	const UGameRoundClockComponent* RoundClock = Holder.FindComponentByClass<UGameRoundClockComponent>();
	return !RoundClock || RoundClock->IsInPlay();
}

void UGameRoundClockComponent::BeginRound(bool bViewFlowRunning)
{
	BeginRoundWith(bViewFlowRunning, GetDefault<USKKBGameRoundSettings>()->IntroDurationS);
}

void UGameRoundClockComponent::ResetRound()
{
	bWaitingForRound = true;
	RoundDurationS = ResolveRoundDurationS();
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
	RoundDurationS = ResolveRoundDurationS();
	Clock.TimeLeftS = RoundDurationS;
	if (!bEnabled || IntroDurationS <= 0.f)
	{
		StartCountdown();
		return;
	}
	GameRoundClock::BeginIntro(Intro, IntroDurationS);
	UE_LOG(LogGameRound, Log, TEXT("Round opening: %.1f s."), IntroDurationS);
}

float UGameRoundClockComponent::ResolveRoundDurationS() const
{
	const float ForcedDurationS = CVarGameRoundDurationS.GetValueOnGameThread();
	if (ForcedDurationS > 0.f)
	{
		return ForcedDurationS;
	}
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const USKKBRoundTimeSettings* RoundTime = GameInstance ? GameInstance->GetSubsystem<USKKBRoundTimeSettings>() : nullptr;
	return RoundTime ? RoundTime->GetDurationS() : USKKBRoundTimeSettings::DefaultDurationS;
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
