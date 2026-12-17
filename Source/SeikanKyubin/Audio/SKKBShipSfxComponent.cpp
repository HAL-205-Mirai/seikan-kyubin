#include "Audio/SKKBShipSfxComponent.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"

#include "Audio/SKKBSfx.h"
#include "Cargo/CargoRing.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/World/DeliverySite.h"
#include "Delivery/World/ShootingGate.h"
#include "Delivery/World/ShootingGateMath.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Expressway/SKKBExpressway.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "FlightControlMath.h"
#include "FlightShipPawn.h"
#include "Score/SKKBScoreComponent.h"
#include "SeparatorFog/SeparatorFogAreaActor.h"
#include "Ship/DriftCharge/SKKBDriftCharge.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"
#include "World/WorldBoundaryActor.h"

namespace
{
constexpr float TopSpeedRearmMargin = 0.05f;
constexpr double BoundarySearchIntervalSeconds = 1.0;
constexpr double BrakeLoopSpeedMarginMs = 1.0;
}

USKKBShipSfxComponent::USKKBShipSfxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
	// The tick reads this frame's telemetry, so it runs after the ship's own tick.
	if (AActor* Owner = GetOwner())
	{
		PrimaryComponentTick.AddPrerequisite(Owner, Owner->PrimaryActorTick);
	}
}

void USKKBShipSfxComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnAfterburnerChanged.AddDynamic(this, &USKKBShipSfxComponent::HandleAfterburnerChanged);
		Ship->OnDriftChanged.AddDynamic(this, &USKKBShipSfxComponent::HandleDriftChanged);
		Ship->OnDriftBoost.AddDynamic(this, &USKKBShipSfxComponent::HandleDriftBoost);
		Ship->OnReset.AddDynamic(this, &USKKBShipSfxComponent::HandleReset);
		Ship->OnContact.AddDynamic(this, &USKKBShipSfxComponent::HandleContact);
	}
	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->OnBoundaryImpact.AddUObject(this, &USKKBShipSfxComponent::HandleBoundaryImpact);
	}
	if (USKKBScoreComponent* Score = GetOwner() ? GetOwner()->FindComponentByClass<USKKBScoreComponent>() : nullptr)
	{
		Score->OnScoreEvent.AddDynamic(this, &USKKBShipSfxComponent::HandleScoreEvent);
		Score->OnScoreSettled.AddDynamic(this, &USKKBShipSfxComponent::HandleScoreSettled);
		Score->OnScoreReset.AddDynamic(this, &USKKBShipSfxComponent::HandleScoreReset);
	}
	if (UWorld* World = GetWorld())
	{
		for (AShootingGate* Gate : TActorRange<AShootingGate>(World))
		{
			BindWorldActor(Gate);
		}
		for (ADeliverySite* Site : TActorRange<ADeliverySite>(World))
		{
			BindWorldActor(Site);
		}
		for (ASKKBExpressway* Expressway : TActorRange<ASKKBExpressway>(World))
		{
			BindWorldActor(Expressway);
		}
		for (APlanet* Planet : TActorRange<APlanet>(World))
		{
			BindWorldActor(Planet);
		}
		for (AStar* Star : TActorRange<AStar>(World))
		{
			BindWorldActor(Star);
		}
		for (ASeparatorFogArea* Fog : TActorRange<ASeparatorFogArea>(World))
		{
			BindWorldActor(Fog);
		}
		ActorSpawnedHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &USKKBShipSfxComponent::BindWorldActor));
	}
}

void USKKBShipSfxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopAllLoopsAtEndPlay();
	if (AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		Ship->OnAfterburnerChanged.RemoveDynamic(this, &USKKBShipSfxComponent::HandleAfterburnerChanged);
		Ship->OnDriftChanged.RemoveDynamic(this, &USKKBShipSfxComponent::HandleDriftChanged);
		Ship->OnDriftBoost.RemoveDynamic(this, &USKKBShipSfxComponent::HandleDriftBoost);
		Ship->OnReset.RemoveDynamic(this, &USKKBShipSfxComponent::HandleReset);
		Ship->OnContact.RemoveDynamic(this, &USKKBShipSfxComponent::HandleContact);
	}
	if (ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner()))
	{
		Ship->OnBoundaryImpact.RemoveAll(this);
	}
	if (USKKBScoreComponent* Score = GetOwner() ? GetOwner()->FindComponentByClass<USKKBScoreComponent>() : nullptr)
	{
		Score->OnScoreEvent.RemoveDynamic(this, &USKKBShipSfxComponent::HandleScoreEvent);
		Score->OnScoreSettled.RemoveDynamic(this, &USKKBShipSfxComponent::HandleScoreSettled);
		Score->OnScoreReset.RemoveDynamic(this, &USKKBShipSfxComponent::HandleScoreReset);
	}
	UnbindWorldActors();

	Super::EndPlay(EndPlayReason);
}

void USKKBShipSfxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	FSKKBShipLoopInput Input;
	FSKKBShipStateInput State;
	Input.bInGameplayView = State.bInGameplayView = SKKBSfx::IsInGameplayView(this, ViewGate);
	if (const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwner()))
	{
		if (const auto* Motion = Ship->FindComponentByClass<UCargoHandoverMotionComponent>())
		{
			Input.bRising = Motion->IsCargoRising();
			Input.bToSurface = Motion->HasCargoFlyingToSurface();
		}
		const FFlightTelemetry Telemetry = Ship->GetTelemetry();
		FFlightControlParams Control;
		Ship->GetEffectiveControlParams(Control);
		const double TopSpeedMs = FlightControlMath::SpeedLimit(true, Control);

		Input.Throttle = Telemetry.Throttle;
		Input.SpeedShare = State.SpeedShare = TopSpeedMs > 0.0 ? FMath::Clamp(static_cast<float>(Telemetry.SpeedMs / TopSpeedMs), 0.f, 1.f) : 0.f;
		Input.bAfterburner = Telemetry.bAfterburner;
		Input.bDrifting = Telemetry.bDrifting;
		Input.DriftCharge = Telemetry.DriftCharge;
		Input.bHandbrake = IsBrakeLoopWanted(Telemetry.bHandbrake, Telemetry.bDrifting, Telemetry.SpeedMs, Telemetry.Throttle, Control);
	}
	Input.bSliding = GetWorld() && IsSlidingAt(GetWorld()->GetTimeSeconds());
	if (const USKKBScoreComponent* Score = GetOwner() ? GetOwner()->FindComponentByClass<USKKBScoreComponent>() : nullptr)
	{
		const FSKKBScoreSnapshot Snapshot = Score->GetSnapshot();
		State.Energy01 = Snapshot.Energy01;
		Input.bComboLow = IsComboLow(Snapshot, USKKBSfxProfile::Get().Score.ComboLowFraction);
	}
	if (const USKKBExpresswayRiderComponent* Rider = GetOwner() ? GetOwner()->FindComponentByClass<USKKBExpresswayRiderComponent>() : nullptr)
	{
		State.Ride = Rider->GetRide();
		State.Flow = Rider->GetFlow();
		Input.bRiding = State.Ride == ESKKBExpresswayRide::Riding;
	}
	if (const ASKKBShipPawn* ShipPawn = Cast<ASKKBShipPawn>(GetOwner()))
	{
		if (const ACargoRing* Ring = ShipPawn->GetCargoRing())
		{
			Input.bAbsorbing = Ring->IsAbsorbing();
			State.bHoldFull = Ring->IsFull();
		}
	}
	if (const AActor* Owner = GetOwner())
	{
		Input.bNearBoundary = IsShipNearBoundary(Owner->GetActorLocation());
		Input.bInFog = IsInsideAnyFog(Owner->GetActorLocation());
		StepFog(Input.bInFog);
		StepGateFields(Owner->GetActorLocation(), Input.bInGameplayView);
	}
	StepLoops(Input);
	StepStates(State);
	StepWorldLoops(Input.bInGameplayView);
}

void USKKBShipSfxComponent::StepLoops(const FSKKBShipLoopInput& Input)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const bool bView = Input.bInGameplayView;
	SKKB_SFX_LOOP(this, Profile, Ship, EngineLoop, Voices.Engine, bView, Input.Throttle);
	SKKB_SFX_LOOP(this, Profile, Ship, WindLoop, Voices.Wind, bView, Input.SpeedShare);
	SKKB_SFX_LOOP(this, Profile, Ship, AfterburnerLoop, Voices.Afterburner, bView && Input.bAfterburner, 1.f);
	SKKB_SFX_LOOP(this, Profile, Ship, DriftLoop, Voices.Drift, bView && Input.bDrifting, 1.f);
	const float Charge = Input.bDrifting && !bBoostReleased ? Input.DriftCharge : 0.f;
	if (bView && !bBoostReleased)
	{
		if (Charge > 0.f && PreviousCharge <= 0.f)
		{
			SKKB_SFX_PLAY(this, Profile, Ship, DriftChargeStart);
		}
		if (Charge <= 0.f && PreviousCharge > 0.f)
		{
			SKKB_SFX_PLAY(this, Profile, Ship, DriftChargeEnd);
		}
		const int32 Level = SKKBDriftCharge::LevelOf(Charge);
		if (Level > SKKBDriftCharge::LevelOf(PreviousCharge))
		{
			if (Level == SKKBDriftCharge::HighestLevel && Profile.Ship.DriftChargeMax.Sound && !Profile.Ship.DriftChargeMax.Sound->IsLooping())
			{
				SKKB_SFX_PLAY(this, Profile, Ship, DriftChargeMax);
			}
			else
			{
				SKKB_SFX_PLAY_PITCH(this, Profile, Ship, DriftChargeLevelUp, Profile.Ship.BoostPitch(Level));
			}
		}
	}
	PreviousCharge = Charge;
	bBoostReleased = false;
	SKKB_SFX_LOOP(this, Profile, Ship, DriftChargeLoop, Voices.Charge, bView && Charge > 0.f, Charge);
	SKKB_SFX_LOOP(this, Profile, Ship, BrakeLoop, Voices.Brake, bView && Input.bHandbrake, 1.f);
	SKKB_SFX_LOOP(this, Profile, Contact, SlideLoop, Voices.Slide, bView && Input.bSliding, 1.f);
	SKKB_SFX_LOOP(this, Profile, Score, ComboLowLoop, Voices.ComboLow, bView && Input.bComboLow, 1.f);
	SKKB_SFX_LOOP(this, Profile, Expressway, RideLoop, Voices.ExpresswayRide, bView && Input.bRiding, 1.f);
	SKKB_SFX_LOOP(this, Profile, Contact, BoundaryWarningLoop, Voices.BoundaryWarning, bView && Input.bNearBoundary, 1.f);
	SKKB_SFX_LOOP(this, Profile, Cargo, AbsorbLoop, Voices.CargoAbsorb, bView && Input.bAbsorbing && !Input.bRising, 1.f);
	SKKB_SFX_LOOP(this, Profile, Handover, PickupSpinLoop, Voices.PickupSpin, bView && Input.bRising, 1.f);
	SKKB_SFX_LOOP(this, Profile, Handover, DeliverySpinLoop, Voices.DeliverySpin, bView && Input.bToSurface, 1.f);
	SKKB_SFX_LOOP(this, Profile, Environment, FogLoop, Voices.Fog, bView && Input.bInFog, 1.f);
}

bool USKKBShipSfxComponent::IsBrakeLoopWanted(bool bHandbrake, bool bDrifting, float SpeedMs, float Throttle, const FFlightControlParams& Control)
{
	return bHandbrake && !bDrifting && SpeedMs > FlightControlMath::DriftSpeedMs(Throttle, Control) + BrakeLoopSpeedMarginMs;
}

bool USKKBShipSfxComponent::IsComboLow(const FSKKBScoreSnapshot& Snapshot, float Fraction)
{
	return Snapshot.bComboActive && Snapshot.ComboWindowSeconds > 0.f && Snapshot.ComboTimeLeft < Snapshot.ComboWindowSeconds * Fraction;
}

void USKKBShipSfxComponent::StepStates(const FSKKBShipStateInput& Input)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const bool bFirstInput = !LastState.IsSet();
	const FSKKBShipStateInput Last = LastState.Get(Input);
	LastState = Input;
	const bool bAudible = Input.bInGameplayView;

	if (bAudible && Input.Energy01.IsSet() && Last.Energy01.IsSet())
	{
		const auto IsEmpty = [](float Energy01) { return Energy01 <= KINDA_SMALL_NUMBER; };
		const auto IsFull = [](float Energy01) { return Energy01 >= 1.f - KINDA_SMALL_NUMBER; };
		if (!IsEmpty(*Last.Energy01) && IsEmpty(*Input.Energy01))
		{
			SKKB_SFX_PLAY(this, Profile, Ship, EnergyEmpty);
		}
		if (!IsFull(*Last.Energy01) && IsFull(*Input.Energy01))
		{
			SKKB_SFX_PLAY(this, Profile, Ship, EnergyFull);
		}
	}

	if (bTopSpeedHeld)
	{
		bTopSpeedHeld = Input.SpeedShare >= Profile.Ship.TopSpeedFraction - TopSpeedRearmMargin;
	}
	else if (Input.SpeedShare >= Profile.Ship.TopSpeedFraction)
	{
		bTopSpeedHeld = true;
		if (bAudible && !bFirstInput)
		{
			SKKB_SFX_PLAY(this, Profile, Ship, TopSpeed);
		}
	}

	if (!bAudible)
	{
		return;
	}
	if (Last.Ride == ESKKBExpresswayRide::Free && Input.Ride == ESKKBExpresswayRide::Captured)
	{
		SKKB_SFX_PLAY(this, Profile, Expressway, Captured);
	}
	if (Last.Ride != ESKKBExpresswayRide::Riding && Input.Ride == ESKKBExpresswayRide::Riding)
	{
		SKKB_SFX_PLAY(this, Profile, Expressway, Enter);
	}
	if (Last.Flow != ESKKBExpresswayFlow::GateFade && Input.Flow == ESKKBExpresswayFlow::GateFade)
	{
		SKKB_SFX_PLAY(this, Profile, Expressway, ExitGate);
	}
	if (Last.Flow != ESKKBExpresswayFlow::SideFade && Input.Flow == ESKKBExpresswayFlow::SideFade)
	{
		SKKB_SFX_PLAY(this, Profile, Expressway, ExitSide);
	}
	if (!Last.bHoldFull && Input.bHoldFull)
	{
		SKKB_SFX_PLAY(this, Profile, Cargo, HoldFull);
	}
}

double USKKBShipSfxComponent::DistanceToBoundaryCm(const WorldBoundaryMath::FBoundary& Boundary, const FVector& Location)
{
	const FVector Offset = Location - Boundary.Centre;
	if (Boundary.Shape == EWorldBoundaryShape::Box)
	{
		const FVector Local = Boundary.Rotation.UnrotateVector(Offset);
		return Boundary.Extent - FMath::Max3(FMath::Abs(Local.X), FMath::Abs(Local.Y), FMath::Abs(Local.Z));
	}
	return Boundary.Extent - WorldBoundaryMath::ToSphereSpace(Boundary, Offset).Size();
}

bool USKKBShipSfxComponent::IsShipNearBoundary(const FVector& ShipLocation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (!BoundaryActor.IsValid() && World->GetTimeSeconds() >= NextBoundarySearchSeconds)
	{
		const TCHAR* IgnoredError = nullptr;
		BoundaryActor = AWorldBoundaryActor::FindSingle(*World, IgnoredError);
		NextBoundarySearchSeconds = World->GetTimeSeconds() + BoundarySearchIntervalSeconds;
	}
	const AWorldBoundaryActor* Boundary = BoundaryActor.Get();
	const double WarningDistanceCm = USKKBSfxProfile::Get().Contact.BoundaryWarningDistanceM * 100.0;
	return Boundary && DistanceToBoundaryCm(Boundary->GetBoundary(), ShipLocation) <= WarningDistanceCm;
}

void USKKBShipSfxComponent::StepGateFields(const FVector& ShipLocation, bool bInGameplayView)
{
	Gates.RemoveAll([](const TWeakObjectPtr<AShootingGate>& Gate) { return !Gate.IsValid(); });
	for (auto It = GateFieldStates.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (const TWeakObjectPtr<AShootingGate>& GatePointer : Gates)
	{
		const AShootingGate* Gate = GatePointer.Get();
		const UShootingGateTuning* Tuning = Gate ? Gate->Tuning.Get() : nullptr;
		if (!Tuning)
		{
			continue;
		}
		const ShootingGateMath::FSnap Snap{ Gate->GetActorLocation(), Gate->GetActorForwardVector(), Tuning->OpeningRadiusCm, Tuning->FieldRadiusCm };
		const bool bInField = ShootingGateMath::FieldDepth(ShipLocation, Snap) > 0.0;
		const bool* WasInField = GateFieldStates.Find(Gate);
		const bool bEntered = WasInField && !*WasInField && bInField;
		GateFieldStates.Add(Gate, bInField);
		if (bEntered && bInGameplayView)
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), GateShot, SnapEnter);
		}
	}
}

void USKKBShipSfxComponent::AddWorldLoopSource(FSKKBWorldLoopSet& Set, USceneComponent* Source)
{
	if (Source)
	{
		Set.Sources.FindOrAdd(Source);
	}
}

void USKKBShipSfxComponent::BindWorldActor(AActor* Actor)
{
	if (AShootingGate* Gate = Cast<AShootingGate>(Actor))
	{
		if (!Gates.Contains(TWeakObjectPtr<AShootingGate>(Gate)))
		{
			Gates.Add(Gate);
			Gate->OnShipCrossed.AddUObject(this, &USKKBShipSfxComponent::HandleGateCrossed);
			AddWorldLoopSource(WorldLoops.ShootingGate, Gate->GetRootComponent());
		}
	}
	else if (ADeliverySite* Site = Cast<ADeliverySite>(Actor))
	{
		Sites.RemoveAll([](const TWeakObjectPtr<ADeliverySite>& Bound) { return !Bound.IsValid(); });
		if (!Sites.Contains(TWeakObjectPtr<ADeliverySite>(Site)))
		{
			Sites.Add(Site);
			Site->OnShipEntered.AddUObject(this, &USKKBShipSfxComponent::HandleSiteEntered);
			Site->OnPickupRefused.AddUObject(this, &USKKBShipSfxComponent::HandleSitePickupRefused);
			Site->OnDismissed.AddUObject(this, &USKKBShipSfxComponent::HandleSiteDismissed);
			AddWorldLoopSource(WorldLoops.Site, Site->GetRootComponent());
		}
	}
	else if (const ASKKBExpressway* Expressway = Cast<ASKKBExpressway>(Actor))
	{
		AddWorldLoopSource(WorldLoops.ExpresswayGate, Expressway->GetWarpGate(0));
		AddWorldLoopSource(WorldLoops.ExpresswayGate, Expressway->GetWarpGate(1));
	}
	else if (const APlanet* Planet = Cast<APlanet>(Actor))
	{
		AddWorldLoopSource(WorldLoops.PlanetRing, Planet->GetRootComponent());
	}
	else if (const AStar* Star = Cast<AStar>(Actor))
	{
		AddWorldLoopSource(WorldLoops.Star, Star->GetRootComponent());
	}
	else if (ASeparatorFogArea* Fog = Cast<ASeparatorFogArea>(Actor))
	{
		FogAreas.AddUnique(Fog);
	}
}

// ponytail: one audio component per source, so many planets mean many virtual voices; add concurrency settings to the profile if the voice count becomes a problem.
void USKKBShipSfxComponent::StepWorldLoopSet(const FSKKBSfxLoop& Slot, FName Id, FSKKBWorldLoopSet& Set, bool bInGameplayView, TFunctionRef<bool(const USceneComponent&)> IsWanted)
{
	int32 OnCount = 0;
	for (auto It = Set.Sources.CreateIterator(); It; ++It)
	{
		USceneComponent* Source = It.Key().Get();
		const bool bWanted = Source && bInGameplayView && IsWanted(*Source);
		SKKBSfx::SetLoopAttached(this, Slot, Id, It.Value(), Source, bWanted);
		if (!Source)
		{
			It.RemoveCurrent();
		}
		else if (bWanted)
		{
			++OnCount;
		}
	}
	if ((OnCount > 0) != Set.bOn)
	{
		Set.bOn = OnCount > 0;
		SKKBSfx::AnnounceLoopSet(Slot, Id, Set.bOn, OnCount);
	}
}

void USKKBShipSfxComponent::StepWorldLoops(bool bInGameplayView)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const auto Always = [](const USceneComponent&) { return true; };
	const auto HasRing = [](const USceneComponent& Source)
	{
		const APlanet* Planet = Cast<APlanet>(Source.GetOwner());
		return Planet && Planet->GetRing();
	};
	StepWorldLoopSet(Profile.GateShot.GateHumLoop, SKKB_SFX_ID(GateShot, GateHumLoop), WorldLoops.ShootingGate, bInGameplayView, Always);
	StepWorldLoopSet(Profile.Expressway.GateHumLoop, SKKB_SFX_ID(Expressway, GateHumLoop), WorldLoops.ExpresswayGate, bInGameplayView, Always);
	StepWorldLoopSet(Profile.Environment.PlanetRingLoop, SKKB_SFX_ID(Environment, PlanetRingLoop), WorldLoops.PlanetRing, bInGameplayView, HasRing);
	StepWorldLoopSet(Profile.Environment.StarLoop, SKKB_SFX_ID(Environment, StarLoop), WorldLoops.Star, bInGameplayView, Always);
	StepWorldLoopSet(Profile.Environment.SiteLoop, SKKB_SFX_ID(Environment, SiteLoop), WorldLoops.Site, bInGameplayView, Always);
}

void USKKBShipSfxComponent::StopWorldLoopSet(FName Id, FSKKBWorldLoopSet& Set)
{
	for (TPair<TWeakObjectPtr<USceneComponent>, FSKKBSfxLoopVoice>& Source : Set.Sources)
	{
		SKKBSfx::StopLoopAttached(Source.Value);
	}
	Set.Sources.Reset();
	if (Set.bOn)
	{
		Set.bOn = false;
		SKKBSfx::AnnounceLoopSet(FSKKBSfxLoop(), Id, false, 0);
	}
}

void USKKBShipSfxComponent::StopAllLoopsAtEndPlay()
{
	SKKBSfx::StopLoop(SKKB_SFX_ID(Ship, EngineLoop), Voices.Engine);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Ship, WindLoop), Voices.Wind);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Ship, AfterburnerLoop), Voices.Afterburner);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Ship, DriftLoop), Voices.Drift);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Ship, DriftChargeLoop), Voices.Charge);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Ship, BrakeLoop), Voices.Brake);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Contact, SlideLoop), Voices.Slide);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Score, ComboLowLoop), Voices.ComboLow);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Expressway, RideLoop), Voices.ExpresswayRide);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Contact, BoundaryWarningLoop), Voices.BoundaryWarning);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Cargo, AbsorbLoop), Voices.CargoAbsorb);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Handover, PickupSpinLoop), Voices.PickupSpin);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Handover, DeliverySpinLoop), Voices.DeliverySpin);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Environment, FogLoop), Voices.Fog);
	StopWorldLoopSet(SKKB_SFX_ID(GateShot, GateHumLoop), WorldLoops.ShootingGate);
	StopWorldLoopSet(SKKB_SFX_ID(Expressway, GateHumLoop), WorldLoops.ExpresswayGate);
	StopWorldLoopSet(SKKB_SFX_ID(Environment, PlanetRingLoop), WorldLoops.PlanetRing);
	StopWorldLoopSet(SKKB_SFX_ID(Environment, StarLoop), WorldLoops.Star);
	StopWorldLoopSet(SKKB_SFX_ID(Environment, SiteLoop), WorldLoops.Site);
}

bool USKKBShipSfxComponent::IsInsideAnyFog(const FVector& Location)
{
	FogAreas.RemoveAll([](const TWeakObjectPtr<ASeparatorFogArea>& Area) { return !Area.IsValid(); });
	return FogAreas.ContainsByPredicate([&Location](const TWeakObjectPtr<ASeparatorFogArea>& Area) { return Area->Contains(Location); });
}

void USKKBShipSfxComponent::StepFog(bool bInside)
{
	const TOptional<bool> Last = WasInFog;
	WasInFog = bInside;
	if (!Last.IsSet() || *Last == bInside)
	{
		return;
	}
	if (bInside)
	{
		SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Environment, FogEnter);
	}
	else
	{
		SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Environment, FogExit);
	}
}

void USKKBShipSfxComponent::UnbindWorldActors()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	for (const TWeakObjectPtr<AShootingGate>& Gate : Gates)
	{
		if (Gate.IsValid())
		{
			Gate->OnShipCrossed.RemoveAll(this);
		}
	}
	for (const TWeakObjectPtr<ADeliverySite>& Site : Sites)
	{
		if (Site.IsValid())
		{
			Site->OnShipEntered.RemoveAll(this);
			Site->OnPickupRefused.RemoveAll(this);
			Site->OnDismissed.RemoveAll(this);
		}
	}
	Gates.Reset();
	Sites.Reset();
	FogAreas.Reset();
	WorldLoops = FSKKBWorldLoops();
}

void USKKBShipSfxComponent::HandleSiteDismissed(const ADeliverySite& Site, EDeliverySiteDismissal Kind)
{
	SKKB_SFX_PLAY_AT(this, USKKBSfxProfile::Get(), Environment, SiteDismissed, TOptional<FVector>(Site.GetActorLocation()));
	if (FSKKBSfxLoopVoice* Voice = WorldLoops.Site.Sources.Find(Site.GetRootComponent()))
	{
		SKKBSfx::SetLoopAttached(this, USKKBSfxProfile::Get().Environment.SiteLoop, SKKB_SFX_ID(Environment, SiteLoop), *Voice, nullptr, false);
		WorldLoops.Site.Sources.Remove(Site.GetRootComponent());
	}
}

void USKKBShipSfxComponent::HandleBoundaryImpact(const FVector& Point)
{
	SKKB_SFX_PLAY_AT(this, USKKBSfxProfile::Get(), Contact, BoundaryImpact, TOptional<FVector>(Point));
}

void USKKBShipSfxComponent::HandleGateCrossed(const AShootingGate& Gate, EGateCrossing Crossing)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const TOptional<FVector> At(Gate.GetActorLocation());
	SKKB_SFX_PLAY_AT(this, Profile, GateShot, GatePass, At);
	if (Crossing == EGateCrossing::AlongAxis)
	{
		SKKB_SFX_PLAY_AT(this, Profile, GateShot, GateFlash, At);
	}
}

void USKKBShipSfxComponent::HandleSiteEntered(const ADeliverySite& Site, EDeliverySitePurpose Purpose)
{
	SKKB_SFX_PLAY_AT(this, USKKBSfxProfile::Get(), Cargo, SiteEnter, TOptional<FVector>(Site.GetActorLocation()));
}

void USKKBShipSfxComponent::HandleSitePickupRefused(const ADeliverySite& Site)
{
	SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Cargo, HoldFull);
}

bool USKKBShipSfxComponent::IsSlidingAt(double NowSeconds) const
{
	return NowSeconds - LastContinuingContactSeconds <= USKKBSfxProfile::Get().Contact.SlideReleaseSeconds;
}

void USKKBShipSfxComponent::HandleAfterburnerChanged(bool bLit)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	if (bLit)
	{
		SKKB_SFX_PLAY(this, Profile, Ship, AfterburnerOn);
	}
	else
	{
		SKKB_SFX_PLAY(this, Profile, Ship, AfterburnerOff);
	}
}

void USKKBShipSfxComponent::HandleDriftChanged(bool bDrifting)
{
	if (bDrifting)
	{
		SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Ship, DriftStart);
	}
}

void USKKBShipSfxComponent::HandleDriftBoost(int32 Level)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	bBoostReleased = true;
	SKKB_SFX_PLAY_PITCH(this, Profile, Ship, DriftBoost, Profile.Ship.BoostPitch(Level));
}

void USKKBShipSfxComponent::HandleReset()
{
	ForgetMultiplier();
	LastState.Reset();
	GateFieldStates.Reset();
	WasInFog.Reset();
	bTopSpeedHeld = false;
	LastContinuingContactSeconds = -TNumericLimits<double>::Max();
	StopLoops();
	SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Ship, Reset);
}

void USKKBShipSfxComponent::HandleContact(const FFlightContactEvent& Contact)
{
	if (!Contact.bNewImpact)
	{
		if (const UWorld* World = GetWorld())
		{
			LastContinuingContactSeconds = World->GetTimeSeconds();
		}
		return;
	}
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const TOptional<FVector> At(Contact.ImpactPoint);
	const AActor* Other = Contact.OtherActor;
	if (Other && (Other->IsA<APlanet>() || Other->IsA<AStar>()))
	{
		SKKB_SFX_PLAY_AT(this, Profile, Contact, PlanetImpact, At);
	}
	if (Contact.ImpactSpeedMs >= Profile.Contact.HeavyImpactSpeedMs)
	{
		SKKB_SFX_PLAY_AT(this, Profile, Contact, ImpactHeavy, At);
	}
	else
	{
		SKKB_SFX_PLAY_AT(this, Profile, Contact, ImpactLight, At);
	}
}

void USKKBShipSfxComponent::HandleScoreEvent(ESKKBScoreEventKind Kind, float Base, double PoolAfter, float MultAfter, int32 Chain)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	switch (Kind)
	{
	case ESKKBScoreEventKind::NearMiss:
		SKKB_SFX_PLAY(this, Profile, Score, NearMiss);
		break;
	case ESKKBScoreEventKind::SharpTurn:
		SKKB_SFX_PLAY(this, Profile, Ship, SharpTurn);
		break;
	case ESKKBScoreEventKind::Drift:
		SKKB_SFX_PLAY(this, Profile, Score, DriftTick);
		break;
	case ESKKBScoreEventKind::Delivery:
		SKKB_SFX_PLAY(this, Profile, Score, Delivery);
		break;
	}
	SKKB_SFX_PLAY_PITCH(this, Profile, Score, Tick, FMath::Clamp(1.f + Profile.Score.TickPitchPerChain * Chain, 0.5f, 2.f));

	const bool bRising = LastMultAfter.IsSet() && MultAfter > LastMultAfter.GetValue();
	LastMultAfter = MultAfter;
	if (!bRising)
	{
		return;
	}
	SKKB_SFX_PLAY(this, Profile, Score, MultiplierUp);

	const USKKBScoreComponent* ScoreComponent = GetOwner() ? GetOwner()->FindComponentByClass<USKKBScoreComponent>() : nullptr;
	if (ScoreComponent && !bMultiplierMaxReached && MultAfter >= ScoreComponent->GetSnapshot().MultMax)
	{
		bMultiplierMaxReached = true;
		SKKB_SFX_PLAY(this, Profile, Score, MultiplierMax);
	}
}

void USKKBShipSfxComponent::HandleScoreSettled(ESKKBSettleKind Kind, double Score)
{
	ForgetMultiplier();
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	switch (Kind)
	{
	case ESKKBSettleKind::Auto:
		SKKB_SFX_PLAY(this, Profile, Score, Payout);
		break;
	case ESKKBSettleKind::Interrupt:
		SKKB_SFX_PLAY(this, Profile, Score, Interrupted);
		break;
	case ESKKBSettleKind::MatchEnd:
		SKKB_SFX_PLAY(this, Profile, Score, MatchEnd);
		break;
	}
}

void USKKBShipSfxComponent::HandleScoreReset()
{
	ForgetMultiplier();
	LastState.Reset();
}

void USKKBShipSfxComponent::ForgetMultiplier()
{
	LastMultAfter.Reset();
	bMultiplierMaxReached = false;
}
