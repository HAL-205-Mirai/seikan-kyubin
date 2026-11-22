#pragma once

#include "CoreMinimal.h"
#include "Math/Interval.h"

class AActor;
class UWorld;

/** Where the stellar bodies are and will be: the paths a cargo field or an asteroid belt keeps clear of. */
namespace StellarBodyPaths
{
	/**
	 * Points a body passes through: samples of its whole orbit while it moves, else only where it is. The samples run in
	 * 64 phases, so a path is at most 64 points.
	 */
	SEIKANKYUBIN_API TArray<FVector> SampleBodyPath(const AActor& Body);

	/**
	 * The distances from the centre that each moving planet or star passes through, grown by its radius and
	 * ClearanceCm. A still body round a moving centre sweeps distances too, since the centre itself moves; a still body
	 * round a still centre is left to the caller's obstacles unless bIncludeStillBodies is set, which adds
	 * [d - R - ClearanceCm, d + R + ClearanceCm] for it (a belt that turns round its centre meets it at its distance).
	 */
	SEIKANKYUBIN_API TArray<TInterval<double>> GatherSweptRadii(const UWorld& World, const AActor* CentreActor,
		const TArray<FVector>& CentrePath, double ClearanceCm, bool bIncludeStillBodies);
}
