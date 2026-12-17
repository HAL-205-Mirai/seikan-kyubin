#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SKKBRecordRoundHook.generated.h"

class AViewFlowDirector;
class UGameRoundClockComponent;
class USKKBRecordSubsystem;

/** Where the round hook's round-end work goes. The defaults call the game instance's record subsystem. */
struct FSKKBRecordRoundSink
{
	/** Clears the last play's display. */
	TFunction<void()> Clear;

	/** Begins a pending record while the score is being finalized. */
	TFunction<void()> BeginPending;

	/** Submits the play's final score and max combo. */
	TFunction<void(int32 Score, int32 MaxCombo)> Submit;
};

/**
 * Submits the round's play when the round clock ends, unless the view flow already skipped away from the round view or
 * the round was not 3 minutes long.
 * A world subsystem: it exists in game and PIE worlds, ticks itself, and follows the game state's round clock, so a
 * replaced game state gets a fresh subscription. The game instance's record subsystem receives the play; a test world
 * without a game instance makes the default sink do nothing.
 *
 * The round end event only begins the pending record: the snapshot is read on the next tick, after the score
 * component's own OnRoundEnded listener has settled the open combo, so the broadcast order does not matter. Whether
 * the play submits is decided from the view sampled on the last tick, for the same reason.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBRecordRoundHook : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override
	{
		RETURN_QUICK_DECLARE_CYCLE_STAT(USKKBRecordRoundHook, STATGROUP_Tickables);
	}

#if WITH_DEV_AUTOMATION_TESTS
	/** Replaces the default sink, which calls the game instance's record subsystem. */
	void SetSinkForTest(FSKKBRecordRoundSink InSink);
#endif

private:
	/** Follows the current game state's round clock, replacing an older subscription, and resets bWasInPlay to it. */
	void SubscribeToRoundClock();

	/** Unsubscribes from the round clock, if subscribed. */
	void UnsubscribeFromRoundClock();

	/** The round clock's OnRoundEnded: begins the pending record when the sampled view and the round's length allow the submission. */
	void HandleRoundEnded();

	/** The tick after a round end: submits the play, or clears it when the round cannot be submitted. */
	void SubmitPendingPlay();

	/** Samples whether the running view flow is showing the round view, for the next round end. */
	void SampleRoundView();

	/** The game instance's record subsystem, or null in a world without a game instance. */
	USKKBRecordSubsystem* GetRecordSubsystem() const;

	FSKKBRecordRoundSink Sink;

	TWeakObjectPtr<UGameRoundClockComponent> RoundClock;
	FDelegateHandle RoundEndedHandle;
	TWeakObjectPtr<AViewFlowDirector> FlowDirector;

	/** The last tick's view sample: whether the flow showed the round view, what it showed, and whether it moved. */
	bool bInRoundView = true;
	FName SampledViewName;
	bool bSampledTransitioning = false;

	/** The round clock's IsInPlay as of the last tick; false -> true means a new round began. */
	bool bWasInPlay = false;

	/** Set by the round end event; the next tick reads the settled snapshot. */
	bool bSubmitNextTick = false;

	/** USKKBRecordSettings::RoundViewName, read with each view sample so the log can name it. */
	FName RoundViewName;
};
