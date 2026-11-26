#pragma once

#include "CoreMinimal.h"
#include "Chaos/PhysicsObject.h"
#include "Chaos/SimCallbackInput.h"
#include "Chaos/SimCallbackObject.h"
#include "HAL/CriticalSection.h"
#include "World/PlanetContactMath.h"
#include "World/WorldBoundaryMath.h"
#include <atomic>

// The dev tools: the three skkb.PlanetContact.* variables, the trace and the alignment log. Built in every non-shipping
// build, and wherever the automation tests are.
#ifndef SKKB_PLANET_CONTACT_DEV_TOOLS
#define SKKB_PLANET_CONTACT_DEV_TOOLS (!UE_BUILD_SHIPPING || WITH_DEV_AUTOMATION_TESTS)
#endif

namespace SKKBShipContact
{
// A body at SampleTime. VelocityCmS is the sweep velocity (displacement over the physics delta), which extrapolates the
// body to each step and measures the approach. CarryVelocityCmS (displacement over the game delta) is what the ship keeps
// of the body's motion; unset, it is VelocityCmS. They differ on a frame the engine's physics delta clamp shortened.
struct FBodySample { uint32 Token = 0; FVector Centre, VelocityCmS; double RadiusCm = 0; TOptional<FVector> CarryVelocityCmS; };
struct FSnapshot { double SampleTime = 0; TArray<FBodySample> Bodies; }; // SampleTime on the sim clock
struct FShipSphere { FVector Offset = FVector::ZeroVector; double RadiusCm = 0; };
struct FParticle { FVector X, P, V, W, CentreOfMass; FQuat R, Q; }; // the post-solve values read
using FBodyResolveTrace = PlanetContactMath::FResolveTrace;
struct FStepResult
{
	bool bWrote = false;
	TArray<PlanetContactMath::FContact> Contacts;
	// The boundary stage changed the centre or velocity. ConstrainBody can cause round-off alone when W != 0.
	bool bBoundaryModified = false;
	bool bBoundaryContact = false; // boundary ripple contact, only after Sample re-arms
	FVector BoundaryPoint = FVector::ZeroVector;
	TArray<FBodyResolveTrace> Resolves; // per body, before and after that body's own resolve
	FVector AngularVelocity = FVector::ZeroVector; // read once; never written
};
// The whole post-solve for one step: extrapolate bodies from Snapshot.SampleTime to [StepStart, StepStart + DtS],
// run PlanetContactMath::SolveStep, then the existing boundary stage (ConstrainBody + Contact.Sample) when set.
// Writes Particle.P/V; never W.
FStepResult SolveStep(const PlanetContactMath::FParams& Params, const FSnapshot& Snapshot, const FShipSphere& Sphere,
	const TOptional<WorldBoundaryMath::FBoundary>& Boundary, double StepStart, double DtS, FParticle& Particle,
	TMap<uint32, PlanetContactMath::FBodyMemory>& Memories, WorldBoundaryMath::FContactState& BoundaryContact);

// A boundary contact for the ripple: where the ship touched, and when (sim time).
struct FBoundaryContact
{
	FVector Point = FVector::ZeroVector;
	double SimTime = 0.0;
};

// One physics step kept by skkb.PlanetContact.Trace: when it started on the sim clock, how old the body sample was then
// (StepStart - SampleTime), and what the step did.
struct FStepTrace
{
	double StepStart = 0.0;
	double SampleAge = 0.0;
	FStepResult Result;
};

// Each output queue holds at most this many contacts. A full boundary queue drops its oldest. A full planet queue
// drops, in this order: a record the game side would drop anyway (a stale generation), the oldest continuing touch, and
// only when every record is a current new impact, the oldest of them for an incoming new impact, or the incoming record
// itself when it is a continuing touch. A continuing touch is queued on every physics step, so a long game frame
// overflows the queue; the new impact that started the touch must survive that.
inline constexpr int32 MaxQueuedContacts = 32;
// skkb.PlanetContact.Trace keeps this many of the latest steps.
inline constexpr int32 MaxTraceSteps = 512;

// The skkb.PlanetContact.* console variables. In a shipping build they are not registered and read their defaults.
bool IsBodyStageEnabled(); // Enable, default 1: 0 skips the body stage
bool IsTraceEnabled();	   // Trace, default 0: 1 keeps the last MaxTraceSteps steps on the physics side
bool IsAlignmentLogEnabled(); // LogAlignment, default 0: 1 logs the sampling error once per second

// What skkb.PlanetContact.LogAlignment logs: over one window, the worst error of the previous sample extrapolated to the
// new sample's time against the new sample, for one body, and that body's speed.
struct FAlignmentReport
{
	double WorstErrorCm = 0.0;
	double WorstSpeedCmS = 0.0; // the extrapolated body's speed
	uint32 WorstToken = 0;
	int32 Samples = 0; // comparisons in the window
	double WindowS = 0.0;
};

struct FAlignmentLog
{
	// Takes the next sample. Returns a report, and starts a new window, when the sample is a second or more past the
	// start of the window. A sample more than 0.25 s of sim time after the previous one, or before it, is not compared.
	TOptional<FAlignmentReport> Add(const FSnapshot& Sample);

private:
	FSnapshot Previous;
	bool bHasPrevious = false;
	double WindowStart = 0.0;
	FAlignmentReport Worst;
};
}

struct FSKKBShipContactInput : Chaos::FSimCallbackInput
{
	mutable Chaos::FConstPhysicsObjectHandle Object = nullptr;
	SKKBShipContact::FShipSphere Sphere;
	TOptional<WorldBoundaryMath::FBoundary> Boundary;
	PlanetContactMath::FParams Params;
	SKKBShipContact::FSnapshot Snapshot;
	uint32 Generation = 0;
	bool bBodyStageEnabled = true;
	void Reset()
	{
		Object = nullptr;
		Snapshot.Bodies.Reset();
	}
};

struct FSKKBShipContactOutput : Chaos::FSimCallbackOutput
{
	void Reset() {}
};

// The one physics callback of a ship, after every solve step: the planet and star spheres first, then the world
// boundary, written back to the ship's particle as one change. The ship creates it in BeginPlay and frees it in EndPlay.
//
// Threads: the methods below "game thread" are called from the game thread only; those named _Internal run on the
// physics thread. Contacts cross over through two queues under one lock. Every physics-side contact is tagged with the
// generation of the input it was solved under; InvalidateContacts starts a new generation (a relocation, a changed
// ship or boundary), which clears both queues and makes the physics side forget its contact history.
class FSKKBShipContactCallback : public Chaos::TSimCallbackObject<FSKKBShipContactInput, FSKKBShipContactOutput,
									 Chaos::ESimCallbackOptions::Presimulate | Chaos::ESimCallbackOptions::PostSolve |
										 Chaos::ESimCallbackOptions::PhysicsObjectUnregister>
{
public:
	// ---- game thread: what the callback acts on. Each setter writes the whole input again.
	// The ship: its physics object and its single collision sphere. Without it both stages are skipped.
	void SetShip(Chaos::FConstPhysicsObjectHandle Object, const SKKBShipContact::FShipSphere& Sphere);
	void ClearShip();
	bool MatchesShip(Chaos::FConstPhysicsObjectHandle Object, const SKKBShipContact::FShipSphere& Sphere) const;
	Chaos::FConstPhysicsObjectHandle GetShipObject() const { return ExternalState.Object; }
	const SKKBShipContact::FShipSphere& GetShipSphere() const { return ExternalState.Sphere; }

	void SetBoundary(const TOptional<WorldBoundaryMath::FBoundary>& Boundary);
	bool MatchesBoundary(const TOptional<WorldBoundaryMath::FBoundary>& Boundary) const;
	bool HasBoundary() const { return ExternalState.Boundary.IsSet(); }

	// The bodies sampled for this frame, sent every frame. bBodyStageEnabled is skkb.PlanetContact.Enable.
	void SetBodies(const PlanetContactMath::FParams& Params, SKKBShipContact::FSnapshot&& Snapshot, bool bBodyStageEnabled);

	// Starts a new generation and drops everything queued. The physics side clears its body memories and the boundary's
	// contact state when it applies the new input.
	void InvalidateContacts();
	uint32 GetGeneration() const { return Generation; }

	void ConsumeBoundaryContacts(TArray<SKKBShipContact::FBoundaryContact>& OutContacts);
	// Only the contacts tagged with the current generation.
	void ConsumePlanetContacts(TArray<PlanetContactMath::FContact>& OutContacts);
	// Queues Contacts under Generation, as the physics side does after each step. Thread safe.
	void PushPlanetContacts(TConstArrayView<PlanetContactMath::FContact> Contacts, uint32 Generation);

	uint32 GetPhysicsGeneration() const { return AppliedGeneration.load(); }

	// ---- physics thread
	// Everything OnPostSolve_Internal does once it has read the particle: the step, the queues and the trace. It writes
	// Particle.P/V and leaves the particle in Chaos to the caller. Public so the wiring specs can drive one step in a
	// world that runs no async physics.
	SKKBShipContact::FStepResult StepParticle_Internal(SKKBShipContact::FParticle& Particle, double StepStart, double DtS);

#if SKKB_PLANET_CONTACT_DEV_TOOLS
	TArray<SKKBShipContact::FStepTrace> GetTrace() const;
#endif

#if WITH_DEV_AUTOMATION_TESTS
	// The stand-in for OnPreSimulate_Internal in a world with no async physics: applies the input the ship wrote last.
	void ApplyProducerInputForTest() { ApplyInput_Internal(*GetProducerInputData_External()); }
	const FSKKBShipContactInput& GetPhysicsStateForTest() const { return State; }
	const TMap<uint32, PlanetContactMath::FBodyMemory>& GetMemoriesForTest() const { return Memories; }
	TArray<SKKBShipContact::FStepTrace> GetTraceForTest() const { return GetTrace(); }
#endif

private:
	struct FQueuedPlanetContact
	{
		PlanetContactMath::FContact Contact;
		uint32 Generation = 0;
	};

	virtual FName GetFNameForStatId() const override { return FName(TEXT("ShipContact")); }
	virtual void OnPreSimulate_Internal() override;
	virtual void OnPhysicsObjectUnregistered_Internal(Chaos::FConstPhysicsObjectHandle Object) override;
	virtual void OnPostSolve_Internal() override;

	void WriteInput();
	void ApplyInput_Internal(const FSKKBShipContactInput& Input);
	// The one way a planet contact enters its queue, for the physics side and PushPlanetContacts alike; ContactLock held.
	void QueuePlanetContact_Locked(const PlanetContactMath::FContact& Contact, uint32 ContactGeneration);

	// The game thread's copy of what the physics thread should act on; every input packet is the whole of it.
	FSKKBShipContactInput ExternalState;
	// The physics thread's copy.
	FSKKBShipContactInput State;
	WorldBoundaryMath::FContactState BoundaryContact;
	TMap<uint32, PlanetContactMath::FBodyMemory> Memories;
	std::atomic<uint32> AppliedGeneration{0};

	FCriticalSection ContactLock;
	TArray<SKKBShipContact::FBoundaryContact> PendingBoundaryContacts;
	TArray<FQueuedPlanetContact> PendingPlanetContacts;
	uint32 Generation = 0;

#if SKKB_PLANET_CONTACT_DEV_TOOLS
	mutable FCriticalSection TraceLock;
	// A ring once it holds MaxTraceSteps entries: TraceHead is the oldest entry, which the next step overwrites.
	TArray<SKKBShipContact::FStepTrace> Trace;
	int32 TraceHead = 0;
#endif
};
