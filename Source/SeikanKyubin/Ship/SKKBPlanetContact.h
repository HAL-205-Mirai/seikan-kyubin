#pragma once

#include "CoreMinimal.h"
#include "FlightShipEvents.h"
#include "Ship/SKKBShipContactCallback.h"
#include "UObject/ObjectKey.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "World/PlanetContactMath.h"

class AActor;
class UWorld;

// The game-thread side of the planet and star contacts: it samples the bodies for the physics thread, and turns the
// contacts that come back into flight events.
namespace SKKBPlanetContact
{
struct FTracker
{
	uint32 NextToken = 1; // never decreases; a token is never reused
	TMap<TObjectKey<AActor>, uint32> Tokens; // live actor -> token
	TMap<uint32, FVector> PreviousCentres; // token -> centre at the previous sample
	TMap<uint32, TWeakObjectPtr<AActor>> Owners; // token -> actor, resolved again at delivery
	double LastSampleTime = 0;
	bool bHasLastSample = false;
	TSet<uint32> SeenTokens; // scratch of Collect: the tokens sampled in the current call; reset each call, storage kept
};

// Every APlanet and AStar in World, through GetCollisionSphere(): centre = its GetComponentLocation(),
// RadiusCm = GetScaledSphereRadius(). Two velocities, both from the displacement since PreviousCentres[token]:
// - VelocityCmS, the sweep velocity = displacement / DtS, the physics delta the engine advances by this frame (clamped
//   to UPhysicsSettings::MaxPhysicsDeltaTime, 1/30 s by default);
// - CarryVelocityCmS = displacement / GameDtS, the game delta, the body's real speed. The same as VelocityCmS on a frame
//   that was not clamped; when GameDtS <= 0 (a paused or a never-ticked world) it is VelocityCmS.
// Both are zero when the token is new, when DtS <= 0, or after a time discontinuity. Out.SampleTime = SampleTime. Actors
// no longer present are removed from Tokens, PreviousCentres and Owners. The one time discontinuity is
// SampleTime < LastSampleTime (dropped steps): every velocity in that sample is zero (the history restarts from it). A
// long game frame (a hitch, up to 0.4 s) is not one: the sweep velocity (up to GameDtS / DtS times the real speed) is what
// carries the body across the jump, and the carry velocity is its real mean speed.
// Skips bodies whose sphere is null or has a radius <= 0; a skipped body counts as absent and gets a new token when it
// returns.
void Collect(const UWorld& World, double DtS, double GameDtS, double SampleTime, FTracker& Tracker,
	SKKBShipContact::FSnapshot& Out);

// One event per token per frame. Among a token's records, a new-impact record (bNewImpact) wins; among several of the
// same kind, the one with the largest ApproachSpeedCmS. ImpactSpeedMs = ApproachSpeedCmS / 100;
// ImpactPoint / ImpactNormal = the record's Point / Normal; NormalImpulse = MassKg * NormalDeltaVelocityCmS;
// bNewImpact = the chosen record's; OtherActor = Owners[token] (when still valid), OtherComponent = that actor's
// GetCollisionSphere(). A token without a valid owner is skipped. Events come out in ascending token order.
TArray<FFlightContactEvent> MakeEvents(TConstArrayView<PlanetContactMath::FContact> Contacts, const FTracker& Tracker,
	double MassKg);
}
