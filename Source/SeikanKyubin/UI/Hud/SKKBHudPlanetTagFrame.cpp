#include "UI/Hud/SKKBHudPlanetTagFrame.h"

FVector SKKBHudPlanetTag::RimPoint(const FVector& Centre, const double Radius, const FVector& Eye, const FRotator& ViewRotation, const ESide Side, const double AngleDeg)
{
	const FVector ToCentre = Centre - Eye;
	const double Distance = ToCentre.Size();
	const FVector ViewDirection = ToCentre / Distance;
	const FVector TangentCentre = Centre - ViewDirection * (Radius * Radius / Distance);
	const double TangentRadius = Radius * FMath::Sqrt(Distance * Distance - Radius * Radius) / Distance;

	const FRotationMatrix View(ViewRotation);
	const double AngleRad = FMath::DegreesToRadians(AngleDeg);
	const double SideSign = Side == ESide::Right ? 1.0 : -1.0;
	const FVector Wanted = View.GetScaledAxis(EAxis::Y) * (SideSign * FMath::Cos(AngleRad)) + View.GetScaledAxis(EAxis::Z) * FMath::Sin(AngleRad);
	const FVector InTangentPlane = (Wanted - ViewDirection * FVector::DotProduct(Wanted, ViewDirection)).GetSafeNormal();
	return TangentCentre + InTangentPlane * TangentRadius;
}

namespace
{
	/** Touching edges do not overlap, so a card may sit flush against a blocker. */
	bool OverlapsStrictly(const FBox2D& A, const FBox2D& B)
	{
		return A.Min.X < B.Max.X && B.Min.X < A.Max.X && A.Min.Y < B.Max.Y && B.Min.Y < A.Max.Y;
	}

	bool IsFree(const FBox2D& Bounds, TConstArrayView<FBox2D> Blockers)
	{
		return !Blockers.ContainsByPredicate([&Bounds](const FBox2D& Blocker) { return OverlapsStrictly(Bounds, Blocker); });
	}

	FVector2D Rounded(const FVector2D& Value)
	{
		return FVector2D(FMath::RoundToDouble(Value.X), FMath::RoundToDouble(Value.Y));
	}

	FVector2D ClampedInto(const FVector2D& Value, const FVector2D& Min, const FVector2D& Max)
	{
		return Rounded(FVector2D(FMath::Clamp(Value.X, Min.X, Max.X), FMath::Clamp(Value.Y, Min.Y, Max.Y)));
	}
}

SKKBHudPlanetTag::FPlacement SKKBHudPlanetTag::Place(const FVector2D& Anchor, const FVector2D& CardSize, const FVector2D& LayerSize, const FSKKBHudPlanetTagTuning& Tuning,
	const FVector2D& CurrentOffset, TConstArrayView<FBox2D> Blockers)
{
	const FVector2D PaddedSize = CardSize + FVector2D(Tuning.ShadowOffset);
	const FVector2D SafeMin(Tuning.ScreenMargin);
	const FVector2D SafeMax = LayerSize - SafeMin - PaddedSize;
	const FVector2D Ideal = ClampedInto(FVector2D(Anchor.X - CardSize.X * 0.5, Anchor.Y + Tuning.LeaderGap), SafeMin, SafeMax);
	const auto BoundsAt = [&PaddedSize](const FVector2D& TopLeft) { return FBox2D(TopLeft, TopLeft + PaddedSize); };

	TArray<double> CandidatesX = { Ideal.X, SafeMin.X, SafeMax.X };
	TArray<double> CandidatesY = { Ideal.Y, SafeMin.Y, SafeMax.Y };
	for (const FBox2D& Blocker : Blockers)
	{
		CandidatesX.Add(Blocker.Min.X - PaddedSize.X);
		CandidatesX.Add(Blocker.Max.X);
		CandidatesY.Add(Blocker.Min.Y - PaddedSize.Y);
		CandidatesY.Add(Blocker.Max.Y);
	}

	TOptional<FVector2D> Best;
	double BestDistance = 0.0;
	for (const double X : CandidatesX)
	{
		for (const double Y : CandidatesY)
		{
			const FVector2D Candidate = ClampedInto(FVector2D(X, Y), SafeMin, SafeMax);
			const double Distance = FVector2D::Distance(Candidate, Ideal);
			if ((!Best || Distance < BestDistance) && IsFree(BoundsAt(Candidate), Blockers))
			{
				Best = Candidate;
				BestDistance = Distance;
			}
		}
	}

	FVector2D Spot = Ideal;
	if (Best)
	{
		Spot = *Best;
		const FVector2D Held = Ideal + Rounded(CurrentOffset);
		const bool bHeldInSafeArea = Held.X >= SafeMin.X && Held.X <= SafeMax.X && Held.Y >= SafeMin.Y && Held.Y <= SafeMax.Y;
		const bool bIdealIsBlocked = BestDistance > 0.0;
		if (bIdealIsBlocked && bHeldInSafeArea && IsFree(BoundsAt(Held), Blockers) && FVector2D::Distance(Held, Ideal) - BestDistance <= Tuning.AvoidHysteresis)
		{
			Spot = Held;
		}
	}
	return FPlacement{ Ideal, Spot - Ideal, BoundsAt(Spot) };
}

TOptional<SKKBHudPlanetTag::FLeader> SKKBHudPlanetTag::LeaderOf(const FVector2D& Anchor, const FVector2D& CardTopLeft, const FVector2D& CardSize, const FVector2D& LayerSize,
	const FSKKBHudPlanetTagTuning& Tuning)
{
	const bool bAnchorInLayer = Anchor.X >= 0.0 && Anchor.X <= LayerSize.X && Anchor.Y >= 0.0 && Anchor.Y <= LayerSize.Y;
	if (!bAnchorInLayer || CardTopLeft.Y <= Anchor.Y)
	{
		return {};
	}
	const double EndX = FMath::Clamp(Anchor.X, CardTopLeft.X + Tuning.LeaderEdgeInset, CardTopLeft.X + CardSize.X - Tuning.LeaderEdgeInset);
	return FLeader{ Rounded(Anchor), Rounded(FVector2D(EndX, CardTopLeft.Y)) };
}

bool SKKBHudPlanetTag::CoversShip(const FVector2D& CardTopLeft, const FVector2D& CardSize, const TOptional<FBox2D>& ShipBox)
{
	return ShipBox && OverlapsStrictly(FBox2D(CardTopLeft, CardTopLeft + CardSize), *ShipBox);
}

SKKBHudPlanetTag::FCardState SKKBHudPlanetTag::StepCard(const FCardState& State, const TOptional<FPlacement>& Target, const bool bOverShip, const float DeltaSeconds, const FSKKBHudPlanetTagTuning& Tuning)
{
	const float FadeStep = Tuning.FadeSeconds > 0.f ? DeltaSeconds / Tuning.FadeSeconds : 1.f;
	FCardState Next = State;
	if (!Target)
	{
		Next.Opacity = FMath::Max(State.Opacity - FadeStep, 0.f);
		Next.bHasPosition = Next.Opacity > 0.f;
		return Next;
	}
	const bool bTakeOffsetAtOnce = !State.bHasPosition || Tuning.SmoothingSpeed <= 0.f;
	Next.Offset = bTakeOffsetAtOnce ? Target->Offset : FMath::Vector2DInterpTo(State.Offset, Target->Offset, DeltaSeconds, Tuning.SmoothingSpeed);
	Next.TopLeft = Target->IdealTopLeft + Next.Offset;
	const float ShipDimGoal = bOverShip ? Tuning.OverShipOpacity : 1.f;
	const bool bTakeShipDimAtOnce = !State.bHasPosition || Tuning.OverShipFadeSeconds <= 0.f;
	const float ShipDimPerSecond = (1.f - Tuning.OverShipOpacity) / FMath::Max(Tuning.OverShipFadeSeconds, UE_SMALL_NUMBER);
	Next.ShipDim = bTakeShipDimAtOnce ? ShipDimGoal : FMath::FInterpConstantTo(State.ShipDim, ShipDimGoal, DeltaSeconds, ShipDimPerSecond);
	Next.Opacity = FMath::Min(State.Opacity + FadeStep, 1.f);
	Next.bHasPosition = true;
	return Next;
}
