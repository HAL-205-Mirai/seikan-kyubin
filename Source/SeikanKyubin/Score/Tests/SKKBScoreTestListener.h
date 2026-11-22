#pragma once

#include "CoreMinimal.h"
#include "Breakable/SKKBBreakableComponent.h"
#include "Score/ScoreComboParams.h"
#include "Score/SKKBScoreComponent.h"
#include "SKKBScoreTestListener.generated.h"

/**
 * Binds to the score component's three events and records every call in order with its payload: the component spec's
 * listener. One object per test, created with the ship as its outer so the engine keeps it alive.
 *
 * FirstEventAction runs once, from inside the first OnScoreEvent broadcast, and is what the one-transaction test uses
 * to make a listener settle the match or reset the ship while the component is publishing.
 */
UCLASS()
class USKKBScoreTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnRockBroken(USKKBBreakableComponent* Breakable, const FSKKBBreakContext& Context)
	{
		if (BrokenAction) { BrokenAction(Breakable); }
	}

	TFunction<void(USKKBBreakableComponent*)> BrokenAction;
	UFUNCTION()
	void OnScoreEvent(ESKKBScoreEventKind Kind, float Base, double PoolAfter, float MultAfter, int32 Chain)
	{
		++EventCount;
		EventKinds.Add(Kind);
		EventBases.Add(Base);
		EventPoolsAfter.Add(PoolAfter);
		EventMultsAfter.Add(MultAfter);
		EventChains.Add(Chain);
		EventOrder.Add(TEXT("event"));
		ActOnce();
	}

	UFUNCTION()
	void OnScoreSettled(ESKKBSettleKind Kind, double Score)
	{
		++SettleCount;
		SettleKinds.Add(Kind);
		SettleScores.Add(Score);
		EventOrder.Add(TEXT("settle"));
	}

	UFUNCTION()
	void OnScoreReset()
	{
		++ResetCount;
		EventOrder.Add(TEXT("reset"));
	}

	/** Clears everything recorded so far, including the first-event action. */
	void Clear()
	{
		EventCount = 0;
		EventKinds.Reset();
		EventBases.Reset();
		EventPoolsAfter.Reset();
		EventMultsAfter.Reset();
		EventChains.Reset();
		SettleCount = 0;
		SettleKinds.Reset();
		SettleScores.Reset();
		ResetCount = 0;
		EventOrder.Reset();
		bActed = false;
		FirstEventAction = nullptr;
	}

	/** Settles the events this listener has recorded, by kind. */
	int32 CountSettles(ESKKBSettleKind Kind) const
	{
		int32 Count = 0;
		for (const ESKKBSettleKind Recorded : SettleKinds)
		{
			if (Recorded == Kind)
			{
				++Count;
			}
		}
		return Count;
	}

	/** Counts the events of Kind this listener has recorded. */
	int32 CountEvents(ESKKBScoreEventKind Kind) const
	{
		int32 Count = 0;
		for (const ESKKBScoreEventKind Recorded : EventKinds)
		{
			if (Recorded == Kind)
			{
				++Count;
			}
		}
		return Count;
	}

	/** Runs once, from the first event broadcast; the payloads are already recorded when it runs. */
	TFunction<void()> FirstEventAction;

	int32 EventCount = 0;
	TArray<ESKKBScoreEventKind> EventKinds;
	TArray<float> EventBases;
	TArray<double> EventPoolsAfter;
	TArray<float> EventMultsAfter;
	TArray<int32> EventChains;

	int32 SettleCount = 0;
	TArray<ESKKBSettleKind> SettleKinds;
	TArray<double> SettleScores;

	int32 ResetCount = 0;

	/** Every delegate call in the order it arrived: "event", "settle" or "reset". */
	TArray<FString> EventOrder;

private:
	void ActOnce()
	{
		if (!bActed && FirstEventAction)
		{
			bActed = true;
			TFunction<void()> Action = MoveTemp(FirstEventAction);
			FirstEventAction = nullptr;
			Action();
		}
	}

	bool bActed = false;
};
