#include "Ship/SKKBShipAttachPoints.h"

TConstArrayView<FSKKBAttachPointSpec> SKKBAttachPoints::GetTable()
{
	// The ship's attach points. Offsets are metres from the anchor, in the ship's frame: X forward, Y right, Z up.
	// To add a point: add its name to ESKKBAttachPoint, then a row here. To tune one, fly in PIE with
	// skkb.ShowAttachPoints 1 and skkb.NudgeAttachPoint, then paste the row it prints over the old one
	// (Source/SeikanKyubin/Ship/README.md, "Attach points").
	static const FSKKBAttachPointSpec Table[] = {
		// { Point, Parent, Anchor, Offset (m)[, Mirror] },
		// Cargo leaves 0.4 m ahead of the nose, as in the prototype (cargo.spawnOffset 1.4 u: nose at 1 u + 0.4 u).
		{ ESKKBAttachPoint::CargoMuzzle, ESKKBAttachParent::Body, ESKKBAttachAnchor::Nose, FVector(0.4, 0.0, 0.0) },
		// The wings' outer trailing corners, from a PIE probe (#51) with skkb.NudgeAttachPoint: the anchor sits on the
		// model's side, the offset moves back and down to the corner of the wing's tip the trails leave from. The offset
		// is fixed metres measured at ModelRadiusM 2.6; after a size change, re-nudge the row to the new corners.
		{ ESKKBAttachPoint::WingTipRight, ESKKBAttachParent::WingRight, ESKKBAttachAnchor::Right, FVector(-0.4714, 0.0, -0.2977), ESKKBAttachPoint::WingTipLeft },
		{ ESKKBAttachPoint::CargoRing, ESKKBAttachParent::Visual, ESKKBAttachAnchor::Origin, FVector(0.0, 0.0, 0.0) },
		// The engine nozzle's centre (#74): the area-weighted centre of the hull LOD0's M_Thruster polygons, carried
		// through the hull's rest transform in PIE on 2026-11-20. The offset runs from the model's Tail anchor (the
		// rearmost point of the whole model's box) forward and down to the disc's centre. It is fixed metres measured
		// at ModelRadiusM 2.6; after a size change, re-measure it and paste the new row.
		{ ESKKBAttachPoint::ExhaustNozzle, ESKKBAttachParent::Visual, ESKKBAttachAnchor::Tail, FVector(0.071468, 0.0, -0.241803) },
	};
	return Table;
}

const FSKKBAttachPointSpec* SKKBAttachPoints::FindSpec(const ESKKBAttachPoint Point, bool* bOutMirrored)
{
	// A miss must leave a meaningful value behind: callers may read the flag before checking the pointer.
	if (bOutMirrored)
	{
		*bOutMirrored = false;
	}
	if (Point == ESKKBAttachPoint::Count)
	{
		return nullptr;
	}
	for (const FSKKBAttachPointSpec& Row : GetTable())
	{
		if (Row.Point == Point || Row.Mirror == Point)
		{
			if (bOutMirrored)
			{
				*bOutMirrored = Row.Point != Point;
			}
			return &Row;
		}
	}
	return nullptr;
}

ESKKBAttachParent SKKBAttachPoints::GetParent(const ESKKBAttachPoint Point)
{
	bool bMirrored = false;
	const FSKKBAttachPointSpec* Spec = FindSpec(Point, &bMirrored);
	if (!Spec)
	{
		return ESKKBAttachParent::Body;
	}
	// A mirrored point hangs on the other side's wing: the left tip is the right tip's row, mirrored across the hull.
	if (bMirrored)
	{
		if (Spec->Parent == ESKKBAttachParent::WingLeft)
		{
			return ESKKBAttachParent::WingRight;
		}
		if (Spec->Parent == ESKKBAttachParent::WingRight)
		{
			return ESKKBAttachParent::WingLeft;
		}
	}
	return Spec->Parent;
}

FVector SKKBAttachPoints::GetAnchorLocation(const ESKKBAttachAnchor Anchor, const FBox& ModelBox)
{
	if (!ModelBox.IsValid)
	{
		return FVector::ZeroVector;
	}
	switch (Anchor)
	{
	case ESKKBAttachAnchor::Nose:
		return FVector(ModelBox.Max.X, 0.0, 0.0);
	case ESKKBAttachAnchor::Tail:
		return FVector(ModelBox.Min.X, 0.0, 0.0);
	case ESKKBAttachAnchor::Right:
		return FVector(0.0, ModelBox.Max.Y, 0.0);
	case ESKKBAttachAnchor::Left:
		return FVector(0.0, ModelBox.Min.Y, 0.0);
	case ESKKBAttachAnchor::Top:
		return FVector(0.0, 0.0, ModelBox.Max.Z);
	case ESKKBAttachAnchor::Bottom:
		return FVector(0.0, 0.0, ModelBox.Min.Z);
	case ESKKBAttachAnchor::Origin:
	default:
		return FVector::ZeroVector;
	}
}

FName SKKBAttachPoints::GetPointName(const ESKKBAttachPoint Point)
{
	// Built once: GetAttachPoint looks components up by these names, possibly every frame. The first call comes from
	// the ship's class default object, after the module's enums are registered. Only real points get a name: Count
	// and out-of-range values return NAME_None, like FindSpec and GetAttachPoint treat them.
	static const TArray<FName> Names = []()
	{
		TArray<FName> Result;
		const UEnum* Enum = StaticEnum<ESKKBAttachPoint>();
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
		{
			Result.Add(FName(*Enum->GetNameStringByValue(Index)));
		}
		return Result;
	}();
	const int32 Index = static_cast<int32>(Point);
	return Names.IsValidIndex(Index) ? Names[Index] : NAME_None;
}

bool SKKBAttachPoints::FindPointByName(const FString& Name, ESKKBAttachPoint& OutPoint)
{
	for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
	{
		const ESKKBAttachPoint Point = static_cast<ESKKBAttachPoint>(Index);
		if (GetPointName(Point).ToString().Equals(Name, ESearchCase::IgnoreCase))
		{
			OutPoint = Point;
			return true;
		}
	}
	return false;
}

FString SKKBAttachPoints::FormatRow(const FSKKBAttachPointSpec& Spec, const FVector& OffsetM)
{
	// Metres to the micrometre, so pasting a row keeps the values nobody nudged; trailing zeros trimmed down to one
	// decimal, and no negative zero.
	const auto Metres = [](const double Value)
	{
		FString Text = FString::Printf(TEXT("%.6f"), Value);
		while (Text.EndsWith(TEXT("0")) && !Text.EndsWith(TEXT(".0")))
		{
			Text.LeftChopInline(1);
		}
		return Text == TEXT("-0.0") ? FString(TEXT("0.0")) : Text;
	};
	const auto EnumValue = [](const UEnum* Enum, const int64 Value)
	{
		return FString::Printf(TEXT("%s::%s"), *Enum->GetName(), *Enum->GetNameStringByValue(Value));
	};

	const UEnum* PointEnum = StaticEnum<ESKKBAttachPoint>();
	FString Row = FString::Printf(TEXT("{ %s, %s, %s, FVector(%s, %s, %s)"),
		*EnumValue(PointEnum, static_cast<int64>(Spec.Point)),
		*EnumValue(StaticEnum<ESKKBAttachParent>(), static_cast<int64>(Spec.Parent)),
		*EnumValue(StaticEnum<ESKKBAttachAnchor>(), static_cast<int64>(Spec.Anchor)),
		*Metres(OffsetM.X), *Metres(OffsetM.Y), *Metres(OffsetM.Z));
	if (Spec.Mirror != ESKKBAttachPoint::Count)
	{
		Row += FString::Printf(TEXT(", %s"), *EnumValue(PointEnum, static_cast<int64>(Spec.Mirror)));
	}
	return Row + TEXT(" },");
}
