#include "Score/SeikanScoreComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Score/SeikanScoreCommands.h"
#include "Ship/SeikanShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

DEFINE_LOG_CATEGORY(LogSeikanScore);

namespace
{
	const TCHAR* ScoreSettleKindName(ESeikanSettleKind Kind)
	{
		switch (Kind)
		{
		case ESeikanSettleKind::Auto:
			return TEXT("Auto");
		case ESeikanSettleKind::Interrupt:
			return TEXT("Interrupt");
		case ESeikanSettleKind::MatchEnd:
			return TEXT("MatchEnd");
		}
		return TEXT("Unknown");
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

USeikanScoreComponent::USeikanScoreComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
	// The step reads this frame's telemetry and flight events, so it runs after the ship's own tick.
	if (AActor* Owner = GetOwner())
	{
		PrimaryComponentTick.AddPrerequisite(Owner, Owner->PrimaryActorTick);
	}
}

void USeikanScoreComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadTuning();

	ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	if (!Ship)
	{
		if (!bWarnedWrongOwner)
		{
			bWarnedWrongOwner = true;
			UE_LOG(LogSeikanScore, Warning,
				TEXT("ScoreComponent on '%s' is not an ASeikanShipPawn; it will not tick"),
				GetOwner() ? *GetOwner()->GetName() : TEXT("no owner"));
		}
		SetComponentTickEnabled(false);
		return;
	}

	Ship->OnContact.AddDynamic(this, &USeikanScoreComponent::HandleContact);
	Ship->OnDriftChanged.AddDynamic(this, &USeikanScoreComponent::HandleDriftChanged);
	Ship->OnReset.AddDynamic(this, &USeikanScoreComponent::HandleReset);

	// A HUD starts from its own defaults, a full energy bar among them. This first boundary hands it the real values;
	// it is not a reset of the score, so OnScoreReset stays quiet.
	FSeikanScoreNotice StartNotice;
	StartNotice.Type = FSeikanScoreNotice::EType::Reset;
	StartNotice.SnapshotAfter = MakeSnapshot();
	AddNotice(StartNotice);
}

void USeikanScoreComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner()))
	{
		Ship->OnContact.RemoveDynamic(this, &USeikanScoreComponent::HandleContact);
		Ship->OnDriftChanged.RemoveDynamic(this, &USeikanScoreComponent::HandleDriftChanged);
		Ship->OnReset.RemoveDynamic(this, &USeikanScoreComponent::HandleReset);
	}
	Super::EndPlay(EndPlayReason);
}

void USeikanScoreComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASeikanShipPawn* Ship = Cast<ASeikanShipPawn>(GetOwner());
	if (!Ship)
	{
		return;
	}

	FSeikanScoreSample Sample;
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
	if (const USeikanShipTuning* Numbers = Ship->GetShipNumbers())
	{
		Sample.ShipRadiusM = Numbers->CollisionRadiusM;
	}

	StepWithSample(Sample, DeltaTime);

	SeikanScoreDebug::DrawIfEnabled(*this);
}

FSeikanScoreSnapshot USeikanScoreComponent::GetSnapshot() const
{
	return MakeSnapshot();
}

void USeikanScoreComponent::NotifyDelivery()
{
	++PendingDeliveries;
}

void USeikanScoreComponent::SettleMatchEnd()
{
	if (bPublishing)
	{
		bDeferredMatchEnd = true;
		return;
	}

	const FSeikanScoreParams Params = GetParams();
	if (const TOptional<FScoreSettle> Settled = ScoreCombo::Settle(State, ESeikanSettleKind::MatchEnd, Params))
	{
		TArray<FScoreEvent> NoEvents;
		TArray<FScoreSettle> Settles;
		Settles.Add(*Settled);
		Publish(NoEvents, Settles);
	}
}

FSeikanScoreDrain USeikanScoreComponent::TakeNotices()
{
	FSeikanScoreDrain Drain;
	int32 Count = Notices.Num();
	bool bFoundBoundary = false;
	for (int32 Index = 0; Index < Notices.Num(); ++Index)
	{
		if (Notices[Index].Type != FSeikanScoreNotice::EType::Event)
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
void USeikanScoreComponent::EmitEventForDebug(ESeikanScoreEventKind Kind)
{
	const FSeikanScoreParams Params = GetParams();
	const FScoreEvent Event = ScoreCombo::EmitForDebug(State, Kind, bLastBurning, Params);
	TArray<FScoreEvent> Events;
	Events.Add(Event);
	TArray<FScoreSettle> NoSettles;
	Publish(Events, NoSettles);
}

void USeikanScoreComponent::SettleForDebug(ESeikanSettleKind Kind)
{
	const FSeikanScoreParams Params = GetParams();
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
void USeikanScoreComponent::StepForTest(const FSeikanScoreSample& Sample, float Dt)
{
	StepWithSample(Sample, Dt);
}

void USeikanScoreComponent::SetTuningForTest(USeikanScoreTuning* InTuning)
{
	Tuning = InTuning;
}

void USeikanScoreComponent::ReloadTuningForTest(const TSoftObjectPtr<USeikanScoreTuning>& Path)
{
	TuningAsset = Path;
	LoadTuning();
}

const TSoftObjectPtr<USeikanScoreTuning>& USeikanScoreComponent::GetTuningAssetForTest() const
{
	return TuningAsset;
}
#endif // WITH_DEV_AUTOMATION_TESTS

void USeikanScoreComponent::HandleContact(const FFlightContactEvent& Contact)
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
		const FSeikanScoreParams Params = GetParams();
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
	if (bPlanet || Other->ActorHasTag(SeikanScoreTags::NearMissTarget))
	{
		PendingLatchIds.AddUnique(Other->GetUniqueID());
	}
}

void USeikanScoreComponent::HandleDriftChanged(bool bInDrifting)
{
	bDrifting = bInDrifting;
}

void USeikanScoreComponent::HandleReset()
{
	if (bPublishing)
	{
		bDeferredReset = true;
		return;
	}

	DoReset();
}

void USeikanScoreComponent::LoadTuning()
{
	Tuning = TuningAsset.LoadSynchronous();
	if (!Tuning)
	{
		UE_LOG(LogSeikanScore, Error, TEXT("Score tuning asset '%s' did not load; using the C++ defaults"),
			*TuningAsset.ToString());
	}
}

FSeikanScoreParams USeikanScoreComponent::GetParams() const
{
	// Read every call, so an edit to the asset applies at the next step.
	return Tuning ? Tuning->Score : FSeikanScoreParams();
}

void USeikanScoreComponent::StepWithSample(const FSeikanScoreSample& Sample, float Dt)
{
	if (Dt <= 0.f)
	{
		// A zero or negative step consumes nothing: pending deliveries, hits and latches wait for a real step.
		return;
	}

	const FSeikanScoreParams Params = GetParams();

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
	Input.Deliveries = PendingDeliveries;
	PendingDeliveries = 0;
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

FSeikanScoreSnapshot USeikanScoreComponent::MakeSnapshot() const
{
	const FSeikanScoreParams Params = GetParams();

	FSeikanScoreSnapshot Snapshot;
	Snapshot.TotalScore = State.TotalScore;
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

void USeikanScoreComponent::ScanTargets()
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
		else if (Actor->ActorHasTag(SeikanScoreTags::NearMissTarget))
		{
			FSeikanScoreTarget& Target = Targets.AddDefaulted_GetRef();
			Target.Actor = Actor;
			Target.Primitive = FindLargestPrimitive(*Actor);
			LiveIds.Add(Actor->GetUniqueID());
		}
	}

	// A body that left the list never reaches the rules' rearm check again, so its latch would stay until a reset.
	// Only those go: a live body keeps its state, latched or free to score.
	State.LatchedBodyIds = State.LatchedBodyIds.Intersect(LiveIds);
}

void USeikanScoreComponent::BuildBodies(TArray<FScoreBody>& OutBodies) const
{
	for (const FSeikanScoreTarget& Target : Targets)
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

void USeikanScoreComponent::AddNotice(const FSeikanScoreNotice& Notice)
{
	Notices.Add(Notice);
	if (Notices.Num() > MaxQueuedNotices)
	{
		const int32 OldestDroppable = Notices.IndexOfByPredicate([](const FSeikanScoreNotice& Queued)
		{
			return Queued.Type != FSeikanScoreNotice::EType::Reset;
		});
		if (OldestDroppable != INDEX_NONE)
		{
			Notices.RemoveAt(OldestDroppable, EAllowShrinking::No);
		}
	}
}

void USeikanScoreComponent::Publish(const TArray<FScoreEvent>& Events, const TArray<FScoreSettle>& Settles)
{
	// The counters and the log cover everything the step produced, whatever the queue kept. They go first so a
	// settle's SnapshotAfter carries this step's counts too; nothing observes the state before the broadcasts.
	// One time stamp for every line this step logs.
	const double LogTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (const FScoreEvent& Event : Events)
	{
		++EventCount;
		UE_LOG(LogSeikanScore, Log, TEXT("Event %s at %.2f s: base %.0f, pool %.0f, mult %.2f, chain %d"),
			*Event.Label, LogTimeSeconds, Event.Base, Event.PoolAfter, Event.MultAfter, Event.Chain);
	}
	for (const FScoreSettle& Settle : Settles)
	{
		++SettleCount;
		if (Settle.Kind == ESeikanSettleKind::Interrupt)
		{
			++InterruptCount;
		}
		UE_LOG(LogSeikanScore, Log, TEXT("Settle %s at %.2f s: pool %.0f, mult %.2f, score %.0f, total %.0f"),
			ScoreSettleKindName(Settle.Kind), LogTimeSeconds, Settle.PoolBefore, Settle.MultBefore,
			Settle.Score, State.TotalScore);
	}

	// Every notice next: the events, then the settles, each settle carrying the snapshot after it.
	for (const FScoreEvent& Event : Events)
	{
		FSeikanScoreNotice Notice;
		Notice.Type = FSeikanScoreNotice::EType::Event;
		Notice.Event = Event;
		AddNotice(Notice);
	}
	for (const FScoreSettle& Settle : Settles)
	{
		FSeikanScoreNotice Notice;
		Notice.Type = FSeikanScoreNotice::EType::Settle;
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

void USeikanScoreComponent::RunDeferred()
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

void USeikanScoreComponent::DoReset()
{
	ScoreCombo::Reset(State);

	PendingDeliveries = 0;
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
	FSeikanScoreNotice ResetNotice;
	ResetNotice.Type = FSeikanScoreNotice::EType::Reset;
	ResetNotice.SnapshotAfter = MakeSnapshot();
	AddNotice(ResetNotice);

	OnScoreReset.Broadcast();
	UE_LOG(LogSeikanScore, Log, TEXT("Reset: score, combo, pending input and queued notices cleared"));
}
