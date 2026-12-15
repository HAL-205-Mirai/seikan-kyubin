#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Delivery/Round/DeliveryFact.h"
#include "Score/ScoreComboRules.h"
#include "Score/SKKBScoreTuning.h"
#include "SKKBScoreComponent.generated.h"

class UDeliveryEventsComponent;
class UGameRoundClockComponent;
class UPrimitiveComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogSKKBScore, Log, All);

namespace SKKBScoreTags
{
	/** The actor tag that makes a body a near-miss target besides every APlanet and AStar. */
	const FName NearMissTarget = TEXT("NearMissTarget");
}

/**
 * Everything one step reads from the ship, in the units the rules use at the engine boundary: cm and deg/s on the
 * ship's side, metres and degrees in the rules. StepForTest injects it; TickComponent fills it from the ship.
 */
struct FSKKBScoreSample
{
	FVector ShipLocationCm = FVector::ZeroVector;
	float SpeedMs = 0.f;
	bool bAfterburner = false;
	/** Body rates, deg/s: X = roll right, Y = pitch up, Z = yaw right. */
	FVector RatesDeg = FVector::ZeroVector;
	/** The yaw rate the control tuning reaches at full stick, deg/s. */
	float TurnRateDeg = 0.f;
	/** The pitch rate the control tuning reaches at full stick, deg/s. */
	float PitchRateDeg = 0.f;
	float ShipRadiusM = 1.f;
};

/** The score and combo state one HUD gather reads, taken from one moment. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBScoreSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	double TotalScore = 0.0;

	/** The round's best single combo payout; the record client uploads it as the ranking API's max_combo. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	double BestComboScore = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	float Energy = 0.f;

	/** Energy over the params' EnergyMax, 0..1. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	float Energy01 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	double Pool = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	float Mult = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	float MultMax = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	float ComboTimeLeft = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	float ComboWindowSeconds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	bool bComboActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 ChainCount = 0;

	/** Events since the last reset; probes read them. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 EventCount = 0;

	/** Settles since the last reset. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 SettleCount = 0;

	/** Interrupt settles since the last reset. */
	UPROPERTY(BlueprintReadOnly, Category = "Score")
	int32 InterruptCount = 0;
};

/** One entry of the HUD's ordered queue. SnapshotAfter is filled for Settle and Reset. */
struct FSKKBScoreNotice
{
	enum class EType : uint8
	{
		Event,
		Settle,
		Reset
	};

	EType Type = EType::Event;
	FScoreEvent Event;
	FScoreSettle Settle;
	FSKKBScoreSnapshot SnapshotAfter;
};

/** What one HUD gather reads, coherent as a unit. */
struct FSKKBScoreDrain
{
	TArray<FSKKBScoreNotice> Notices;
	FSKKBScoreSnapshot Snapshot;
};

/** One near-miss body from the last scan. */
struct FSKKBScoreTarget
{
	TWeakObjectPtr<AActor> Actor;

	/** A tagged actor's largest primitive, whose bounds are read every step. Unset for a planet, which has a radius. */
	TWeakObjectPtr<const UPrimitiveComponent> Primitive;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FSKKBScoreEventSignature, ESKKBScoreEventKind, Kind, float, Base,
	double, PoolAfter, float, MultAfter, int32, Chain);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSKKBScoreSettledSignature, ESKKBSettleKind, Kind, double, Score);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSKKBScoreResetSignature);

/**
 * The score and combo system on the ship: it fills the rules' step input from the ship's telemetry and its flight
 * events, runs ScoreCombo::Step, and publishes the results as an ordered queue and three Blueprint events.
 *
 * The component ticks after its owner's tick, so it reads the frame's telemetry, and not while paused. The rules
 * numbers come from a tuning asset (TuningAsset, from Config/DefaultGame.ini), read every step; a failed load uses
 * the C++ defaults. A component on anything but an SKKB ship warns once and does not tick.
 */
UCLASS(Config = Game, ClassGroup = (Ship))
class SEIKANKYUBIN_API USKKBScoreComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBScoreComponent();

	/** The live state. Reads the tuning asset's numbers for its limits, so an edit applies at once. */
	UFUNCTION(BlueprintPure, Category = "Score")
	FSKKBScoreSnapshot GetSnapshot() const;

	/** Counts one delivery without a fact; it is applied at the next step. */
	UFUNCTION(BlueprintCallable, Category = "Score")
	void NotifyDelivery();

	/** Counts one delivery that carries its fact; it is applied at the next step. */
	void NotifyDelivery(const FDeliveryFact& Fact);

	/** Counts a Cargo.Delivered fact of the owner ship; every other fact is ignored. */
	void HandleDeliveryFact(const FDeliveryFact& Fact);

	/** Settles the open combo now, or right after the running publication; no-op on a closed combo. */
	UFUNCTION(BlueprintCallable, Category = "Score")
	void SettleMatchEnd();

	/**
	 * Notices up to and including the first Settle or Reset; the rest stays for the next call. Snapshot is that
	 * boundary's SnapshotAfter, or the live snapshot when the returned notices hold no boundary.
	 */
	FSKKBScoreDrain TakeNotices();

	/** Kind, Base, PoolAfter, MultAfter, Chain: one score event, after the step that made it. */
	UPROPERTY(BlueprintAssignable, Category = "Score")
	FSKKBScoreEventSignature OnScoreEvent;

	/** Kind, Score: one combo payout. */
	UPROPERTY(BlueprintAssignable, Category = "Score")
	FSKKBScoreSettledSignature OnScoreSettled;

	UPROPERTY(BlueprintAssignable, Category = "Score")
	FSKKBScoreResetSignature OnScoreReset;

#if !UE_BUILD_SHIPPING
	/** One event through the normal publication: notice, delegate, log and counters. */
	void EmitEventForDebug(ESKKBScoreEventKind Kind);

	/** One settle through the normal publication. */
	void SettleForDebug(ESKKBSettleKind Kind);
#endif

#if WITH_DEV_AUTOMATION_TESTS
	/** The tick path with an injected sample, for the specs' bare world. */
	void StepForTest(const FSKKBScoreSample& Sample, float Dt);

	/** Replaces the tuning asset the rules read until the next reload. */
	void SetTuningForTest(USKKBScoreTuning* InTuning);

	/** Runs BeginPlay's load path again against Path. */
	void ReloadTuningForTest(const TSoftObjectPtr<USKKBScoreTuning>& Path);

	const TSoftObjectPtr<USKKBScoreTuning>& GetTuningAssetForTest() const;

	const TSet<int32>& GetLatchedBodyIdsForTest() const { return State.LatchedBodyIds; }

	const TArray<FDeliveryFact>& GetPendingDeliveriesForTest() const { return PendingDeliveries; }
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleContact(const FFlightContactEvent& Contact);

	UFUNCTION()
	void HandleDriftChanged(bool bDrifting);

	UFUNCTION()
	void HandleReset();

	/** Loads TuningAsset synchronously; a failed load logs one error and leaves Tuning null. */
	void LoadTuning();

	/** The numbers the rules read this step: the asset's when it loaded, else the C++ defaults. */
	FSKKBScoreParams GetParams() const;

	/** One rules step from Sample, then the publication. Dt <= 0 consumes nothing; a step in the round opening drops its input. */
	void StepWithSample(const FSKKBScoreSample& Sample, float Dt);

	/** Contacts and positions from the round opening would otherwise score or interrupt at the first step after it. */
	void DropPendingInput();

	TArray<FScoreDelivery> TakePendingDeliveries(const FSKKBScoreParams& Params);

	FSKKBScoreSnapshot MakeSnapshot() const;

	/**
	 * Rescans every APlanet, AStar and actor tagged NearMissTarget, holding them weakly, chooses each tagged
	 * actor's primitive, and drops the latch of any body that has left the list.
	 */
	void ScanTargets();

	/** Reads the current target positions, in rules units, for this step. */
	void BuildBodies(TArray<FScoreBody>& OutBodies) const;

	/** Queues one notice; over the cap the oldest non-Reset goes, and a Reset never does. */
	void AddNotice(const FSKKBScoreNotice& Notice);

	/** Adds the notices, updates the counters and the log, then broadcasts the step's output as one transaction. */
	void Publish(const TArray<FScoreEvent>& Events, const TArray<FScoreSettle>& Settles);

	/** Runs a reset or a match end that a listener asked for while Publish was broadcasting; a reset wins. */
	void RunDeferred();

	void DoReset();

	/** How many notices TakeNotices leaves at most; the oldest non-Reset ones are dropped. */
	static constexpr int32 MaxQueuedNotices = 64;

	/**
	 * The tuning asset, from Config/DefaultGame.ini:
	 * [/Script/SeikanKyubin.SKKBScoreComponent] TuningAsset=/Game/Score/DA_ScoreTuning.DA_ScoreTuning
	 */
	UPROPERTY(Config)
	TSoftObjectPtr<USKKBScoreTuning> TuningAsset;

	/** The loaded asset the rules read; null after a failed load, when the C++ defaults apply. */
	UPROPERTY(Transient)
	TObjectPtr<USKKBScoreTuning> Tuning;

	FScoreComboState State;

	TArray<FSKKBScoreNotice> Notices;

	/** The deliveries waiting for the next step; the rules read each one's cargo scale and rule penalty. */
	TArray<FDeliveryFact> PendingDeliveries;

	TWeakObjectPtr<UDeliveryEventsComponent> DeliveryEvents;
	FDelegateHandle DeliveryFactHandle;

	/** No step scores outside its round's play; its end settles the open combo. */
	TWeakObjectPtr<UGameRoundClockComponent> RoundClock;
	FDelegateHandle RoundEndedHandle;

	/** A planet contact that interrupts at the next step. */
	bool bPendingPlanetHit = false;

	/** Body ids touched since the last step, so the rules latch their near-miss check. */
	TArray<int32> PendingLatchIds;

	/** The drift state OnDriftChanged last reported. */
	bool bDrifting = false;

	/** The afterburner state of the last step, for the debug event's burn label and base. */
	bool bLastBurning = false;

	/** Time with no planet contact; the next contact after PlanetContactRearmSeconds is a new one. */
	float TimeSincePlanetContact = MAX_flt;

	/** True while a contact arrived since the last step, so that step does not age the timer. */
	bool bContactSinceLastStep = false;

	/** False on the first step and the first after a reset, when there is no segment to sweep. */
	bool bHasPreviousPosition = false;
	FVector PreviousPositionM = FVector::ZeroVector;

	float TimeSinceTargetScan = 1.f;
	TArray<FSKKBScoreTarget> Targets;

	int32 EventCount = 0;
	int32 SettleCount = 0;
	int32 InterruptCount = 0;

	bool bPublishing = false;
	bool bDeferredReset = false;
	bool bDeferredMatchEnd = false;

	/** Said once per component. */
	bool bWarnedWrongOwner = false;
};
