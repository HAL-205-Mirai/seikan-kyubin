#include "GameRound/GameRoundClockComponent.h"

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
}

void UGameRoundClockComponent::BeginPlay()
{
	Super::BeginPlay();

	// The HUD shows the full time until the round starts.
	Clock.TimeLeftS = GetDefault<USKKBGameRoundSettings>()->RoundDurationS;
}

void UGameRoundClockComponent::StartRound()
{
	const USKKBGameRoundSettings* Settings = GetDefault<USKKBGameRoundSettings>();
	const bool bEnabled = GameRoundClock::ResolveEnabled(CVarGameRoundEnabled.GetValueOnGameThread(), Settings->bRoundEnabled);
	GameRoundClock::Start(Clock, Settings->RoundDurationS, bEnabled);
	UE_LOG(LogGameRound, Log, TEXT("Round started: %.1f s, countdown %s."), Clock.TimeLeftS, bEnabled ? TEXT("on") : TEXT("off"));
}

void UGameRoundClockComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (GameRoundClock::Step(Clock, DeltaTime))
	{
		UE_LOG(LogGameRound, Log, TEXT("Round ended."));
		OnRoundEnded.Broadcast();
	}
}
