#include "Record/SKKBRecordRoundHook.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Flight/Game/SKKBGameState.h"
#include "GameRound/GameRoundClockComponent.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "Record/SKKBRecordProtocol.h"
#include "Record/SKKBRecordSettings.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Record/SKKBRecordTypes.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "ViewFlowDirector.h"

namespace
{
	/** The ranking compares rounds of one length only. */
	constexpr float RankedRoundDurationS = USKKBRoundTimeSettings::DefaultDurationS;
}

bool USKKBRecordRoundHook::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USKKBRecordRoundHook::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The defaults resolve the record subsystem at call time: a test world has no game instance, and the subsystem
	// comes and goes with the game instance.
	Sink.Clear = [this]()
	{
		if (USKKBRecordSubsystem* RecordSubsystem = GetRecordSubsystem())
		{
			RecordSubsystem->ClearLastPlayRecord();
		}
	};
	Sink.BeginPending = [this]()
	{
		if (USKKBRecordSubsystem* RecordSubsystem = GetRecordSubsystem())
		{
			RecordSubsystem->BeginPendingRecord();
		}
	};
	Sink.Submit = [this](int32 RecordScore, int32 RecordMaxCombo)
	{
		if (USKKBRecordSubsystem* RecordSubsystem = GetRecordSubsystem())
		{
			RecordSubsystem->SubmitScore(RecordScore, RecordMaxCombo);
		}
	};
}

void USKKBRecordRoundHook::Deinitialize()
{
	UnsubscribeFromRoundClock();
	Super::Deinitialize();
}

void USKKBRecordRoundHook::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1. Follow the game state's round clock.
	SubscribeToRoundClock();

	// 2. Submit the play that ended on an earlier tick, now that every listener has settled its score.
	if (bSubmitNextTick)
	{
		bSubmitNextTick = false;
		SubmitPendingPlay();
	}

	// 3. A new round clears the last play's display; the ending play's result must not show on it.
	const bool bRecordInPlay = RoundClock.IsValid() && RoundClock->IsInPlay();
	if (bRecordInPlay && !bWasInPlay)
	{
		Sink.Clear();
	}
	bWasInPlay = bRecordInPlay;

	// 4. Sample the view for the next round end, so the callback does not depend on the listener order.
	SampleRoundView();
}

void USKKBRecordRoundHook::SubscribeToRoundClock()
{
	UGameRoundClockComponent* RecordCurrentClock = nullptr;
	if (UWorld* RecordWorld = GetWorld())
	{
		if (const ASKKBGameState* RecordGameState = RecordWorld->GetGameState<ASKKBGameState>())
		{
			RecordCurrentClock = RecordGameState->GetGameRoundClock();
		}
	}
	if (RoundEndedHandle.IsValid() && RoundClock.Get() == RecordCurrentClock)
	{
		return;
	}

	UnsubscribeFromRoundClock();
	RoundClock = RecordCurrentClock;
	if (RecordCurrentClock)
	{
		RoundEndedHandle = RecordCurrentClock->OnRoundEnded.AddUObject(this, &USKKBRecordRoundHook::HandleRoundEnded);
	}
	// The subscription misses the round's opening; only a later false -> true change is a new round.
	bWasInPlay = RecordCurrentClock && RecordCurrentClock->IsInPlay();
}

void USKKBRecordRoundHook::UnsubscribeFromRoundClock()
{
	if (RoundEndedHandle.IsValid())
	{
		if (UGameRoundClockComponent* RecordClock = RoundClock.Get())
		{
			RecordClock->OnRoundEnded.Remove(RoundEndedHandle);
		}
		RoundEndedHandle.Reset();
	}
	RoundClock.Reset();
}

void USKKBRecordRoundHook::HandleRoundEnded()
{
	// The decision uses the last tick's sample: another listener may move the flow in this same broadcast.
	if (!bInRoundView)
	{
		// A view that is neither the round view nor a transition is config or flow-asset drift and would silently
		// stop every submission, so it warns. The debug-skip transition path keeps its Log level.
		if (!bSampledTransitioning)
		{
			UE_LOG(LogSKKBRecord, Warning,
				TEXT("Round end: the flow showed view '%s', not '%s'; the play was not submitted."),
				*SampledViewName.ToString(), *RoundViewName.ToString());
		}
		else
		{
			UE_LOG(LogSKKBRecord, Log,
				TEXT("Round end: the flow showed view '%s' (transitioning), not '%s'; the play was not submitted."),
				*SampledViewName.ToString(), *RoundViewName.ToString());
		}
		return;
	}

	const float RecordDurationS = RoundClock.IsValid() ? RoundClock->GetRoundDurationS() : 0.f;
	if (!FMath::IsNearlyEqual(RecordDurationS, RankedRoundDurationS))
	{
		Sink.Clear();
		UE_LOG(LogSKKBRecord, Log, TEXT("Round end: the round was %.0f s long, not %.0f s; the play was not submitted."),
			RecordDurationS, RankedRoundDurationS);
		return;
	}

	Sink.BeginPending();
	bSubmitNextTick = true;
}

void USKKBRecordRoundHook::SubmitPendingPlay()
{
	if (!RoundClock.IsValid() || !RoundClock->HasEnded())
	{
		Sink.Clear();
		UE_LOG(LogSKKBRecord, Log, TEXT("Round end: the next round has started; the play was cleared, not submitted."));
		return;
	}

	ASKKBShipPawn* RecordShip = ASKKBShipPawn::GetPlayerShip(this);
	USKKBScoreComponent* RecordScore = RecordShip ? RecordShip->GetScoreComponent() : nullptr;
	if (!RecordScore)
	{
		Sink.Clear();
		UE_LOG(LogSKKBRecord, Warning,
			TEXT("Round end: no player ship or score component; the play was cleared, not submitted."));
		return;
	}

	const FSKKBScoreSnapshot RecordSnapshot = RecordScore->GetSnapshot();
	Sink.Submit(SKKBRecordProtocol::ToApiInt(RecordSnapshot.TotalScore),
		SKKBRecordProtocol::ToApiInt(RecordSnapshot.BestComboScore));
}

void USKKBRecordRoundHook::SampleRoundView()
{
	AViewFlowDirector* RecordDirector = FlowDirector.Get();
	if (RecordDirector && !RecordDirector->WillRun())
	{
		FlowDirector.Reset();
		RecordDirector = nullptr;
	}
	if (!RecordDirector)
	{
		if (UWorld* RecordWorld = GetWorld())
		{
			for (TActorIterator<AViewFlowDirector> RecordIt(RecordWorld); RecordIt; ++RecordIt)
			{
				if (RecordIt->WillRun())
				{
					RecordDirector = *RecordIt;
					FlowDirector = RecordDirector;
					break;
				}
			}
		}
	}

	RoundViewName = GetDefault<USKKBRecordSettings>()->RoundViewName;
	bInRoundView = true;
	SampledViewName = NAME_None;
	bSampledTransitioning = false;
	if (!RecordDirector)
	{
		return;
	}

	SampledViewName = RecordDirector->GetCurrentView();
	bSampledTransitioning = RecordDirector->IsTransitioning();
	bInRoundView = !bSampledTransitioning && SampledViewName == RoundViewName;
}

USKKBRecordSubsystem* USKKBRecordRoundHook::GetRecordSubsystem() const
{
	const UWorld* RecordWorld = GetWorld();
	UGameInstance* RecordGameInstance = RecordWorld ? RecordWorld->GetGameInstance() : nullptr;
	return RecordGameInstance ? RecordGameInstance->GetSubsystem<USKKBRecordSubsystem>() : nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
void USKKBRecordRoundHook::SetSinkForTest(FSKKBRecordRoundSink InSink)
{
	Sink = MoveTemp(InSink);
}
#endif
