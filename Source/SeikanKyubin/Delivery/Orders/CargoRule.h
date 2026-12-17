#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CargoRule.generated.h"

class UTexture2D;

/** Whether a delivered order met its cargo's rule. */
UENUM()
enum class ECargoRuleResult : uint8
{
	NoRule,
	Achieved,
	Failed,
};

/** The words every rule's cargo shows; empty fields keep the HUD's own. */
USTRUCT(BlueprintType)
struct FCargoRuleHud
{
	GENERATED_BODY()

	/** The condition text; {0} is the rule's own number: the threshold speed or the seconds left. */
	UPROPERTY(EditAnywhere)
	FText TitleFormat;

	/** The score line's word before the cargo name; empty keeps 納品. */
	UPROPERTY(EditAnywhere)
	FText DeliveryScoreLabel;

	/** The MISSION bar's row icon beside the condition text; empty keeps the bar's own. */
	UPROPERTY(EditAnywhere)
	TObjectPtr<UTexture2D> Icon;

	/** Replaces the shared special-order start toast; {0} is the rule's required count. Empty keeps the shared one. */
	UPROPERTY(EditAnywhere)
	FText StartToastText;

	/** Shown once, at the first hint flash. Empty shows none. */
	UPROPERTY(EditAnywhere)
	FText HintToastText;

	/** Shown at once when the rule's requirement is met. Empty shows none. */
	UPROPERTY(EditAnywhere)
	FText ReadyToastText;

	/** Seconds without progress before the hint flash; 0 means no hint. */
	UPROPERTY(EditAnywhere, meta=(ClampMin=0, Units="s"))
	float HintRepeatSeconds = 0.f;
};

/** The state of a cargo's requirement, as the rule hands it to the HUD. */
struct FHudSpeedRequirement
{
	bool bFailed = false;
	/** Seconds left before the failure while the ship is judged under the threshold; unset otherwise. */
	TOptional<float> GraceLeftS;
	/** Seconds left of a time limit; unset for a rule without one. */
	TOptional<float> TimeLeftS;
	/** The time limit's length. */
	float TimeLimitS = 0.f;
	/** The finished condition text. */
	FText TitleText;
};

/**
 * A requirement the cargo puts on its carrier, e.g. keep a speed. Each order runs its own copy of the cargo type's
 * template. A rule records whether it was met and never cancels the order; only a rule whose CanDeliver is false
 * blocks the delivery.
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

	/** The carrier touched something; a rule that does not care ignores it. */
	virtual void NotifyContact() {}

	/** A normal cargo reached a planet; a rule that does not care ignores it. */
	virtual void NotifyCargoReceived() {}

	/** False hides the destination and keeps the order from being delivered. */
	virtual bool CanDeliver() const { return true; }

	virtual bool HasFailed() const PURE_VIRTUAL(UCargoRule::HasFailed, return false;);

	/** What the HUD shows of this rule while its cargo is carried. */
	virtual FHudSpeedRequirement HudRequirement() const PURE_VIRTUAL(UCargoRule::HudRequirement, return FHudSpeedRequirement(););

	UPROPERTY(EditAnywhere, Category="Hud")
	FCargoRuleHud Hud;
};
