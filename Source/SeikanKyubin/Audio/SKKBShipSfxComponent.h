#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FlightShipEvents.h"
#include "Audio/SKKBSfx.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Score/ScoreComboParams.h"
#include "World/WorldBoundaryMath.h"
#include "SKKBShipSfxComponent.generated.h"

class AShootingGate;
class ADeliverySite;
class ASeparatorFogArea;
class AWorldBoundaryActor;
enum class EDeliverySiteDismissal : uint8;
enum class EDeliverySitePurpose : uint8;
enum class EGateCrossing : int8;
struct FFlightControlParams;
struct FSKKBScoreSnapshot;

/** What one tick decides the ship's loops from. */
struct FSKKBShipLoopInput
{
	bool bInGameplayView = false;
	/** 0..1. */
	float Throttle = 0.f;
	/** Speed over the top speed, 0..1. */
	float SpeedShare = 0.f;
	bool bAfterburner = false;
	bool bDrifting = false;
	float DriftCharge = 0.f;
	/** The held drift button really slows the ship (IsBrakeLoopWanted), not just that it is held. */
	bool bHandbrake = false;
	bool bSliding = false;
	/** The combo window has less than the profile's ComboLowFraction left. */
	bool bComboLow = false;
	bool bRiding = false;
	/** The ship is within the profile's BoundaryWarningDistanceM of the world boundary, or beyond it. */
	bool bNearBoundary = false;
	/** The ship's cargo ring is absorbing its cargo. */
	bool bAbsorbing = false;
	bool bRising = false;
	bool bToSurface = false;
	/** The ship is inside a fog area. */
	bool bInFog = false;
};

/** What one tick decides the ship's state edges from. Unset energy means the ship has no score component. */
struct FSKKBShipStateInput
{
	bool bInGameplayView = false;
	TOptional<float> Energy01;
	/** Speed over the top speed, 0..1. */
	float SpeedShare = 0.f;
	ESKKBExpresswayRide Ride = ESKKBExpresswayRide::Free;
	ESKKBExpresswayFlow Flow = ESKKBExpresswayFlow::None;
	/** The ship's cargo ring holds its capacity. */
	bool bHoldFull = false;
};

USTRUCT()
struct FSKKBShipLoopVoices
{
	GENERATED_BODY()

	UPROPERTY(Transient) FSKKBSfxLoopVoice Engine;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Wind;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Afterburner;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Drift;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Charge;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Brake;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Slide;
	UPROPERTY(Transient) FSKKBSfxLoopVoice ComboLow;
	UPROPERTY(Transient) FSKKBSfxLoopVoice ExpresswayRide;
	UPROPERTY(Transient) FSKKBSfxLoopVoice BoundaryWarning;
	UPROPERTY(Transient) FSKKBSfxLoopVoice CargoAbsorb;
	UPROPERTY(Transient) FSKKBSfxLoopVoice PickupSpin;
	UPROPERTY(Transient) FSKKBSfxLoopVoice DeliverySpin;
	UPROPERTY(Transient) FSKKBSfxLoopVoice Fog;
};

/** The sources of one 3D loop slot, keyed by the scene component the sound attaches to. The map's UPROPERTY keeps every voice's audio component referenced. */
USTRUCT()
struct FSKKBWorldLoopSet
{
	GENERATED_BODY()

	UPROPERTY(Transient) TMap<TWeakObjectPtr<USceneComponent>, FSKKBSfxLoopVoice> Sources;

	/** Whether the set was announced on: true from its first source on to its last source off. */
	bool bOn = false;
};

USTRUCT()
struct FSKKBWorldLoops
{
	GENERATED_BODY()

	UPROPERTY(Transient) FSKKBWorldLoopSet ShootingGate;
	UPROPERTY(Transient) FSKKBWorldLoopSet ExpresswayGate;
	UPROPERTY(Transient) FSKKBWorldLoopSet PlanetRing;
	UPROPERTY(Transient) FSKKBWorldLoopSet Star;
	UPROPERTY(Transient) FSKKBWorldLoopSet Site;
};

/** Requests the ship's, contact and score sounds from the ship's and the score component's events, and runs the ship's loops. Only reads gameplay. */
UCLASS()
class SEIKANKYUBIN_API USKKBShipSfxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBShipSfxComponent();

	/** True while the held drift button really slows the ship: held, not in the drift mode, and over the button's speed for this throttle by more than 1 m/s. */
	static bool IsBrakeLoopWanted(bool bHandbrake, bool bDrifting, float SpeedMs, float Throttle, const FFlightControlParams& Control);

	/** True while the combo is open and its window has less than Fraction of its length left. */
	static bool IsComboLow(const FSKKBScoreSnapshot& Snapshot, float Fraction);

	/** Distance from Location to the boundary's surface, cm; negative beyond it. The ship's own radius is ignored. */
	static double DistanceToBoundaryCm(const WorldBoundaryMath::FBoundary& Boundary, const FVector& Location);

#if WITH_DEV_AUTOMATION_TESTS
	void StepStatesForTest(const FSKKBShipStateInput& Input) { StepStates(Input); }
	void StepLoopsForTest(const FSKKBShipLoopInput& Input) { StepLoops(Input); }
	void TickForTest() { TickComponent(0.f, LEVELTICK_All, nullptr); }
	bool IsSlidingAtForTest(double NowSeconds) const { return IsSlidingAt(NowSeconds); }
	const FSKKBShipLoopVoices& GetLoopVoicesForTest() const { return Voices; }
	void StepWorldLoopsForTest(bool bInGameplayView) { StepWorldLoops(bInGameplayView); }
	const FSKKBWorldLoops& GetWorldLoopsForTest() const { return WorldLoops; }
	void StepFogForTest(bool bInside) { StepFog(bInside); }
	bool IsInsideAnyFogForTest(const FVector& Location) { return IsInsideAnyFog(Location); }
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleAfterburnerChanged(bool bLit);

	UFUNCTION()
	void HandleDriftChanged(bool bDrifting);

	UFUNCTION()
	void HandleDriftBoost(int32 Level);

	UFUNCTION()
	void HandleReset();

	UFUNCTION()
	void HandleContact(const FFlightContactEvent& Contact);

	UFUNCTION()
	void HandleScoreEvent(ESKKBScoreEventKind Kind, float Base, double PoolAfter, float MultAfter, int32 Chain);

	UFUNCTION()
	void HandleScoreSettled(ESKKBSettleKind Kind, double Score);

	UFUNCTION()
	void HandleScoreReset();

	void HandleBoundaryImpact(const FVector& Point);
	void HandleGateCrossed(const AShootingGate& Gate, EGateCrossing Crossing);
	void HandleSiteEntered(const ADeliverySite& Site, EDeliverySitePurpose Purpose);
	void HandleSitePickupRefused(const ADeliverySite& Site);
	void HandleSiteDismissed(const ADeliverySite& Site, EDeliverySiteDismissal Kind);

	/** Binds a world actor that has a sound (gate, site, expressway, planet, star, fog area), also one that spawns after BeginPlay; any other actor is ignored. */
	void BindWorldActor(AActor* Actor);
	void UnbindWorldActors();
	static void AddWorldLoopSource(FSKKBWorldLoopSet& Set, USceneComponent* Source);

	/** Switches the 3D loop of every source in the set; announces the set once when its first source goes on or its last goes off. */
	void StepWorldLoopSet(const FSKKBSfxLoop& Slot, FName Id, FSKKBWorldLoopSet& Set, bool bInGameplayView, TFunctionRef<bool(const USceneComponent&)> IsWanted);
	void StepWorldLoops(bool bInGameplayView);
	static void StopWorldLoopSet(FName Id, FSKKBWorldLoopSet& Set);

	/** Stops every loop and world loop at once without reading the profile; EndPlay can run inside garbage collection. */
	void StopAllLoopsAtEndPlay();

	bool IsInsideAnyFog(const FVector& Location);

	/** Requests the fog enter and exit sounds on the edge; the first sample only records. */
	void StepFog(bool bInside);

	/** Requests SnapEnter for each gate whose field the ship has just entered; a gate's first sample only records. */
	void StepGateFields(const FVector& ShipLocation, bool bInGameplayView);
	bool IsShipNearBoundary(const FVector& ShipLocation);

	void ForgetMultiplier();

	/** Requests the one-shot of each state edge against the last input; the first input only records. Outside the gameplay view it records only. */
	void StepStates(const FSKKBShipStateInput& Input);

	float PreviousCharge = 0.f;
	bool bBoostReleased = false;

	void StepLoops(const FSKKBShipLoopInput& Input);
	void StopLoops() { StepLoops(FSKKBShipLoopInput()); }
	bool IsSlidingAt(double NowSeconds) const;

	UPROPERTY(Transient)
	FSKKBShipLoopVoices Voices;

	FSKKBViewGateCache ViewGate;
	double LastContinuingContactSeconds = -TNumericLimits<double>::Max();

	/** The input of the last StepStates; unset after a reset, so the next input only records. */
	TOptional<FSKKBShipStateInput> LastState;
	bool bTopSpeedHeld = false;

	/** The multiplier of the last score event; unset after a settle or a reset, so the first event of a combo makes no rise. */
	TOptional<float> LastMultAfter;
	bool bMultiplierMaxReached = false;

	TArray<TWeakObjectPtr<AShootingGate>> Gates;
	TArray<TWeakObjectPtr<ADeliverySite>> Sites;
	FDelegateHandle ActorSpawnedHandle;

	/** Whether the ship was inside each gate's snap field at the last tick; a gate without an entry has had no sample. */
	TMap<TWeakObjectPtr<const AShootingGate>, bool> GateFieldStates;

	UPROPERTY(Transient)
	FSKKBWorldLoops WorldLoops;

	TArray<TWeakObjectPtr<ASeparatorFogArea>> FogAreas;
	TOptional<bool> WasInFog;

	TWeakObjectPtr<AWorldBoundaryActor> BoundaryActor;
	double NextBoundarySearchSeconds = 0.0;
};
