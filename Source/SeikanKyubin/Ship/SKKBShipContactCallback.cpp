#include "Ship/SKKBShipContactCallback.h"

#include "Chaos/PBDRigidsEvolution.h"
#include "Chaos/PhysicsObjectInternalInterface.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeLock.h"
#include "PBDRigidsSolver.h"

#if SKKB_PLANET_CONTACT_DEV_TOOLS
namespace
{
TAutoConsoleVariable<int32> CVarPlanetContactEnable(
	TEXT("skkb.PlanetContact.Enable"), 1,
	TEXT("0: the ships' physics callbacks skip the planet and star stage (the world boundary still runs)."));

TAutoConsoleVariable<int32> CVarPlanetContactTrace(
	TEXT("skkb.PlanetContact.Trace"), 0,
	TEXT("1: every ship's physics callback keeps its last 512 steps (start time, sample age, result) for the tests."));

TAutoConsoleVariable<int32> CVarPlanetContactLogAlignment(
	TEXT("skkb.PlanetContact.LogAlignment"), 0,
	TEXT("1: logs once per second how far each body's previous sample, extrapolated to the new sample's time, was from the new sample (cm)."));
}
#endif

bool SKKBShipContact::IsBodyStageEnabled()
{
#if SKKB_PLANET_CONTACT_DEV_TOOLS
	return CVarPlanetContactEnable.GetValueOnAnyThread() != 0;
#else
	return true;
#endif
}

bool SKKBShipContact::IsTraceEnabled()
{
#if SKKB_PLANET_CONTACT_DEV_TOOLS
	return CVarPlanetContactTrace.GetValueOnAnyThread() != 0;
#else
	return false;
#endif
}

bool SKKBShipContact::IsAlignmentLogEnabled()
{
#if SKKB_PLANET_CONTACT_DEV_TOOLS
	return CVarPlanetContactLogAlignment.GetValueOnAnyThread() != 0;
#else
	return false;
#endif
}

SKKBShipContact::FStepResult SKKBShipContact::SolveStep(const PlanetContactMath::FParams& Params,
	const FSnapshot& Snapshot, const FShipSphere& Sphere, const TOptional<WorldBoundaryMath::FBoundary>& Boundary,
	double StepStart, double DtS, FParticle& Particle, TMap<uint32, PlanetContactMath::FBodyMemory>& Memories,
	WorldBoundaryMath::FContactState& BoundaryContact)
{
	FStepResult Result;
	Result.AngularVelocity = Particle.W;
	const FVector OldP = Particle.P, OldV = Particle.V;
	TArray<PlanetContactMath::FBodyStep> Bodies;
	for (const FBodySample& Body : Snapshot.Bodies)
	{
		const double StartAge = FMath::Clamp(StepStart - Snapshot.SampleTime, -.1, .1);
		const double EndAge = FMath::Clamp(StepStart + DtS - Snapshot.SampleTime, -.1, .1);
		Bodies.Add({Body.Token, Body.Centre + Body.VelocityCmS * StartAge,
			Body.Centre + Body.VelocityCmS * EndAge, Body.RadiusCm, Body.CarryVelocityCmS});
	}
	PlanetContactMath::FShipStep Ship{PlanetContactMath::SphereCentre(Particle.X, Particle.R, Sphere.Offset),
		PlanetContactMath::SphereCentre(Particle.P, Particle.Q, Sphere.Offset),
		PlanetContactMath::SphereVelocity(Particle.V, Particle.W, Particle.Q, Sphere.Offset, Particle.CentreOfMass), Sphere.RadiusCm};
	const FVector BeforeCentre = Ship.EndCentre;
	const FVector BeforeVelocity = Ship.VelocityCmS;
	if (PlanetContactMath::SolveStep(Params, Bodies, Ship, DtS, Memories, Result.Contacts, &Result.Resolves))
	{
		Particle.P += Ship.EndCentre - BeforeCentre;
		if (Ship.VelocityCmS != BeforeVelocity)
			Particle.V = PlanetContactMath::BodyLinearVelocity(Ship.VelocityCmS, Particle.W, Particle.Q, Sphere.Offset, Particle.CentreOfMass);
	}
	if (Boundary.IsSet())
	{
		const FVector BeforeP = Particle.P, BeforeV = Particle.V;
		const FVector Centre = PlanetContactMath::SphereCentre(Particle.P, Particle.Q, Sphere.Offset);
		if (WorldBoundaryMath::ConstrainBody(Boundary.GetValue(), Sphere.RadiusCm, Sphere.Offset,
			Particle.CentreOfMass, Particle.Q, Particle.W, Particle.P, Particle.V))
			Result.bBoundaryContact = BoundaryContact.Sample(Boundary.GetValue(), Sphere.RadiusCm, Centre, Result.BoundaryPoint);
		Result.bBoundaryModified = Particle.P != BeforeP || Particle.V != BeforeV;
	}
	Result.bWrote = Particle.P != OldP || Particle.V != OldV;
	return Result;
}

TOptional<SKKBShipContact::FAlignmentReport> SKKBShipContact::FAlignmentLog::Add(const FSnapshot& Sample)
{
	// A longer gap on the sim clock is not measured: a dropped step, not a frame.
	constexpr double GapLimitS = 0.25;
	if (!bHasPrevious)
	{
		WindowStart = Sample.SampleTime;
	}
	else
	{
		const double GapS = Sample.SampleTime - Previous.SampleTime;
		if (GapS > 0.0 && GapS <= GapLimitS)
		{
			for (const FBodySample& Body : Sample.Bodies)
			{
				const FBodySample* Before = Previous.Bodies.FindByPredicate(
					[&Body](const FBodySample& Candidate) { return Candidate.Token == Body.Token; });
				if (!Before)
				{
					continue;
				}
				const double ErrorCm = FVector::Dist(Before->Centre + Before->VelocityCmS * GapS, Body.Centre);
				++Worst.Samples;
				if (ErrorCm > Worst.WorstErrorCm || Worst.Samples == 1)
				{
					Worst.WorstErrorCm = ErrorCm;
					Worst.WorstSpeedCmS = Before->VelocityCmS.Size();
					Worst.WorstToken = Body.Token;
				}
			}
		}
	}
	Previous = Sample;
	bHasPrevious = true;
	if (Sample.SampleTime - WindowStart < 1.0)
	{
		return {};
	}
	FAlignmentReport Report = Worst;
	Report.WindowS = Sample.SampleTime - WindowStart;
	Worst = FAlignmentReport();
	WindowStart = Sample.SampleTime;
	return Report;
}

void FSKKBShipContactCallback::WriteInput()
{
	FSKKBShipContactInput* Input = GetProducerInputData_External();
	Input->Object = ExternalState.Object;
	Input->Sphere = ExternalState.Sphere;
	Input->Boundary = ExternalState.Boundary;
	Input->Params = ExternalState.Params;
	Input->Snapshot = ExternalState.Snapshot;
	Input->bBodyStageEnabled = ExternalState.bBodyStageEnabled;
	Input->Generation = Generation;
}

void FSKKBShipContactCallback::SetShip(Chaos::FConstPhysicsObjectHandle Object, const SKKBShipContact::FShipSphere& Sphere)
{
	ExternalState.Object = Object;
	ExternalState.Sphere = Sphere;
	WriteInput();
}

void FSKKBShipContactCallback::ClearShip()
{
	ExternalState.Object = nullptr;
	ExternalState.Sphere = SKKBShipContact::FShipSphere();
	WriteInput();
}

bool FSKKBShipContactCallback::MatchesShip(Chaos::FConstPhysicsObjectHandle Object, const SKKBShipContact::FShipSphere& Sphere) const
{
	return ExternalState.Object == Object && ExternalState.Sphere.RadiusCm == Sphere.RadiusCm
		&& ExternalState.Sphere.Offset == Sphere.Offset;
}

void FSKKBShipContactCallback::SetBoundary(const TOptional<WorldBoundaryMath::FBoundary>& Boundary)
{
	ExternalState.Boundary = Boundary;
	WriteInput();
}

bool FSKKBShipContactCallback::MatchesBoundary(const TOptional<WorldBoundaryMath::FBoundary>& Boundary) const
{
	if (ExternalState.Boundary.IsSet() != Boundary.IsSet())
	{
		return false;
	}
	if (!Boundary.IsSet())
	{
		return true;
	}
	const WorldBoundaryMath::FBoundary& Previous = ExternalState.Boundary.GetValue();
	const WorldBoundaryMath::FBoundary& Next = Boundary.GetValue();
	return Previous.Shape == Next.Shape && Previous.Centre == Next.Centre && Previous.Rotation == Next.Rotation
		&& Previous.Extent == Next.Extent && Previous.Height == Next.Height;
}

void FSKKBShipContactCallback::SetBodies(const PlanetContactMath::FParams& Params, SKKBShipContact::FSnapshot&& Snapshot,
	bool bBodyStageEnabled)
{
	ExternalState.Params = Params;
	ExternalState.Snapshot = MoveTemp(Snapshot);
	ExternalState.bBodyStageEnabled = bBodyStageEnabled;
	WriteInput();
}

void FSKKBShipContactCallback::InvalidateContacts()
{
	{
		FScopeLock Lock(&ContactLock);
		++Generation;
		PendingBoundaryContacts.Reset();
		PendingPlanetContacts.Reset();
	}
	WriteInput();
}

void FSKKBShipContactCallback::ConsumeBoundaryContacts(TArray<SKKBShipContact::FBoundaryContact>& OutContacts)
{
	FScopeLock Lock(&ContactLock);
	Swap(OutContacts, PendingBoundaryContacts);
}

void FSKKBShipContactCallback::ConsumePlanetContacts(TArray<PlanetContactMath::FContact>& OutContacts)
{
	FScopeLock Lock(&ContactLock);
	OutContacts.Reset();
	for (const FQueuedPlanetContact& Queued : PendingPlanetContacts)
	{
		if (Queued.Generation == Generation)
		{
			OutContacts.Add(Queued.Contact);
		}
	}
	PendingPlanetContacts.Reset();
}

void FSKKBShipContactCallback::PushPlanetContacts(TConstArrayView<PlanetContactMath::FContact> Contacts, uint32 ContactGeneration)
{
	FScopeLock Lock(&ContactLock);
	for (const PlanetContactMath::FContact& Contact : Contacts)
	{
		QueuePlanetContact_Locked(Contact, ContactGeneration);
	}
}

void FSKKBShipContactCallback::QueuePlanetContact_Locked(const PlanetContactMath::FContact& Contact, uint32 ContactGeneration)
{
	if (PendingPlanetContacts.Num() >= SKKBShipContact::MaxQueuedContacts)
	{
		// A stale record would be dropped at consume anyway; then the oldest continuing touch; a new impact only last.
		int32 Victim = PendingPlanetContacts.IndexOfByPredicate(
			[this](const FQueuedPlanetContact& Queued) { return Queued.Generation != Generation; });
		if (Victim == INDEX_NONE)
		{
			Victim = PendingPlanetContacts.IndexOfByPredicate(
				[](const FQueuedPlanetContact& Queued) { return !Queued.Contact.bNewImpact; });
		}
		if (Victim == INDEX_NONE)
		{
			// Every queued record is a current new impact. A new impact replaces the oldest; a continuing touch is not
			// worth any of them, so the incoming record is the one dropped.
			if (!Contact.bNewImpact)
			{
				return;
			}
			Victim = 0;
		}
		PendingPlanetContacts.RemoveAt(Victim);
	}
	PendingPlanetContacts.Add({Contact, ContactGeneration});
}

void FSKKBShipContactCallback::ApplyInput_Internal(const FSKKBShipContactInput& Input)
{
	State.Object = Input.Object;
	State.Sphere = Input.Sphere;
	State.Boundary = Input.Boundary;
	State.Params = Input.Params;
	State.Snapshot = Input.Snapshot;
	State.bBodyStageEnabled = Input.bBodyStageEnabled;
	if (State.Generation != Input.Generation)
	{
		State.Generation = Input.Generation;
		BoundaryContact.Reset();
		Memories.Reset();
	}
	if (!State.Object)
	{
		// No ship, no contact history: the next ship starts from a clean memory.
		Memories.Reset();
	}
	AppliedGeneration.store(State.Generation);
}

void FSKKBShipContactCallback::OnPreSimulate_Internal()
{
	if (const FSKKBShipContactInput* Input = GetConsumerInput_Internal())
	{
		ApplyInput_Internal(*Input);
	}
}

void FSKKBShipContactCallback::OnPhysicsObjectUnregistered_Internal(Chaos::FConstPhysicsObjectHandle Object)
{
	if (State.Object == Object)
	{
		State.Object = nullptr;
		Memories.Reset();
	}
	if (const FSKKBShipContactInput* Input = GetConsumerInput_Internal(); Input && Input->Object == Object) Input->Object = nullptr;
}

SKKBShipContact::FStepResult FSKKBShipContactCallback::StepParticle_Internal(
	SKKBShipContact::FParticle& Particle, double StepStart, double DtS)
{
	static const SKKBShipContact::FSnapshot NoBodies;
	SKKBShipContact::FStepResult Result = SKKBShipContact::SolveStep(State.Params,
		State.bBodyStageEnabled ? State.Snapshot : NoBodies, State.Sphere, State.Boundary, StepStart, DtS, Particle,
		Memories, BoundaryContact);
	if (Result.bBoundaryContact || Result.Contacts.Num() > 0)
	{
		FScopeLock Lock(&ContactLock);
		if (Result.bBoundaryContact && State.Generation == Generation)
		{
			if (PendingBoundaryContacts.Num() == SKKBShipContact::MaxQueuedContacts) PendingBoundaryContacts.RemoveAt(0);
			PendingBoundaryContacts.Add({Result.BoundaryPoint, StepStart});
		}
		// Tagged with the generation the step was solved under; the game side drops what is not current.
		for (const PlanetContactMath::FContact& Contact : Result.Contacts)
		{
			QueuePlanetContact_Locked(Contact, State.Generation);
		}
	}
#if SKKB_PLANET_CONTACT_DEV_TOOLS
	if (SKKBShipContact::IsTraceEnabled())
	{
		FScopeLock Lock(&TraceLock);
		const SKKBShipContact::FStepTrace Entry{StepStart, StepStart - State.Snapshot.SampleTime, Result};
		if (Trace.Num() < SKKBShipContact::MaxTraceSteps)
		{
			Trace.Add(Entry);
		}
		else
		{
			Trace[TraceHead] = Entry;
			TraceHead = (TraceHead + 1) % Trace.Num();
		}
	}
#endif
	return Result;
}

#if SKKB_PLANET_CONTACT_DEV_TOOLS
TArray<SKKBShipContact::FStepTrace> FSKKBShipContactCallback::GetTrace() const
{
	FScopeLock Lock(&TraceLock);
	TArray<SKKBShipContact::FStepTrace> InOrder;
	InOrder.Reserve(Trace.Num());
	for (int32 Index = 0; Index < Trace.Num(); ++Index)
	{
		InOrder.Add(Trace[(TraceHead + Index) % Trace.Num()]);
	}
	return InOrder;
}
#endif

void FSKKBShipContactCallback::OnPostSolve_Internal()
{
	if (!State.Object) return;
	auto Interface = Chaos::FPhysicsObjectInternalInterface::GetRead();
	Chaos::FPBDRigidParticleHandle* Particle = Interface.GetRigidParticle(State.Object);
	if (!Particle || !Particle->IsDynamic() || Particle->Disabled()) return;
	SKKBShipContact::FParticle Read;
	Read.X = Particle->GetX();
	Read.P = Particle->GetP();
	Read.V = Particle->GetV();
	Read.W = Particle->GetW();
	Read.CentreOfMass = Particle->CenterOfMass();
	Read.R = Particle->GetR();
	Read.Q = Particle->GetQ();
	const SKKBShipContact::FStepResult Result = StepParticle_Internal(Read, GetSimTime_Internal(), GetDeltaTime_Internal());
	if (Result.bWrote)
	{
		auto* Evolution = static_cast<Chaos::FPBDRigidsSolver*>(GetSolver())->GetEvolution();
		Evolution->GetParticles().MarkTransientDirtyParticle(Particle);
		Evolution->WakeParticle(Particle);
		Particle->SetP(Read.P);
		Particle->SetV(Read.V);
		Particle->UpdateWorldSpaceState(Chaos::FRigidTransform3(Particle->GetP(), Particle->GetQ()), Chaos::FVec3(0));
		Evolution->DirtyParticle(*Particle);
	}
}
