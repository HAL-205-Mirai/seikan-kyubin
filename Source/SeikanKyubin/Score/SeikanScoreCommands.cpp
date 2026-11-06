#include "Score/SeikanScoreCommands.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Score/SeikanScoreComponent.h"
#include "Ship/SeikanShipPawn.h"

#if !UE_BUILD_SHIPPING

namespace
{
	/** Two fixed keys, away from FlightReadout's 100..118: the engine updates each line in place. */
	constexpr int32 SeikanScoreDebugLineKey = 120;
	constexpr int32 SeikanScoreDebugTimerKey = 121;

	TAutoConsoleVariable<int32> CVarSeikanScoreDebug(
		TEXT("seikan.ScoreDebug"),
		0,
		TEXT("1 draws the score, pool, multiplier, combo timer, chain count and energy on screen; 0 draws nothing."),
		ECVF_Default);

	/** The first Seikan ship the world's actor list yields, like seikan.Tune; null without one. */
	ASeikanShipPawn* FirstSeikanShip(UWorld* World)
	{
		for (TActorIterator<ASeikanShipPawn> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	bool IsGameWorld(UWorld* World)
	{
		return World && World->IsGameWorld();
	}

	const TCHAR* SeikanScoreEventKindName(ESeikanScoreEventKind Kind)
	{
		switch (Kind)
		{
		case ESeikanScoreEventKind::NearMiss:
			return TEXT("nearMiss");
		case ESeikanScoreEventKind::SharpTurn:
			return TEXT("sharpTurn");
		case ESeikanScoreEventKind::Drift:
			return TEXT("drift");
		case ESeikanScoreEventKind::Delivery:
			return TEXT("delivery");
		}
		return TEXT("unknown");
	}

	const TCHAR* SeikanScoreSettleKindName(ESeikanSettleKind Kind)
	{
		switch (Kind)
		{
		case ESeikanSettleKind::Auto:
			return TEXT("auto");
		case ESeikanSettleKind::Interrupt:
			return TEXT("interrupt");
		case ESeikanSettleKind::MatchEnd:
			return TEXT("matchEnd");
		}
		return TEXT("unknown");
	}

	/** The event Arg names, ignoring case; false for anything else. */
	bool ParseSeikanScoreEventKind(const FString& Arg, ESeikanScoreEventKind& OutKind)
	{
		for (const ESeikanScoreEventKind Candidate : { ESeikanScoreEventKind::NearMiss,
			ESeikanScoreEventKind::SharpTurn, ESeikanScoreEventKind::Drift, ESeikanScoreEventKind::Delivery })
		{
			if (Arg.Equals(SeikanScoreEventKindName(Candidate), ESearchCase::IgnoreCase))
			{
				OutKind = Candidate;
				return true;
			}
		}
		return false;
	}

	/** The settle Arg names, ignoring case; false for anything else. */
	bool ParseSeikanScoreSettleKind(const FString& Arg, ESeikanSettleKind& OutKind)
	{
		for (const ESeikanSettleKind Candidate : { ESeikanSettleKind::Auto, ESeikanSettleKind::Interrupt,
			ESeikanSettleKind::MatchEnd })
		{
			if (Arg.Equals(SeikanScoreSettleKindName(Candidate), ESearchCase::IgnoreCase))
			{
				OutKind = Candidate;
				return true;
			}
		}
		return false;
	}

	/** The score component on the first Seikan ship, or null with the refusal in Out. */
	USeikanScoreComponent* FirstSeikanScore(UWorld* World, FOutputDevice& Out, const TCHAR* Command)
	{
		ASeikanShipPawn* Ship = FirstSeikanShip(World);
		if (!Ship)
		{
			Out.Logf(TEXT("%s: no Seikan ship in this world"), Command);
			return nullptr;
		}
		USeikanScoreComponent* Score = Ship->GetScoreComponent();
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
		ESeikanScoreEventKind Kind = ESeikanScoreEventKind::NearMiss;
		if (Args.Num() != 1 || !ParseSeikanScoreEventKind(Args[0], Kind))
		{
			Out.Logf(TEXT("Usage: seikan.ScoreEvent nearMiss|sharpTurn|drift|delivery"));
			return;
		}
		if (USeikanScoreComponent* Score = FirstSeikanScore(World, Out, TEXT("seikan.ScoreEvent")))
		{
			Score->EmitEventForDebug(Kind);
			Out.Logf(TEXT("seikan.ScoreEvent: %s"), SeikanScoreEventKindName(Kind));
		}
	}

	void ScoreSettleCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (!IsGameWorld(World))
		{
			Out.Logf(TEXT("seikan.ScoreSettle: PIE or a game world only; start PIE to settle the combo"));
			return;
		}
		ESeikanSettleKind Kind = ESeikanSettleKind::Auto;
		if (Args.Num() != 1 || !ParseSeikanScoreSettleKind(Args[0], Kind))
		{
			Out.Logf(TEXT("Usage: seikan.ScoreSettle auto|interrupt|matchEnd"));
			return;
		}
		if (USeikanScoreComponent* Score = FirstSeikanScore(World, Out, TEXT("seikan.ScoreSettle")))
		{
			Score->SettleForDebug(Kind);
			Out.Logf(TEXT("seikan.ScoreSettle: %s"), SeikanScoreSettleKindName(Kind));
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
		ASeikanShipPawn* Ship = FirstSeikanShip(World);
		if (!Ship)
		{
			Out.Logf(TEXT("seikan.ScoreReset: no Seikan ship in this world"));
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
		TEXT("seikan.ScoreEvent nearMiss|sharpTurn|drift|delivery: fires one score event on the first Seikan ship, ")
		TEXT("for trying the rules without flying the trick."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ScoreEventCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ScoreSettleConsoleCommand(
		TEXT("seikan.ScoreSettle"),
		TEXT("seikan.ScoreSettle auto|interrupt|matchEnd: settles the open combo on the first Seikan ship as that kind."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ScoreSettleCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ScoreResetConsoleCommand(
		TEXT("seikan.ScoreReset"),
		TEXT("seikan.ScoreReset: resets the first Seikan ship through its own ResetTo, which clears the score and combo ")
		TEXT("and also stops the ship where it is."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ScoreResetCommand));
}

void SeikanScoreDebug::DrawIfEnabled(const USeikanScoreComponent& Score)
{
	if (!GEngine || CVarSeikanScoreDebug.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FSeikanScoreSnapshot Snapshot = Score.GetSnapshot();
	// The prototype's two lines (04 §6.3): score, pool and energy as integers, two decimals on the multiplier and the
	// combo timer.
	GEngine->AddOnScreenDebugMessage(SeikanScoreDebugLineKey, 0.f, FColor::White,
		FString::Printf(TEXT("SCORE %.0f POOL %.0f MULT %.2f"),
			FMath::FloorToDouble(Snapshot.TotalScore), Snapshot.Pool, Snapshot.Mult));
	GEngine->AddOnScreenDebugMessage(SeikanScoreDebugTimerKey, 0.f, FColor::White,
		FString::Printf(TEXT("TIMER %.2f CHAIN %d ENERGY %.0f"),
			Snapshot.ComboTimeLeft, Snapshot.ChainCount,
			FMath::FloorToDouble(static_cast<double>(Snapshot.Energy))));
}

#endif // !UE_BUILD_SHIPPING
