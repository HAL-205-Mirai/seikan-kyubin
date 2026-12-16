#include "Score/SKKBScoreComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Score/SKKBScoreCommands.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

DEFINE_LOG_CATEGORY(LogSKKBScore);

namespace
{
	const TCHAR* ScoreSettleKindName(ESKKBSettleKind Kind)
	{
		switch (Kind)
		{
		case ESKKBSettleKind::Auto:
			return TEXT("Auto");
		case ESKKBSettleKind::Interrupt:
			return TEXT("Interrupt");
		case ESKKBSettleKind::MatchEnd:
			return TEXT("MatchEnd");
		}
		return TEXT("Unknown");
	}

	FScoreDelivery ScoreDeliveryOf(const FDeliveryFact& Fact, const FSKKBScoreParams& Params)
	{
		FScoreDelivery Delivery;
		Delivery.Outcome = Fact.GetOutcome();
		if (const UCargoTypeDefinition* CargoType = Fact.CargoType.Get())
		{
			Delivery.CargoScale = CargoType->DeliveryScoreScale;
			Delivery.CargoName = CargoType->DisplayName.ToString();
			if (const UCargoRule* Rule = CargoType->RuleTemplate)
			{
				Delivery.KindLabel = Rule->Hud.DeliveryScoreLabel.ToString();
			}
		}
		if (Fact.RuleResult == ECargoRuleResult::Failed)
		{
			Delivery.PenaltyScale = Params.DeliveryRuleFailedScale;
		}
		if (Fact.bPerfect)
		{
			Delivery.MethodScale = Params.GateDeliveryScoreScale;
		}
		return Delivery;
	}

	/** What a tagged body is measured from: its largest primitive by bounds, colliding or not. */
	const UPrimitiveComponent* FindLargestPrimitive(const AActor& Actor)
	{
		const UPrimitiveComponent* Largest = nullptr;
		float LargestRadius = -1.f;
		TInlineComponentArray<UPrimitiveComponent*> Primitives;
		Actor.GetComponents(Primitives);
		for (const UPrimitiveComponent* Primitive : Primitives)
		{
			if (Primitive->Bounds.SphereRadius > LargestRadius)
			{
				LargestRadius = Primitive->Bounds.SphereRadius;
				Largest = Primitive;
			}
		}
		return Largest;
	}
}

USKKBScoreComponent::USKKBScoreComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
	// The step reads this frame's telemetry and flight events, so it runs after the ship's own tick.
	if (AActor* Owner = GetOwner())
	{
		PrimaryComponentTick.AddPrerequisite(Owner, Owner->PrimaryActorTick);
	}
}

void USKKBScoreComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadTuning();

	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	if (!Ship)
	{
		if (!bWarnedWrongOwner)
		{
			bWarnedWrongOwner = true;
			UE_LOG(LogSKKBScore, Warning,
				TEXT("ScoreComponent on '%s' is not an ASKKBShipPawn; it will not tick"),
				GetOwner() ? *GetOwner()->GetName() : TEXT("no owner"));
		}
		SetComponentTickEnabled(false);
		return;
	}

	Ship->OnContact.AddDynamic(this, &USKKBScoreComponent::HandleContact);
	Ship->OnDriftChanged.AddDynamic(this, &USKKBScoreComponent::HandleDriftChanged);
	Ship->OnReset.AddDynamic(this, &USKKBScoreComponent::HandleReset);

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	DeliveryEvents = GameState ? GameState->FindComponentByClass<UDeliveryEventsComponent>() : nullptr;
	RoundClock = GameState ? GameState->FindComponentByClass<UGameRoundClockComponent>() : nullptr;
	if (UDeliveryEventsComponent* RoundEvents = DeliveryEvents.Get())
	{
		DeliveryFactHandle = RoundEvents->OnFact.AddUObject(this, &USKKBScoreComponent::HandleDeliveryFact);
	}
	if (UGameRoundClockComponent* Clock = RoundClock.Get())
	{
		RoundEndedHandle = Clock->OnRoundEnded.AddUObject(this, &USKKBScoreComponent::SettleMatchEnd);
	}

	// A HUD starts from its own defaults, a full energy bar among them. This first boundary hands it the real values;
	// it is not a reset of the score, so OnScoreReset stays quiet.
	FSKKBScoreNotice StartNotice;
	StartNotice.Type = FSKKBScoreNotice::EType::Reset;
	StartNotice.SnapshotAfter = MakeSnapshot();
	AddNotice(StartNotice);
}

void USKKBScoreComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryEventsComponent* RoundEvents = DeliveryEvents.Get())
	{
		RoundEvents->OnFact.Remove(DeliveryFactHandle);
	}
	if (UGameRoundClockComponent* Clock = RoundClock.Get())
	{
		Clock->OnRoundEnded.Remove(RoundEndedHandle);
	}
	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->OnContact.RemoveDynamic(this, &USKKBScoreComponent::HandleContact);
		Ship->OnDriftChanged.RemoveDynamic(this, &USKKBScoreComponent::HandleDriftChanged);
		Ship->OnReset.RemoveDynamic(this, &USKKBScoreComponent::HandleReset);
	}
	Super::EndPlay(EndPlayReason);
}

void USKKBScoreComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}

	FSKKBScoreSample Sample;
	Sample.ShipLocationCm = Ship->GetActorLocation();

	const FFlightTelemetry Telemetry = Ship->GetTelemetry();
	Sample.SpeedMs = Telemetry.SpeedMs;
	Sample.bAfterburner = Telemetry.bAfterburner;
	Sample.RatesDeg = Telemetry.RatesDeg;

	FFlightControlParams Control;
	Ship->GetEffectiveControlParams(Control);
	Sample.TurnRateDeg = Control.TurnRate;
	Sample.PitchRateDeg = Control.PitchRate;

	// The ship's radius comes from its numbers, never from the tuning asset the score owns.
	if (const USKKBShipTuning* Numbers = Ship->GetShipNumbers())
	{
		Sample.ShipRadiusM = Numbers->CollisionRadiusM;
	}

	StepWithSample(Sample, DeltaTime);

	SKKBScoreDebug::DrawIfEnabled(*this);
}

FSKKBScoreSnapshot USKKBScoreComponent::GetSnapshot() const
{
	return MakeSnapshot();
}

void USKKBScoreComponent::NotifyDelivery()
{
	PendingDeliveries.Emplace();
}

void USKKBScoreComponent::NotifyDelivery(const FDeliveryFact& Fact)
{
	PendingDeliveries.Add(Fact);
}

void USKKBScoreComponent::HandleDeliveryFact(const FDeliveryFact& Fact)
{
	if (Fact.Type == DeliveryTags::CargoDelivered && Fact.Ship.Get() == GetOwner())
	{
		NotifyDelivery(Fact);
	}
}

void USKKBScoreComponent::SettleMatchEnd()
{
	if (bPublishing)
	{
		bDeferredMatchEnd = true;
		return;
	}

	const FSKKBScoreParams Params = GetParams();
	FScoreFrame Frame;
	ScoreCombo::ApplyDeliveries(State, Frame, TakePendingDeliveries(Params), Params);
	if (const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, ESKKBSettleKind::MatchEnd, Params))
	{
		Frame.Settles.Add(*Settled);
	}
	if (!Frame.Events.IsEmpty() || !Frame.Settles.IsEmpty())
	{
		Publish(Frame.Events, Frame.Settles);
	}
}

FSKKBScoreDrain USKKBScoreComponent::TakeNotices()
{
	FSKKBScoreDrain Drain;
	int32 Count = Notices.Num();
	bool bFoundBoundary = false;
	for (int32 Index = 0; Index < Notices.Num(); ++Index)
	{
		if (Notices[Index].Type != FSKKBScoreNotice::EType::Event)
		{
			Count = Index + 1;
			Drain.Snapshot = Notices[Index].SnapshotAfter;
			bFoundBoundary = true;
			break;
		}
	}
	if (!bFoundBoundary)
	{
		Drain.Snapshot = MakeSnapshot();
	}

	if (Count > 0)
	{
		Drain.Notices.Append(Notices.GetData(), Count);
		Notices.RemoveAt(0, Count, EAllowShrinking::No);
	}
	return Drain;
}

#if !UE_BUILD_SHIPPING
void USKKBScoreComponent::EmitEventForDebug(ESKKBScoreEventKind Kind)
{
	const FSKKBScoreParams Params = GetParams();
	const FScoreEvent Event = ScoreCombo::EmitForDebug(State, Kind, bLastBurning, Params);
	TArray<FScoreEvent> Events;
	Events.Add(Event);
	TArray<FScoreSettle> NoSettles;
	Publish(Events, NoSettles);
}

void USKKBScoreComponent::SettleForDebug(ESKKBSettleKind Kind)
{
	const FSKKBScoreParams Params = GetParams();
	if (const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, Kind, Params))
	{
		TArray<FScoreEvent> NoEvents;
		TArray<FScoreSettle> Settles;
		Settles.Add(*Settled);
		Publish(NoEvents, Settles);
	}
}
#endif // !UE_BUILD_SHIPPING

#if WITH_DEV_AUTOMATION_TESTS
void USKKBScoreComponent::StepForTest(const FSKKBScoreSample& Sample, float Dt)
{
	StepWithSample(Sample, Dt);
}

void USKKBScoreComponent::SetTuningForTest(USKKBScoreTuning* InTuning)
{
	Tuning = InTuning;
}

void USKKBScoreComponent::ReloadTuningForTest(const TSoftObjectPtr<USKKBScoreTuning>& Path)
{
	TuningAsset = Path;
	LoadTuning();
}

const TSoftObjectPtr<USKKBScoreTuning>& USKKBScoreComponent::GetTuningAssetForTest() const
{
	return TuningAsset;
}
#endif // WITH_DEV_AUTOMATION_TESTS

void USKKBScoreComponent::HandleContact(const FFlightContactEvent& Contact)
{
	AActor* Other = Contact.OtherActor;
	if (!Other)
	{
		return;
	}

	// The actor itself, not the target list, which is only rescanned once a second.
	const bool bPlanet = Other->IsA<APlanet>() || Other->IsA<AStar>();
	if (bPlanet)
	{
		const FSKKBScoreParams Params = GetParams();
		if (TimeSincePlanetContact >= Params.PlanetContactRearmSeconds)
		{
			bPendingPlanetHit = true;
		}
		// A frame with a contact never ages the timer, however long it is.
		TimeSincePlanetContact = 0.f;
		bContactSinceLastStep = true;
	}

	// A planet or a tagged target latches on contact, so the pass that follows the touch cannot score; a tagged
	// target never interrupts.
	if (bPlanet || Other->ActorHasTag(SKKBScoreTags::NearMissTarget))
	{
		PendingLatchIds.AddUnique(Other->GetUniqueID());
	}
}

void USKKBScoreComponent::HandleDriftChanged(bool bInDrifting)
{
	bDrifting = bInDrifting;
}

void USKKBScoreComponent::HandleReset()
{
	if (bPublishing)
	{
		bDeferredReset = true;
		return;
	}

	DoReset();
}

void USKKBScoreComponent::LoadTuning()
{
	Tuning = TuningAsset.LoadSynchronous();
	if (!Tuning)
	{
		UE_LOG(LogSKKBScore, Error, TEXT("Score tuning asset '%s' did not load; using the C++ defaults"),
			*TuningAsset.ToString());
	}
}

FSKKBScoreParams USKKBScoreComponent::GetParams() const
{
	// Read every call, so an edit to the asset applies at the next step.
	return Tuning ? Tuning->Score : FSKKBScoreParams();
}

void USKKBScoreComponent::StepWithSample(const FSKKBScoreSample& Sample, float Dt)
{
	if (Dt <= 0.f)
	{
		// A zero or negative step consumes nothing: pending deliveries, hits and latches wait for a real step.
		return;
	}
	if (const UGameRoundClockComponent* Clock = RoundClock.Get(); Clock && !Clock->IsInPlay())
	{
		DropPendingInput();
		return;
	}

	const FSKKBScoreParams Params = GetParams();

	if (!bContactSinceLastStep)
	{
		TimeSincePlanetContact += Dt;
	}
	bContactSinceLastStep = false;

	// The target list is rescanned once a second; the positions are read again below every step.
	TimeSinceTargetScan += Dt;
	if (TimeSinceTargetScan >= 1.f)
	{
		ScanTargets();
		TimeSinceTargetScan = 0.f;
	}

	FScoreStepInput Input;
	Input.ShipRadiusM = Sample.ShipRadiusM;
	Input.SpeedMs = Sample.SpeedMs;
	Input.bBurning = Sample.bAfterburner;
	Input.bDrifting = bDrifting;
	Input.TurnAmountDeg =
		static_cast<float>(FMath::Abs(Sample.RatesDeg.Z) + FMath::Abs(Sample.RatesDeg.Y)) * Dt;
	const float YawRatio = Sample.TurnRateDeg > 0.f
		? static_cast<float>(FMath::Abs(Sample.RatesDeg.Z)) / Sample.TurnRateDeg
		: 0.f;
	const float PitchRatio = Sample.PitchRateDeg > 0.f
		? static_cast<float>(FMath::Abs(Sample.RatesDeg.Y)) / Sample.PitchRateDeg
		: 0.f;
	Input.TurnRateRatio = FMath::Max(YawRatio, PitchRatio);
	const TArray<FScoreDelivery> Deliveries = TakePendingDeliveries(Params);
	Input.Deliveries = Deliveries;
	Input.bPlanetHit = bPendingPlanetHit;
	bPendingPlanetHit = false;

	TArray<int32> LatchIds = MoveTemp(PendingLatchIds);
	PendingLatchIds.Reset();
	Input.LatchBodyIds = LatchIds;

	const FVector ToM = Sample.ShipLocationCm / 100.0;
	if (bHasPreviousPosition)
	{
		Input.FromM = PreviousPositionM;
		const double MovementM = (ToM - PreviousPositionM).Size();
		Input.bSweepValid = MovementM <= FMath::Max(2.0 * Sample.SpeedMs * Dt, 1.0);
	}
	else
	{
		// The first step, and the first after a reset: there is no segment to sweep.
		Input.FromM = ToM;
		Input.bSweepValid = false;
	}
	Input.ToM = ToM;
	PreviousPositionM = ToM;
	bHasPreviousPosition = true;

	TArray<FScoreBody> Bodies;
	BuildBodies(Bodies);
	Input.Bodies = Bodies;

	bLastBurning = Sample.bAfterburner;

	const FScoreFrame Frame = ScoreCombo::Step(State, Input, Dt, Params);
	Publish(Frame.Events, Frame.Settles);
}

TArray<FScoreDelivery> USKKBScoreComponent::TakePendingDeliveries(const FSKKBScoreParams& Params)
{
	TArray<FScoreDelivery> Deliveries;
	for (const FDeliveryFact& Fact : PendingDeliveries)
	{
		Deliveries.Add(ScoreDeliveryOf(Fact, Params));
	}
	PendingDeliveries.Reset();
	return Deliveries;
}

void USKKBScoreComponent::DropPendingInput()
{
	PendingDeliveries.Reset();
	PendingLatchIds.Reset();
	bPendingPlanetHit = false;
	bContactSinceLastStep = false;
	bHasPreviousPosition = false;
}

FSKKBScoreSnapshot USKKBScoreComponent::MakeSnapshot() const
{
	const FSKKBScoreParams Params = GetParams();

	FSKKBScoreSnapshot Snapshot;
	Snapshot.TotalScore = State.TotalScore;
	Snapshot.BestComboScore = State.BestSettleScore;
	Snapshot.Energy = static_cast<float>(State.Energy);
	Snapshot.Energy01 = Params.EnergyMax > 0.f
		? static_cast<float>(State.Energy / static_cast<double>(Params.EnergyMax))
		: 0.f;
	Snapshot.Pool = State.Pool;
	Snapshot.Mult = State.Mult;
	Snapshot.MultMax = Params.MultMax;
	Snapshot.ComboTimeLeft = State.ComboTimer;
	Snapshot.ComboWindowSeconds = Params.ComboWindowSeconds;
	Snapshot.bComboActive = State.bComboActive;
	Snapshot.ChainCount = State.ChainCount;
	Snapshot.EventCount = EventCount;
	Snapshot.SettleCount = SettleCount;
	Snapshot.InterruptCount = InterruptCount;
	return Snapshot;
}

void USKKBScoreComponent::ScanTargets()
{
	Targets.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TSet<int32> LiveIds;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		// A planet or a star is measured from its own radius, not its largest primitive: a star's glow is far wider.
		if (Actor->IsA<APlanet>() || Actor->IsA<AStar>())
		{
			Targets.AddDefaulted_GetRef().Actor = Actor;
			LiveIds.Add(Actor->GetUniqueID());
		}
		else if (Actor->ActorHasTag(SKKBScoreTags::NearMissTarget))
		{
			FSKKBScoreTarget& Target = Targets.AddDefaulted_GetRef();
			Target.Actor = Actor;
			Target.Primitive = FindLargestPrimitive(*Actor);
			LiveIds.Add(Actor->GetUniqueID());
		}
	}

	// A body that left the list never reaches the rules' rearm check again, so its latch would stay until a reset.
	// Only those go: a live body keeps its state, latched or free to score.
	State.LatchedBodyIds = State.LatchedBodyIds.Intersect(LiveIds);
}

void USKKBScoreComponent::BuildBodies(TArray<FScoreBody>& OutBodies) const
{
	for (const FSKKBScoreTarget& Target : Targets)
	{
		const AActor* Actor = Target.Actor.Get();
		if (!Actor)
		{
			continue;
		}

		FScoreBody Body;
		Body.Id = Actor->GetUniqueID();

		if (const APlanet* Planet = Cast<APlanet>(Actor))
		{
			Body.PositionM = Planet->GetActorLocation() / 100.0;
			Body.RadiusM = Planet->GetCollisionRadiusCm() / 100.f;
			OutBodies.Add(Body);
			continue;
		}
		if (const AStar* Star = Cast<AStar>(Actor))
		{
			Body.PositionM = Star->GetActorLocation() / 100.0;
			Body.RadiusM = Star->GetBodyRadiusCm() / 100.f;
			OutBodies.Add(Body);
			continue;
		}

		// The primitive the last scan chose; only if it has gone since is the actor searched again.
		const UPrimitiveComponent* Primitive = Target.Primitive.Get();
		if (!Primitive)
		{
			Primitive = FindLargestPrimitive(*Actor);
		}
		if (!Primitive)
		{
			continue;
		}
		Body.PositionM = Primitive->Bounds.Origin / 100.0;
		Body.RadiusM = Primitive->Bounds.SphereRadius / 100.f;
		OutBodies.Add(Body);
	}
}

void USKKBScoreComponent::AddNotice(const FSKKBScoreNotice& Notice)
{
	Notices.Add(Notice);
	if (Notices.Num() > MaxQueuedNotices)
	{
		const int32 OldestDroppable = Notices.IndexOfByPredicate([](const FSKKBScoreNotice& Queued)
		{
			return Queued.Type != FSKKBScoreNotice::EType::Reset;
		});
		if (OldestDroppable != INDEX_NONE)
		{
			Notices.RemoveAt(OldestDroppable, EAllowShrinking::No);
		}
	}
}

void USKKBScoreComponent::Publish(const TArray<FScoreEvent>& Events, const TArray<FScoreSettle>& Settles)
{
	// The counters and the log cover everything the step produced, whatever the queue kept. They go first so a
	// settle's SnapshotAfter carries this step's counts too; nothing observes the state before the broadcasts.
	// One time stamp for every line this step logs.
	const double LogTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (const FScoreEvent& Event : Events)
	{
		++EventCount;
		UE_LOG(LogSKKBScore, Log, TEXT("Event %s at %.2f s: base %.0f, pool %.0f, mult %.2f, chain %d"),
			*Event.Label, LogTimeSeconds, Event.Base, Event.PoolAfter, Event.MultAfter, Event.Chain);
	}
	for (const FScoreSettle& Settle : Settles)
	{
		++SettleCount;
		if (Settle.Kind == ESKKBSettleKind::Interrupt)
		{
			++InterruptCount;
		}
		UE_LOG(LogSKKBScore, Log, TEXT("Settle %s at %.2f s: pool %.0f, mult %.2f, score %.0f, total %.0f"),
			ScoreSettleKindName(Settle.Kind), LogTimeSeconds, Settle.PoolBefore, Settle.MultBefore,
			Settle.Score, State.TotalScore);
	}

	// Every notice next: the events, then the settles, each settle carrying the snapshot after it.
	for (const FScoreEvent& Event : Events)
	{
		FSKKBScoreNotice Notice;
		Notice.Type = FSKKBScoreNotice::EType::Event;
		Notice.Event = Event;
		AddNotice(Notice);
	}
	for (const FScoreSettle& Settle : Settles)
	{
		FSKKBScoreNotice Notice;
		Notice.Type = FSKKBScoreNotice::EType::Settle;
		Notice.Settle = Settle;
		Notice.SnapshotAfter = MakeSnapshot();
		AddNotice(Notice);
	}

	// One transaction: the listeners see this step's whole output in order. The arrays are the caller's locals, so a
	// listener that resets the ship cannot cut the broadcast short or reorder it.
	bPublishing = true;
	for (const FScoreEvent& Event : Events)
	{
		OnScoreEvent.Broadcast(Event.Kind, Event.Base, Event.PoolAfter, Event.MultAfter, Event.Chain);
	}
	for (const FScoreSettle& Settle : Settles)
	{
		OnScoreSettled.Broadcast(Settle.Kind, Settle.Score);
	}
	bPublishing = false;

	RunDeferred();
}

void USKKBScoreComponent::RunDeferred()
{
	if (bDeferredReset)
	{
		// A reset asked for during the publication wins over a match end asked for in the same one.
		bDeferredReset = false;
		bDeferredMatchEnd = false;
		DoReset();
	}
	else if (bDeferredMatchEnd)
	{
		bDeferredMatchEnd = false;
		SettleMatchEnd();
	}
}

void USKKBScoreComponent::DoReset()
{
	ScoreCombo::Reset(State);

	PendingDeliveries.Reset();
	PendingLatchIds.Reset();
	bPendingPlanetHit = false;
	bDrifting = false;
	TimeSincePlanetContact = MAX_flt;
	bContactSinceLastStep = false;
	bHasPreviousPosition = false;
	PreviousPositionM = FVector::ZeroVector;
	EventCount = 0;
	SettleCount = 0;
	InterruptCount = 0;

	Notices.Reset();
	FSKKBScoreNotice ResetNotice;
	ResetNotice.Type = FSKKBScoreNotice::EType::Reset;
	ResetNotice.SnapshotAfter = MakeSnapshot();
	AddNotice(ResetNotice);

	OnScoreReset.Broadcast();
	UE_LOG(LogSKKBScore, Log, TEXT("Reset: score, combo, pending input and queued notices cleared"));
}
