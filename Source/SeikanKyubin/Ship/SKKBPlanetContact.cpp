#include "Ship/SKKBPlanetContact.h"

#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Stellar/Planet.h"
#include "Stellar/Star.h"

namespace SKKBPlanetContact
{
namespace
{
// A new impact beats a continuing touch; among the same kind the faster approach wins, and the first of equals stays.
bool IsBetterContact(const PlanetContactMath::FContact& Candidate, const PlanetContactMath::FContact& Chosen)
{
	if (Candidate.bNewImpact != Chosen.bNewImpact)
	{
		return Candidate.bNewImpact;
	}
	return Candidate.ApproachSpeedCmS > Chosen.ApproachSpeedCmS;
}

template <typename ValueType>
void RemoveUnseen(TMap<uint32, ValueType>& Map, const TSet<uint32>& Seen)
{
	for (auto It = Map.CreateIterator(); It; ++It)
	{
		if (!Seen.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}
}

void Collect(const UWorld& World, double DtS, double GameDtS, double SampleTime, FTracker& Tracker,
	SKKBShipContact::FSnapshot& Out)
{
	// The history restarts only when the clock goes backwards (dropped steps): the old centres then say nothing about
	// speed. A long game frame (a hitch: a garbage collection, a shader compile, a level stream) does not restart it. The
	// displacement over that frame is still the body's real motion: over the game delta it is the carry velocity, and over
	// the clamped physics delta it is the sweep that has to cover the jump, or a small fast body would skip past the ship.
	// The sim clock never advances by more than the clamped physics delta per frame, so a gap in it is not a hitch either.
	const bool bTimeJump = Tracker.bHasLastSample && SampleTime < Tracker.LastSampleTime;
	Out.SampleTime = SampleTime;
	Out.Bodies.Reset();
	TSet<uint32>& Seen = Tracker.SeenTokens;
	Seen.Reset();
	Seen.Reserve(Tracker.Tokens.Num());

	const auto AddBody = [&](AActor* Actor, const USphereComponent* Collision)
	{
		const double RadiusCm = Collision ? Collision->GetScaledSphereRadius() : 0.0;
		if (RadiusCm <= 0.0)
		{
			return;
		}
		const TObjectKey<AActor> Key(Actor);
		const uint32* Known = Tracker.Tokens.Find(Key);
		const uint32 Token = Known ? *Known : Tracker.Tokens.Add(Key, Tracker.NextToken++);
		Tracker.Owners.Add(Token, Actor);

		const FVector Centre = Collision->GetComponentLocation();
		// The sweep velocity is over the physics delta, the carry velocity over the game delta: the same unless the engine
		// clamped the physics delta on this frame. Without a game delta there is nothing to divide by.
		FVector VelocityCmS = FVector::ZeroVector;
		FVector CarryVelocityCmS = FVector::ZeroVector;
		const FVector* Previous = Tracker.PreviousCentres.Find(Token);
		if (Previous && !bTimeJump && DtS > 0.0)
		{
			const FVector Displacement = Centre - *Previous;
			VelocityCmS = Displacement / DtS;
			CarryVelocityCmS = GameDtS > 0.0 ? Displacement / GameDtS : VelocityCmS;
		}
		Tracker.PreviousCentres.Add(Token, Centre);
		Seen.Add(Token);
		Out.Bodies.Add({Token, Centre, VelocityCmS, RadiusCm, CarryVelocityCmS});
	};
	for (APlanet* Planet : TActorRange<APlanet>(&World))
	{
		AddBody(Planet, Planet->GetCollisionSphere());
	}
	for (AStar* Star : TActorRange<AStar>(&World))
	{
		AddBody(Star, Star->GetCollisionSphere());
	}

	// A token is never handed out twice, so what an absent actor leaves behind can only be dropped.
	for (auto It = Tracker.Tokens.CreateIterator(); It; ++It)
	{
		if (!Seen.Contains(It.Value()))
		{
			It.RemoveCurrent();
		}
	}
	RemoveUnseen(Tracker.PreviousCentres, Seen);
	RemoveUnseen(Tracker.Owners, Seen);
	Tracker.LastSampleTime = SampleTime;
	Tracker.bHasLastSample = true;
}

TArray<FFlightContactEvent> MakeEvents(TConstArrayView<PlanetContactMath::FContact> Contacts, const FTracker& Tracker,
	double MassKg)
{
	TMap<uint32, const PlanetContactMath::FContact*> Chosen;
	for (const PlanetContactMath::FContact& Contact : Contacts)
	{
		if (const PlanetContactMath::FContact** Slot = Chosen.Find(Contact.Token))
		{
			if (IsBetterContact(Contact, **Slot))
			{
				*Slot = &Contact;
			}
		}
		else
		{
			Chosen.Add(Contact.Token, &Contact);
		}
	}
	TArray<uint32> Tokens;
	Chosen.GenerateKeyArray(Tokens);
	Tokens.Sort();

	TArray<FFlightContactEvent> Events;
	for (const uint32 Token : Tokens)
	{
		const TWeakObjectPtr<AActor>* Owner = Tracker.Owners.Find(Token);
		AActor* Actor = Owner ? Owner->Get() : nullptr;
		if (!Actor)
		{
			continue;
		}
		const PlanetContactMath::FContact& Contact = *Chosen[Token];
		FFlightContactEvent& Event = Events.AddDefaulted_GetRef();
		Event.ImpactSpeedMs = static_cast<float>(Contact.ApproachSpeedCmS / 100.0);
		Event.ImpactPoint = Contact.Point;
		Event.ImpactNormal = Contact.Normal;
		Event.NormalImpulse = MassKg * Contact.NormalDeltaVelocityCmS;
		Event.bNewImpact = Contact.bNewImpact;
		Event.OtherActor = Actor;
		if (const APlanet* Planet = Cast<APlanet>(Actor))
		{
			Event.OtherComponent = Planet->GetCollisionSphere();
		}
		else if (const AStar* Star = Cast<AStar>(Actor))
		{
			Event.OtherComponent = Star->GetCollisionSphere();
		}
	}
	return Events;
}
}
