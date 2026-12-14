#pragma once

#include "CoreMinimal.h"

/**
 * The scalar maths the exhaust shape shares with its materials.
 */
namespace SKKBExhaustMath
{
	/**
	 * The GPU's smoothstep, also defined when E0 > E1 (the prototype relies on reversed edges, candidateH.js:304):
	 * T = clamp((X - E0) / (E1 - E0), 0, 1); T * T * (3 - 2T). The exhaust materials' .ush (Task 6) carries the
	 * same formula; the CPU and the shader must not drift apart.
	 */
	inline double Smoothstep(const double E0, const double E1, const double X)
	{
		const double T = FMath::Clamp((X - E0) / (E1 - E0), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}
}
