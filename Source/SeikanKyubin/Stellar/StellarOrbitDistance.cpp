#include "Stellar/StellarOrbitDistance.h"

#include "Stellar/StellarOrbitMath.h"

FVector FOrbitCurve::PointAt(double PhaseDeg) const
{
	return OrbitWorld.TransformPosition(StellarOrbitMath::LocalPointAtPhase(SemiMajorAxis, SemiMinorAxis, PhaseDeg));
}

namespace StellarOrbitDistancePrivate
{
	constexpr int32 GridSteps = 72;
	constexpr double GridStepDeg = 360.0 / GridSteps;
	constexpr int32 RefinedMinimaCount = 8;
	constexpr double MinRefineStepDeg = 1e-4;

	double DistanceAt(const FOrbitCurve& A, const FOrbitCurve& B, double PhaseADeg, double PhaseBDeg)
	{
		return FVector::Dist(A.PointAt(PhaseADeg), B.PointAt(PhaseBDeg));
	}

	TArray<FOrbitDistanceResult> GridLocalMinima(const FOrbitCurve& A, const FOrbitCurve& B)
	{
		TArray<double> Distances;
		Distances.SetNumUninitialized(GridSteps * GridSteps);
		for (int32 I = 0; I < GridSteps; ++I)
		{
			for (int32 J = 0; J < GridSteps; ++J)
			{
				Distances[I * GridSteps + J] = DistanceAt(A, B, I * GridStepDeg, J * GridStepDeg);
			}
		}
		const auto At = [&Distances](int32 I, int32 J)
		{
			return Distances[((I + GridSteps) % GridSteps) * GridSteps + (J + GridSteps) % GridSteps];
		};

		TArray<FOrbitDistanceResult> Minima;
		for (int32 I = 0; I < GridSteps; ++I)
		{
			for (int32 J = 0; J < GridSteps; ++J)
			{
				const double Here = At(I, J);
				bool bLocalMinimum = true;
				for (int32 DI = -1; DI <= 1 && bLocalMinimum; ++DI)
				{
					for (int32 DJ = -1; DJ <= 1 && bLocalMinimum; ++DJ)
					{
						bLocalMinimum = At(I + DI, J + DJ) >= Here;
					}
				}
				if (bLocalMinimum)
				{
					Minima.Add({Here, I * GridStepDeg, J * GridStepDeg});
				}
			}
		}
		Minima.Sort([](const FOrbitDistanceResult& L, const FOrbitDistanceResult& R) { return L.MinDistanceCm < R.MinDistanceCm; });
		Minima.SetNum(FMath::Min(Minima.Num(), RefinedMinimaCount));
		return Minima;
	}

	FOrbitDistanceResult RefineByPatternSearch(const FOrbitCurve& A, const FOrbitCurve& B, FOrbitDistanceResult Best)
	{
		double Step = GridStepDeg;
		while (Step >= MinRefineStepDeg)
		{
			FOrbitDistanceResult Candidate = Best;
			for (const FVector2D Offset : {FVector2D(Step, 0), FVector2D(-Step, 0), FVector2D(0, Step), FVector2D(0, -Step)})
			{
				const double PhaseA = Best.PhaseADeg + Offset.X;
				const double PhaseB = Best.PhaseBDeg + Offset.Y;
				const double Distance = DistanceAt(A, B, PhaseA, PhaseB);
				if (Distance < Candidate.MinDistanceCm)
				{
					Candidate = {Distance, PhaseA, PhaseB};
				}
			}
			if (Candidate.MinDistanceCm < Best.MinDistanceCm)
			{
				Best = Candidate;
			}
			else
			{
				Step *= 0.5;
			}
		}
		return Best;
	}
}

FOrbitDistanceResult StellarOrbitDistance::MinimumDistance(const FOrbitCurve& A, const FOrbitCurve& B)
{
	FOrbitDistanceResult Best{TNumericLimits<double>::Max(), 0.0, 0.0};
	for (const FOrbitDistanceResult& Start : StellarOrbitDistancePrivate::GridLocalMinima(A, B))
	{
		const FOrbitDistanceResult Refined = StellarOrbitDistancePrivate::RefineByPatternSearch(A, B, Start);
		if (Refined.MinDistanceCm < Best.MinDistanceCm)
		{
			Best = Refined;
		}
	}
	Best.PhaseADeg = StellarOrbitMath::PhaseAt(Best.PhaseADeg, 0.0, 0.0);
	Best.PhaseBDeg = StellarOrbitMath::PhaseAt(Best.PhaseBDeg, 0.0, 0.0);
	return Best;
}

double StellarOrbitDistance::MinimumDistanceAtPhaseGap(const FOrbitCurve& Curve, double PhaseGapDeg)
{
	using namespace StellarOrbitDistancePrivate;
	const auto GapAt = [&Curve, PhaseGapDeg](double PhaseDeg)
	{
		return FVector::Dist(Curve.PointAt(PhaseDeg), Curve.PointAt(PhaseDeg + PhaseGapDeg));
	};
	double Best = TNumericLimits<double>::Max();
	for (int32 I = 0; I < GridSteps; ++I)
	{
		double PhaseDeg = I * GridStepDeg;
		double Distance = GapAt(PhaseDeg);
		if (GapAt(PhaseDeg - GridStepDeg) < Distance || GapAt(PhaseDeg + GridStepDeg) < Distance) continue;
		double Step = GridStepDeg;
		while (Step >= MinRefineStepDeg)
		{
			const double Lower = GapAt(PhaseDeg - Step);
			const double Upper = GapAt(PhaseDeg + Step);
			if (FMath::Min(Lower, Upper) < Distance)
			{
				PhaseDeg += Lower < Upper ? -Step : Step;
				Distance = FMath::Min(Lower, Upper);
			}
			else
			{
				Step *= 0.5;
			}
		}
		Best = FMath::Min(Best, Distance);
	}
	return Best;
}
