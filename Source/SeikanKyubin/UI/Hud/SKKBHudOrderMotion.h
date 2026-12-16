#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "SKKBHudOrderMotion.generated.h"

UENUM(BlueprintType)
enum class ESKKBHudOrderEase : uint8
{
	Linear,
	EaseOutCubic,
	Smoothstep
};

/** One motion step: its length and easing. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudOrderStep
{
	GENERATED_BODY()

	FSKKBHudOrderStep() = default;
	FSKKBHudOrderStep(float InMs, ESKKBHudOrderEase InEase) : Ms(InMs), Ease(InEase) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order", meta = (ClampMin = "0.0", Units = "ms"))
	float Ms = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order")
	ESKKBHudOrderEase Ease = ESKKBHudOrderEase::Linear;
};

/** The ORDER ticket's timings. Each step a player must notice takes 250 ms or more, longer than the prototype's `tokens.order.motion`. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBHudOrderTuning
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Pickup")
	FSKKBHudOrderStep IssueOpen = FSKKBHudOrderStep(250.f, ESKKBHudOrderEase::EaseOutCubic);

	/** Seconds the full ticket stays open after a pickup (the prototype holds 1.8). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Pickup", meta = (ClampMin = "0.0", Units = "s"))
	float IssueHoldS = 5.f;

	/** Full to compact; also the delivery's collapse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Pickup")
	FSKKBHudOrderStep Collapse = FSKKBHudOrderStep(250.f, ESKKBHudOrderEase::EaseOutCubic);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep Reopen = FSKKBHudOrderStep(250.f, ESKKBHudOrderEase::EaseOutCubic);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep Stamp = FSKKBHudOrderStep(300.f, ESKKBHudOrderEase::EaseOutCubic);

	/** Sticker scale at the start of the stamp, at StampMidAt, and at the end (1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	float StampStartScale = 1.52f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	float StampMidScale = 0.92f;

	/** Share of the stamp step at which the sticker reaches StampMidScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StampMidAt = 0.65f;

	/** The sticker's opacity rises by this many full opacities per stamp step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	float StampOpacityRate = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep StampHold = FSKKBHudOrderStep(1000.f, ESKKBHudOrderEase::Linear);

	/** The sticker's text fades out (first half), then the calc line fades in (second half). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep Swap = FSKKBHudOrderStep(300.f, ESKKBHudOrderEase::EaseOutCubic);

	/** The calc line, base points ×scale, stays this long. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep CalcHold = FSKKBHudOrderStep(700.f, ESKKBHudOrderEase::Linear);

	/** The calc line goes and the sum counts up from 0, at the pace of the settled combo's count. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep CountUp = FSKKBHudOrderStep(400.f, ESKKBHudOrderEase::EaseOutCubic);

	/** The full sum stays this long before it flies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep SumHold = FSKKBHudOrderStep(500.f, ESKKBHudOrderEase::Linear);

	/** The sum flies to the score. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	FSKKBHudOrderStep Transfer = FSKKBHudOrderStep(450.f, ESKKBHudOrderEase::Smoothstep);

	/** Sideways arc of the flight in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	float TransferArcX = 38.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	float TransferScaleBump = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Order|Delivery")
	float TransferScaleShrink = 0.42f;
};

/** Where the settlement sum starts and lands, in stage units from the bottom-left corner of the card (up is negative). */
struct SEIKANKYUBIN_API FSKKBHudOrderSumPath
{
	FVector2D Start = FVector2D::ZeroVector;
	FVector2D Target = FVector2D::ZeroVector;
	/** The sum's turn at the start, degrees; it ends upright. */
	float StartRotationDeg = 0.f;
};

/** When the sequence's moments happened, on the widget's own clock in seconds. */
struct SEIKANKYUBIN_API FSKKBHudOrderEvents
{
	TOptional<double> PickupAt;
	TOptional<double> DeliverAt;
	/** Points shown on the sticker after the swap; 0 skips swap and transfer. */
	float Sum = 0.f;
};

enum class ESKKBHudOrderPhase : uint8
{
	Empty,
	Issuing,
	Transporting,
	Receiving,
	Settling
};

enum class ESKKBHudOrderContent : uint8
{
	Empty,
	Cargo
};

enum class ESKKBHudOrderPlate : uint8
{
	Transport,
	Delivered,
	Empty
};

/** What the ticket draws at one moment. */
struct SEIKANKYUBIN_API FSKKBHudOrderMotionFrame
{
	ESKKBHudOrderPhase Phase = ESKKBHudOrderPhase::Empty;
	/** How much of the lower section shows: 0 is the compact ticket, 1 the full one. */
	float Openness = 0.f;
	ESKKBHudOrderContent Content = ESKKBHudOrderContent::Empty;
	float ContentOpacity = 1.f;
	ESKKBHudOrderPlate Plate = ESKKBHudOrderPlate::Empty;
	float StickerOpacity = 0.f;
	float StickerScale = 1.f;
	/** The sticker's 納品完了 text. */
	float StickerDoneOpacity = 1.f;
	/** The calc line sits where the sum starts, turned with it. */
	float CalcOpacity = 0.f;
	bool bSumVisible = false;
	/** From the bottom-left corner of the card. */
	FVector2D SumPosition = FVector2D::ZeroVector;
	float SumScale = 1.f;
	float SumRotationDeg = 0.f;
	/** The share of the sum shown, counting from 0 to 1. */
	float SumShare01 = 0.f;
};

/** The boundaries of the sequence in seconds; the delivery ones are unset without a delivery. */
struct SEIKANKYUBIN_API FSKKBHudOrderTimeline
{
	double Pickup = 0.0;
	double OpenEnd = 0.0;
	double HoldEnd = 0.0;
	double CollapseEnd = 0.0;
	TOptional<double> Deliver;
	double ReopenEnd = 0.0;
	double StampEnd = 0.0;
	/** Receiving ends, settling starts. */
	double HoldSettleEnd = 0.0;
	/** The calc line is in. */
	double CalcInEnd = 0.0;
	double CalcHoldEnd = 0.0;
	/** The sum has counted up. */
	double CountEnd = 0.0;
	/** The sum starts to fly and the ticket to collapse. */
	double TransferStart = 0.0;
	double TransferEnd = 0.0;
	/** The ticket is back to the empty compact one. */
	double End = 0.0;
};

namespace SKKBHudOrderMotion
{
	/** The prototype's orderMotion.js `orderFrame` for the orderB design, as a pure function of the clock; no particles. */
	SEIKANKYUBIN_API FSKKBHudOrderMotionFrame Evaluate(double TimeS, const FSKKBHudOrderEvents& Events,
		const FSKKBHudOrderTuning& Tuning, const FSKKBHudOrderSumPath& SumPath);

	/** Needs Events.PickupAt. */
	SEIKANKYUBIN_API FSKKBHudOrderTimeline Timeline(const FSKKBHudOrderEvents& Events, const FSKKBHudOrderTuning& Tuning);

	/** True from a delivery until its sequence ends; a new pickup waits for it. */
	SEIKANKYUBIN_API bool IsDeliveryPlaying(double TimeS, const FSKKBHudOrderEvents& Events, const FSKKBHudOrderTuning& Tuning);

	SEIKANKYUBIN_API float ApplyEase(ESKKBHudOrderEase Ease, float Q);
}
