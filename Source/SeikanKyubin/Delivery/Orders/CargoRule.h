#pragma once

#include "CoreMinimal.h"
#include "UI/HudTypes.h"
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

	/** The pickup banner's word, e.g. 特急便開始. */
	UPROPERTY(EditAnywhere)
	FText PickupBannerText;

	/** The failed delivery's banner line, e.g. 特急便：時間切れ！. */
	UPROPERTY(EditAnywhere)
	FText FailedDeliveryBannerText;

	/** Shown before the judging starts; {0} is the rule's own number: the threshold speed or the time limit. */
	UPROPERTY(EditAnywhere)
	FText IntroFormat;

	/** Shown over the bar; {0} is the rule's own number: the threshold speed or the seconds left. */
	UPROPERTY(EditAnywhere)
	FText TitleFormat;

	/** Shown in place of the bar from the failure until the cargo leaves the ship. */
	UPROPERTY(EditAnywhere)
	FText FailedText;

	/** The score line's word before the cargo name; empty keeps 納品. */
	UPROPERTY(EditAnywhere)
	FText DeliveryScoreLabel;

	/** The MISSION bar's row icon beside the condition text; empty keeps the bar's own. */
	UPROPERTY(EditAnywhere)
	TObjectPtr<UTexture2D> Icon;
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

	/** The carrier touched something; a rule that does not care ignores it. */
	virtual void NotifyContact() {}

	virtual bool HasFailed() const PURE_VIRTUAL(UCargoRule::HasFailed, return false;);

	/** The bar this rule shows while its cargo is carried. */
	virtual FHudSpeedRequirement HudRequirement() const PURE_VIRTUAL(UCargoRule::HudRequirement, return FHudSpeedRequirement(););

	/** The style of the pickup banner. */
	virtual EHudBannerKind PickupBannerKind() const { return EHudBannerKind::RulePickup; }

	UPROPERTY(EditAnywhere, Category="Hud")
	FCargoRuleHud Hud;
};
