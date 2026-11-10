#include "Score/SKKBScoreCommands.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"

#if !UE_BUILD_SHIPPING

namespace
{
	/** Two fixed keys: the engine updates each line in place. */
	constexpr int32 SKKBScoreDebugLineKey = 120;
	constexpr int32 SKKBScoreDebugTimerKey = 121;

	TAutoConsoleVariable<int32> CVarSKKBScoreDebug(
		TEXT("seikan.ScoreDebug"),
		0,
		TEXT("1 draws the score, pool, multiplier, combo timer, chain count and energy on screen; 0 draws nothing."),
		ECVF_Default);

	/** The first SKKB ship the world's actor list yields, like seikan.Tune; null without one. */
	ASKKBShipPawn* FirstSKKBShip(UWorld* World)
	{
		for (TActorIterator<ASKKBShipPawn> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	bool IsGameWorld(UWorld* World)
	{
		return World && World->IsGameWorld();
	}

	const TCHAR* SKKBScoreEventKindName(ESKKBScoreEventKind Kind)
	{
		switch (Kind)
		{
		case ESKKBScoreEventKind::NearMiss:
			return TEXT("nearMiss");
		case ESKKBScoreEventKind::SharpTurn:
			return TEXT("sharpTurn");
		case ESKKBScoreEventKind::Drift:
			return TEXT("drift");
		case ESKKBScoreEventKind::Delivery:
			return TEXT("delivery");
		}
		return TEXT("unknown");
	}

	const TCHAR* SKKBScoreSettleKindName(ESKKBSettleKind Kind)
	{
		switch (Kind)
		{
		case ESKKBSettleKind::Auto:
			return TEXT("auto");
		case ESKKBSettleKind::Interrupt:
			return TEXT("interrupt");
		case ESKKBSettleKind::MatchEnd:
			return TEXT("matchEnd");
		}
		return TEXT("unknown");
	}

	/** The event Arg names, ignoring case; false for anything else. */
	bool ParseSKKBScoreEventKind(const FString& Arg, ESKKBScoreEventKind& OutKind)
	{
		for (const ESKKBScoreEventKind Candidate : { ESKKBScoreEventKind::NearMiss,
			ESKKBScoreEventKind::SharpTurn, ESKKBScoreEventKind::Drift, ESKKBScoreEventKind::Delivery })
		{
			if (Arg.Equals(SKKBScoreEventKindName(Candidate), ESearchCase::IgnoreCase))
			{
				OutKind = Candidate;
				return true;
			}
		}
		return false;
	}

	/** The settle Arg names, ignoring case; false for anything else. */
	bool ParseSKKBScoreSettleKind(const FString& Arg, ESKKBSettleKind& OutKind)
	{
		for (const ESKKBSettleKind Candidate : { ESKKBSettleKind::Auto, ESKKBSettleKind::Interrupt,
			ESKKBSettleKind::MatchEnd })
		{
			if (Arg.Equals(SKKBScoreSettleKindName(Candidate), ESearchCase::IgnoreCase))
			{
				OutKind = Candidate;
				return true;
			}
		}
		return false;
	}

	/** The score component on the first SKKB ship, or null with the refusal in Out. */
	USKKBScoreComponent* FirstSKKBScore(UWorld* World, FOutputDevice& Out, const TCHAR* Command)
	{
		ASKKBShipPawn* Ship = FirstSKKBShip(World);
		if (!Ship)
		{
			Out.Logf(TEXT("%s: no SKKB ship in this world"), Command);
			return nullptr;
		}
		USKKBScoreComponent* Score = Ship->GetScoreComponent();
		if (!Score)
		{
			Out.Logf(TEXT("%s: %s has no score component"), Command, *Ship->GetName());
		}
		return Score;
	}

	void ScoreEventCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!IsGameWorld(World))
		{
			Out.Logf(TEXT("seikan.ScoreEvent: PIE or a game world only; start PIE to fire a score event"));
			return;
		}
		ESKKBScoreEventKind Kind = ESKKBScoreEventKind::NearMiss;
		if (Args.Num() != 1 || !ParseSKKBScoreEventKind(Args[0], Kind))
		{
			Out.Logf(TEXT("Usage: seikan.ScoreEvent nearMiss|sharpTurn|drift|delivery"));
			return;
		}
		if (USKKBScoreComponent* Score = FirstSKKBScore(World, Out, TEXT("seikan.ScoreEvent")))
		{
			Score->EmitEventForDebug(Kind);
			Out.Logf(TEXT("seikan.ScoreEvent: %s"), SKKBScoreEventKindName(Kind));
		}
	}

	void ScoreSettleCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!IsGameWorld(World))
		{
			Out.Logf(TEXT("seikan.ScoreSettle: PIE or a game world only; start PIE to settle the combo"));
			return;
		}
		ESKKBSettleKind Kind = ESKKBSettleKind::Auto;
		if (Args.Num() != 1 || !ParseSKKBScoreSettleKind(Args[0], Kind))
		{
			Out.Logf(TEXT("Usage: seikan.ScoreSettle auto|interrupt|matchEnd"));
			return;
		}
		if (USKKBScoreComponent* Score = FirstSKKBScore(World, Out, TEXT("seikan.ScoreSettle")))
		{
			Score->SettleForDebug(Kind);
			Out.Logf(TEXT("seikan.ScoreSettle: %s"), SKKBScoreSettleKindName(Kind));
		}
	}

	void ScoreResetCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!IsGameWorld(World))
		{
			Out.Logf(TEXT("seikan.ScoreReset: PIE or a game world only; start PIE to reset the score"));
			return;
		}
		if (!Args.IsEmpty())
		{
			Out.Logf(TEXT("Usage: seikan.ScoreReset"));
			return;
		}
		ASKKBShipPawn* Ship = FirstSKKBShip(World);
		if (!Ship)
		{
			Out.Logf(TEXT("seikan.ScoreReset: no SKKB ship in this world"));
			return;
		}
		// The new ship has no reset key, and the HUD's reset path needs a way to be reached: ResetTo the current pose
		// clears the score through OnReset and keeps the ship where it is, but stopped: it also zeroes the velocity,
		// ends a drift and clears the throttle and the afterburner.
		Ship->ResetTo(Ship->GetActorTransform());
		Out.Logf(TEXT("seikan.ScoreReset: %s"), *Ship->GetName());
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ScoreEventConsoleCommand(
		TEXT("seikan.ScoreEvent"),
		TEXT("seikan.ScoreEvent nearMiss|sharpTurn|drift|delivery: fires one score event on the first SKKB ship, ")
		TEXT("for trying the rules without flying the trick."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ScoreEventCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ScoreSettleConsoleCommand(
		TEXT("seikan.ScoreSettle"),
		TEXT("seikan.ScoreSettle auto|interrupt|matchEnd: settles the open combo on the first SKKB ship as that kind."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ScoreSettleCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ScoreResetConsoleCommand(
		TEXT("seikan.ScoreReset"),
		TEXT("seikan.ScoreReset: resets the first SKKB ship through its own ResetTo, which clears the score and combo ")
		TEXT("and also stops the ship where it is."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ScoreResetCommand));
}

void SKKBScoreDebug::DrawIfEnabled(const USKKBScoreComponent& Score)
{
	if (!GEngine || CVarSKKBScoreDebug.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FSKKBScoreSnapshot Snapshot = Score.GetSnapshot();
	// The prototype's two lines (04 §6.3): score, pool and energy as integers, two decimals on the multiplier and the
	// combo timer.
	GEngine->AddOnScreenDebugMessage(SKKBScoreDebugLineKey, 0.f, FColor::White,
		FString::Printf(TEXT("SCORE %.0f POOL %.0f MULT %.2f"),
			FMath::FloorToDouble(Snapshot.TotalScore), Snapshot.Pool, Snapshot.Mult));
	GEngine->AddOnScreenDebugMessage(SKKBScoreDebugTimerKey, 0.f, FColor::White,
		FString::Printf(TEXT("TIMER %.2f CHAIN %d ENERGY %.0f"),
			Snapshot.ComboTimeLeft, Snapshot.ChainCount,
			FMath::FloorToDouble(static_cast<double>(Snapshot.Energy))));
}

#endif // !UE_BUILD_SHIPPING
