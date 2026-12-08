#include "UI/Hud/SKKBHudOrderMotion.h"

namespace
{
	float Progress(double TimeS, double From, float Ms)
	{
		if (Ms <= 0.f)
		{
			return TimeS >= From ? 1.f : 0.f;
		}
		return FMath::Clamp(static_cast<float>((TimeS - From) / (Ms / 1000.0)), 0.f, 1.f);
	}

	float Eased(const FSKKBHudOrderStep& Step, double TimeS, double From)
	{
		return SKKBHudOrderMotion::ApplyEase(Step.Ease, Progress(TimeS, From, Step.Ms));
	}

	double Seconds(const FSKKBHudOrderStep& Step)
	{
		return Step.Ms / 1000.0;
	}

	/** Frame height before any delivery: open, hold, collapse. */
	float HeightBeforeDelivery(double TimeS, const FSKKBHudOrderTimeline& Line, const FSKKBHudOrderTuning& Tuning)
	{
		const float Span = Tuning.FullHeight - Tuning.CompactHeight;
		if (TimeS < Line.Pickup)
		{
			return Tuning.CompactHeight;
		}
		if (TimeS < Line.OpenEnd)
		{
			return Tuning.CompactHeight + Span * Eased(Tuning.IssueOpen, TimeS, Line.Pickup);
		}
		if (TimeS < Line.HoldEnd)
		{
			return Tuning.FullHeight;
		}
		return Tuning.FullHeight - Span * Eased(Tuning.Collapse, TimeS, Line.HoldEnd);
	}

	float StickerScaleAt(float Q, const FSKKBHudOrderTuning& Tuning)
	{
		const float MidAt = FMath::Clamp(Tuning.StampMidAt, KINDA_SMALL_NUMBER, 1.f - KINDA_SMALL_NUMBER);
		if (Q <= MidAt)
		{
			return FMath::Lerp(Tuning.StampStartScale, Tuning.StampMidScale, SKKBHudOrderMotion::ApplyEase(Tuning.Stamp.Ease, Q / MidAt));
		}
		return FMath::Lerp(Tuning.StampMidScale, 1.f, SKKBHudOrderMotion::ApplyEase(Tuning.Stamp.Ease, (Q - MidAt) / (1.f - MidAt)));
	}
}

float SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase Ease, float Q)
{
	Q = FMath::Clamp(Q, 0.f, 1.f);
	switch (Ease)
	{
	case ESKKBHudOrderEase::EaseOutCubic:
		return 1.f - FMath::Cube(1.f - Q);
	case ESKKBHudOrderEase::Smoothstep:
		return Q * Q * (3.f - 2.f * Q);
	default:
		return Q;
	}
}

FSKKBHudOrderTimeline SKKBHudOrderMotion::Timeline(const FSKKBHudOrderEvents& Events, const FSKKBHudOrderTuning& Tuning)
{
	FSKKBHudOrderTimeline Line;
	Line.Pickup = Events.PickupAt.Get(0.0);
	Line.OpenEnd = Line.Pickup + Seconds(Tuning.IssueOpen);
	Line.HoldEnd = Line.OpenEnd + Tuning.IssueHoldS;
	Line.CollapseEnd = Line.HoldEnd + Seconds(Tuning.Collapse);
	if (Events.DeliverAt.IsSet())
	{
		Line.Deliver = FMath::Max(Events.DeliverAt.GetValue(), Line.Pickup);
		const bool bHasSum = Events.Sum > 0.f;
		Line.ReopenEnd = *Line.Deliver + Seconds(Tuning.Reopen);
		Line.StampEnd = Line.ReopenEnd + Seconds(Tuning.Stamp);
		Line.HoldSettleEnd = Line.StampEnd + Seconds(Tuning.StampHold);
		Line.SwapEnd = Line.HoldSettleEnd + (bHasSum ? Seconds(Tuning.Swap) : 0.0);
		Line.TransferEnd = Line.SwapEnd + (bHasSum ? Seconds(Tuning.Transfer) : 0.0);
		Line.End = FMath::Max(Line.TransferEnd, Line.SwapEnd + Seconds(Tuning.Collapse));
	}
	return Line;
}

FSKKBHudOrderMotionFrame SKKBHudOrderMotion::Evaluate(double TimeS, const FSKKBHudOrderEvents& Events,
	const FSKKBHudOrderTuning& Tuning, const FSKKBHudOrderSumPath& SumPath)
{
	FSKKBHudOrderMotionFrame Frame;
	Frame.Height = Tuning.CompactHeight;
	Frame.Plate = ESKKBHudOrderPlate::Empty;
	if (!Events.PickupAt.IsSet() || TimeS < Events.PickupAt.GetValue())
	{
		return Frame;
	}

	const FSKKBHudOrderTimeline Line = Timeline(Events, Tuning);
	const bool bDelivered = Line.Deliver.IsSet();
	const float Shrink = bDelivered ? Eased(Tuning.Collapse, TimeS, Line.SwapEnd) : 0.f;

	if (!bDelivered || TimeS < *Line.Deliver)
	{
		Frame.Phase = TimeS < Line.CollapseEnd ? ESKKBHudOrderPhase::Issuing : ESKKBHudOrderPhase::Transporting;
		Frame.Height = HeightBeforeDelivery(TimeS, Line, Tuning);
		Frame.Content = ESKKBHudOrderContent::Cargo;
		Frame.ContentOpacity = Eased(Tuning.IssueOpen, TimeS, Line.Pickup);
		Frame.Plate = ESKKBHudOrderPlate::Transport;
		return Frame;
	}
	if (TimeS >= Line.End)
	{
		return Frame;
	}

	const float Reopen = Eased(Tuning.Reopen, TimeS, *Line.Deliver);
	const float HeightAtDelivery = HeightBeforeDelivery(*Line.Deliver, Line, Tuning);
	Frame.Height = FMath::Lerp(FMath::Lerp(HeightAtDelivery, Tuning.FullHeight, Reopen), Tuning.CompactHeight, Shrink);
	Frame.Phase = TimeS < Line.HoldSettleEnd ? ESKKBHudOrderPhase::Receiving : ESKKBHudOrderPhase::Settling;
	Frame.Content = ESKKBHudOrderContent::Cargo;
	if (TimeS >= Line.SwapEnd)
	{
		// The compact ticket never shows the delivered cargo: it fades out, then the empty content fades in.
		const float Q = Progress(TimeS, Line.SwapEnd, Tuning.Collapse.Ms);
		if (Q < 0.5f)
		{
			Frame.ContentOpacity = 1.f - SKKBHudOrderMotion::ApplyEase(Tuning.Collapse.Ease, Q * 2.f);
		}
		else
		{
			Frame.Content = ESKKBHudOrderContent::Empty;
			Frame.ContentOpacity = SKKBHudOrderMotion::ApplyEase(Tuning.Collapse.Ease, Q * 2.f - 1.f);
		}
	}

	const bool bSticker = TimeS >= Line.ReopenEnd;
	if (bSticker)
	{
		const float Q = Progress(TimeS, Line.ReopenEnd, Tuning.Stamp.Ms);
		Frame.StickerScale = StickerScaleAt(Q, Tuning);
		Frame.StickerOpacity = FMath::Min(1.f, Q * Tuning.StampOpacityRate) * (1.f - Shrink);
	}
	Frame.Plate = Frame.Content == ESKKBHudOrderContent::Empty ? ESKKBHudOrderPlate::Empty
		: bSticker ? ESKKBHudOrderPlate::Delivered : ESKKBHudOrderPlate::Transport;

	if (Events.Sum > 0.f && TimeS >= Line.HoldSettleEnd)
	{
		if (TimeS < Line.SwapEnd)
		{
			const float Q = Progress(TimeS, Line.HoldSettleEnd, Tuning.Swap.Ms);
			Frame.StickerDoneOpacity = 1.f - SKKBHudOrderMotion::ApplyEase(Tuning.Swap.Ease, Q * 2.f);
			Frame.bSumVisible = true;
			Frame.SumPosition = SumPath.Start;
			Frame.SumRotationDeg = SumPath.StartRotationDeg;
			Frame.SumOpacity = SKKBHudOrderMotion::ApplyEase(Tuning.Swap.Ease, Q * 2.f - 1.f);
		}
		else if (TimeS < Line.TransferEnd)
		{
			Frame.StickerDoneOpacity = 0.f;
			const float Q = Progress(TimeS, Line.SwapEnd, Tuning.Transfer.Ms);
			const float K = SKKBHudOrderMotion::ApplyEase(Tuning.Transfer.Ease, Q);
			const float Arc = FMath::Sin(UE_PI * Q);
			Frame.bSumVisible = true;
			Frame.SumPosition = FMath::Lerp(SumPath.Start, SumPath.Target, static_cast<double>(K)) + FVector2D(Tuning.TransferArcX * Arc, 0.0);
			Frame.SumScale = 1.f + Tuning.TransferScaleBump * Arc - Tuning.TransferScaleShrink * Q;
			Frame.SumRotationDeg = FMath::Lerp(SumPath.StartRotationDeg, 0.f, K);
			Frame.SumOpacity = 1.f;
		}
		else
		{
			Frame.StickerDoneOpacity = 0.f;
		}
	}
	return Frame;
}
