#pragma once

#include "CoreMinimal.h"

namespace PlanetContactMath
{
inline constexpr double SkinCm = 1.0;	  // gap left after a push-out
inline constexpr double RearmGapCm = 2.0; // a separation beyond this re-arms the body

struct FParams
{
	double Bounce = 0, SlideKeep = 0, MinBounceSpeedCmS = 0, MaxBounceSpeedCmS = 0, BounceCooldownS = 0;
};
struct FBodyStep
{
	uint32 Token = 0;
	FVector StartCentre, EndCentre;
	double RadiusCm = 0;
	// The body's real velocity, cm/s: what the ship keeps of its motion. Unset: the sweep velocity
	// (EndCentre - StartCentre) / DtS. They differ when the sweep covers more motion than the time it stands for: a physics
	// step that the engine's delta clamp stretched, where the body really moved by the (longer) game delta. The sweep places
	// the body and decides the approach and the bounce; the ship's velocity along the contact normal is this carry's (plus
	// the bounce) and its surface-parallel velocity is kept relative to this carry.
	TOptional<FVector> CarryVelocityCmS;
}; // the body over this step
struct FBodyMemory
{
	bool bArmed = true;
	double SecondsSinceBounce = TNumericLimits<double>::Max();
	FVector LastNormal = FVector::UpVector;
};
struct FContact
{
	uint32 Token = 0;
	FVector Point, Normal; // Point = the body's centre at the touch + Normal * its radius
	double ApproachSpeedCmS = 0;
	bool bNewImpact = false;
	bool bBounced = false;
	FVector NormalDeltaVelocityCmS = FVector::ZeroVector; // ((V' - V) . n) n
};
struct FShipStep
{
	FVector StartCentre, EndCentre, VelocityCmS;
	double RadiusCm = 0;
}; // the ship sphere's centre and velocity
struct FResolveTrace
{
	uint32 Token = 0;
	FVector SphereVelocityBefore, SphereVelocityAfter; // the ship sphere's velocity around this body's own resolve
	FVector BodyVelocity;		// the sweep velocity: what the approach is measured against
	FVector BodyCarryVelocity;	// the carry velocity: what the ship keeps (the sweep velocity when the body has none)
	FVector Normal;
	double GapAfter = 0; // distance between sphere surfaces immediately after this resolve
	bool bNewImpact = false, bBounced = false;
};

// One physics step against every body. Corrects Ship.EndCentre and Ship.VelocityCmS in place. Memories is keyed by
// token: a missing token starts armed, and a token absent from Bodies is erased. OutContacts gets one entry per body
// touched this step. Returns false, changing nothing (Memories included), on invalid input.
// OutContacts and the optional per-resolve trace are reset on success and untouched on invalid input.
// Trace entries are in resolve order and omit continuing touches. Memory timers must be finite and nonnegative,
// and memory normals finite; so must each body's carry velocity when it has one. A resolve measures the approach and
// decides the bounce against the sweep velocity (W = V - U_sweep, Wn = W . n), then leaves the ship at
// U_carry + T * (SlideKeep on a bounce) + n * NormalOut, with T the surface-parallel part of V - U_carry and NormalOut
// the bounce speed or max(Wn, 0). Without a carry velocity this is W' + U_sweep.
inline bool SolveStep(const FParams& Params, TConstArrayView<FBodyStep> Bodies, FShipStep& Ship, double DtS,
					  TMap<uint32, FBodyMemory>& Memories, TArray<FContact>& OutContacts, TArray<FResolveTrace>* OutResolves = nullptr);

// Sphere centre and velocity <-> rigid body. The lever is Rotation * (SphereOffset - CentreOfMass); the angular
// velocity is read, never written.
inline FVector SphereCentre(const FVector& Position, const FQuat& Rotation, const FVector& SphereOffset)
{
	return Position + Rotation.RotateVector(SphereOffset);
}
inline FVector SphereVelocity(const FVector& LinearVelocity, const FVector& AngularVelocity, const FQuat& Rotation,
							  const FVector& SphereOffset, const FVector& CentreOfMass)
{
	return LinearVelocity + FVector::CrossProduct(AngularVelocity, Rotation.RotateVector(SphereOffset - CentreOfMass));
}
inline FVector BodyLinearVelocity(const FVector& SphereVelocity, const FVector& AngularVelocity, const FQuat& Rotation,
								  const FVector& SphereOffset, const FVector& CentreOfMass)
{
	return SphereVelocity - FVector::CrossProduct(AngularVelocity, Rotation.RotateVector(SphereOffset - CentreOfMass));
}

namespace Detail
{
using FResolvedTokens = TArray<uint32, TInlineAllocator<16>>;
inline bool Validate(const FParams& Params, TConstArrayView<FBodyStep> Bodies, const FShipStep& Ship, double DtS,
					 const TMap<uint32, FBodyMemory>& Memories)
{
	auto Valid = [](double Value) { return FMath::IsFinite(Value) && Value >= 0; };
	if (Ship.StartCentre.ContainsNaN() || Ship.EndCentre.ContainsNaN() || Ship.VelocityCmS.ContainsNaN() ||
		!Valid(Ship.RadiusCm) || !FMath::IsFinite(DtS) || DtS <= 0 || !Valid(Params.Bounce) || Params.Bounce > 1 ||
		!Valid(Params.SlideKeep) || Params.SlideKeep > 1 || !Valid(Params.MinBounceSpeedCmS) ||
		!Valid(Params.MaxBounceSpeedCmS) || !Valid(Params.BounceCooldownS))
		return false;
	for (const FBodyStep& Body : Bodies)
		if (Body.StartCentre.ContainsNaN() || Body.EndCentre.ContainsNaN() || !FMath::IsFinite(Body.RadiusCm) ||
			Body.RadiusCm <= 0 || (Body.CarryVelocityCmS.IsSet() && Body.CarryVelocityCmS->ContainsNaN()))
			return false;
	for (const auto& Pair : Memories)
		if (Pair.Value.LastNormal.ContainsNaN() || !Valid(Pair.Value.SecondsSinceBounce))
			return false;
	return true;
}
inline void AgeAndErase(TConstArrayView<FBodyStep> Bodies, double DtS, TMap<uint32, FBodyMemory>& Memories)
{
	for (auto It = Memories.CreateIterator(); It; ++It)
	{
		bool bPresent = false;
		for (const FBodyStep& Body : Bodies)
			if (Body.Token == It.Key())
			{
				bPresent = true;
				break;
			}
		if (!bPresent)
		{
			It.RemoveCurrent();
			continue;
		}
		It.Value().SecondsSinceBounce = It.Value().SecondsSinceBounce > TNumericLimits<double>::Max() - DtS
											? TNumericLimits<double>::Max()
											: It.Value().SecondsSinceBounce + DtS;
	}
}
// An offset has a direction only when its squared length is above this, cm^2 (a length of 1e-4 cm): below it the
// offset is round-off. This is the one threshold, and GetSafeNormal the one normalisation, for the offset and for the
// remembered normal alike, so a normal fed to a resolve always has length 1.
inline constexpr double MinNormalSquaredLengthCm2 = 1e-8;
inline FVector ContactNormal(const FVector& Offset, const FBodyMemory& Memory)
{
	const FVector Direct = Offset.GetSafeNormal(MinNormalSquaredLengthCm2);
	if (!Direct.IsZero())
		return Direct;
	const FVector Remembered = Memory.LastNormal.GetSafeNormal(MinNormalSquaredLengthCm2);
	return Remembered.IsZero() ? FVector::UpVector : Remembered;
}
struct FTouch
{
	const FBodyStep* Body = nullptr;
	double Time = 2;
	FVector Normal = FVector::UpVector;
};
inline FTouch EarliestTouch(TConstArrayView<FBodyStep> Bodies, const FShipStep& Ship,
							const TMap<uint32, FBodyMemory>& Memories)
{
	FTouch First;
	for (const FBodyStep& Body : Bodies)
	{
		const FVector D0 = Ship.StartCentre - Body.StartCentre, Delta = Ship.EndCentre - Body.EndCentre - D0;
		const double Radius = Body.RadiusCm + Ship.RadiusCm, C = D0.SizeSquared() - Radius * Radius;
		double Time = -1;
		if (C < 0)
			Time = 0;
		else
		{
			const double A = Delta.SizeSquared(), B = 2 * FVector::DotProduct(D0, Delta), Disc = B * B - 4 * A * C;
			if (A > 0 && Disc >= 0)
			{
				const double Root = (-B - FMath::Sqrt(Disc)) / (2 * A);
				if (Root >= 0 && Root <= 1 && B + 2 * A * Root < 0)
					Time = Root;
			}
		}
		if (Time >= 0 && (Time < First.Time || (Time == First.Time && (!First.Body || Body.Token < First.Body->Token))))
		{
			First.Body = &Body;
			First.Time = Time;
			const FBodyMemory* Memory = Memories.Find(Body.Token);
			First.Normal = ContactNormal(D0 + Time * Delta, Memory ? *Memory : FBodyMemory{});
		}
	}
	return First;
}
inline void Resolve(const FParams& Params, const FBodyStep& Body, double Time, const FVector& Normal, double DtS,
					FShipStep& Ship, TMap<uint32, FBodyMemory>& Memories, TArray<FContact>& OutContacts,
					FResolvedTokens& Resolved, TArray<FResolveTrace>* OutResolves)
{
	FBodyMemory& Memory = Memories.FindOrAdd(Body.Token);
	// U is the sweep velocity: the approach (Wn), the bounce decision and the bounce speed (Out) are read against it. What
	// the ship keeps is read against the body's real motion, UCarry (the same as U unless the body has a carry velocity of
	// its own): the ship's velocity along the normal is UCarry's plus the bounce or the part of Wn that leaves the body, and
	// its surface-parallel velocity relative to UCarry is kept (times SlideKeep on a bounce). The carry never reaches the
	// ship along the surface: that would shift it by (sweep - carry) every step of a clamped frame.
	const FVector U = (Body.EndCentre - Body.StartCentre) / DtS, OldVelocity = Ship.VelocityCmS, W = OldVelocity - U;
	const FVector UCarry = Body.CarryVelocityCmS.Get(U);
	const double Wn = FVector::DotProduct(W, Normal);
	Ship.EndCentre = Body.EndCentre + Normal * (Body.RadiusCm + Ship.RadiusCm + SkinCm);
	const bool bNew = Memory.bArmed;
	Memory.bArmed = false;
	Memory.LastNormal = Normal;
	const double Out = FMath::Min(-Wn * Params.Bounce, Params.MaxBounceSpeedCmS);
	const bool bBounce = bNew && Memory.SecondsSinceBounce >= Params.BounceCooldownS && -Wn > 0 &&
						 -Wn >= Params.MinBounceSpeedCmS && Out > 0;
	const FVector WCarry = OldVelocity - UCarry; // relative to the body's real motion
	const FVector Tangential = WCarry - FVector::DotProduct(WCarry, Normal) * Normal;
	const double NormalOut = bBounce ? Out : FMath::Max(Wn, 0.0);
	Ship.VelocityCmS = UCarry + (bBounce ? Tangential * Params.SlideKeep : Tangential) + Normal * NormalOut;
	if (bBounce)
		Memory.SecondsSinceBounce = 0;
	FContact Contact;
	Contact.Token = Body.Token;
	Contact.Point = Body.StartCentre + Time * (Body.EndCentre - Body.StartCentre) + Normal * Body.RadiusCm;
	Contact.Normal = Normal;
	Contact.ApproachSpeedCmS = FMath::Max(-Wn, 0.0);
	Contact.bNewImpact = bNew;
	Contact.bBounced = bBounce;
	Contact.NormalDeltaVelocityCmS = FVector::DotProduct(Ship.VelocityCmS - OldVelocity, Normal) * Normal;
	OutContacts.Add(Contact);
	if (OutResolves)
		OutResolves->Add({Body.Token, OldVelocity, Ship.VelocityCmS, U, UCarry, Normal,
			(Ship.EndCentre - Body.EndCentre).Size() - Body.RadiusCm - Ship.RadiusCm, bNew, bBounce});
	Resolved.Add(Body.Token);
}
inline void ResolveLeftovers(const FParams& Params, TConstArrayView<FBodyStep> Bodies, double DtS, FShipStep& Ship,
							 TMap<uint32, FBodyMemory>& Memories, TArray<FContact>& OutContacts,
							 FResolvedTokens& Resolved, TArray<FResolveTrace>* OutResolves)
{
	for (;;)
	{
		const FBodyStep* Deepest = nullptr;
		double Depth = 0;
		for (const FBodyStep& Body : Bodies)
			if (!Resolved.Contains(Body.Token))
			{
				const double Candidate = Body.RadiusCm + Ship.RadiusCm - (Ship.EndCentre - Body.EndCentre).Size();
				if (Candidate > 0 &&
					(Candidate > Depth || (Candidate == Depth && (!Deepest || Body.Token < Deepest->Token))))
				{
					Deepest = &Body;
					Depth = Candidate;
				}
			}
		if (!Deepest)
			break;
		const FBodyMemory* Memory = Memories.Find(Deepest->Token);
		const FVector Normal = ContactNormal(Ship.EndCentre - Deepest->EndCentre, Memory ? *Memory : FBodyMemory{});
		Resolve(Params, *Deepest, 1, Normal, DtS, Ship, Memories, OutContacts, Resolved, OutResolves);
	}
}
inline void ReportUnresolved(TConstArrayView<FBodyStep> Bodies, const FShipStep& Ship,
							 TMap<uint32, FBodyMemory>& Memories, TArray<FContact>& OutContacts,
							 const FResolvedTokens& Resolved)
{
	for (const FBodyStep& Body : Bodies)
		if (!Resolved.Contains(Body.Token))
		{
			FBodyMemory& Memory = Memories.FindOrAdd(Body.Token);
			const FVector Offset = Ship.EndCentre - Body.EndCentre;
			if (Offset.Size() - Body.RadiusCm - Ship.RadiusCm > RearmGapCm)
				Memory.bArmed = true;
			else if (!Memory.bArmed)
			{
				FContact Contact;
				Contact.Token = Body.Token;
				Contact.Normal = ContactNormal(Offset, Memory);
				Contact.Point = Body.EndCentre + Contact.Normal * Body.RadiusCm;
				OutContacts.Add(Contact);
			}
		}
}
} // namespace Detail
inline bool SolveStep(const FParams& Params, TConstArrayView<FBodyStep> Bodies, FShipStep& Ship, double DtS,
					  TMap<uint32, FBodyMemory>& Memories, TArray<FContact>& OutContacts, TArray<FResolveTrace>* OutResolves)
{
	if (!Detail::Validate(Params, Bodies, Ship, DtS, Memories))
		return false;
	OutContacts.Reset();
	if (OutResolves) OutResolves->Reset();
	Detail::AgeAndErase(Bodies, DtS, Memories);
	Detail::FResolvedTokens Resolved;
	const Detail::FTouch First = Detail::EarliestTouch(Bodies, Ship, Memories);
	if (First.Body)
		Detail::Resolve(Params, *First.Body, First.Time, First.Normal, DtS, Ship, Memories, OutContacts, Resolved, OutResolves);
	Detail::ResolveLeftovers(Params, Bodies, DtS, Ship, Memories, OutContacts, Resolved, OutResolves);
	Detail::ReportUnresolved(Bodies, Ship, Memories, OutContacts, Resolved);
	return true;
}
} // namespace PlanetContactMath
