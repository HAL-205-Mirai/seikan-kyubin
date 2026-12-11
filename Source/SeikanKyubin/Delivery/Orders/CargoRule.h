#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CargoRule.generated.h"

/** Whether a delivered order met its cargo's rule. */
UENUM()
enum class ECargoRuleResult : uint8
{
	NoRule,
	Achieved,
	Failed,
};

/**
 * A requirement the cargo puts on its carrier, e.g. keep a speed. Each order runs its own copy of the cargo type's
 * template. A rule only records whether it was met: it never blocks the delivery or cancels the order.
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class SEIKANKYUBIN_API UCargoRule : public UObject
{
	GENERATED_BODY()

public:
	/** Starts the rule over; called on every pickup of the order. */
	virtual void Begin() PURE_VIRTUAL(UCargoRule::Begin, );

	/** Advances the rule by DeltaS of game time at the carrier's speed; true on the step the rule fails. */
	virtual bool Sample(float SpeedMs, float DeltaS) PURE_VIRTUAL(UCargoRule::Sample, return false;);

	virtual bool HasFailed() const PURE_VIRTUAL(UCargoRule::HasFailed, return false;);
};
