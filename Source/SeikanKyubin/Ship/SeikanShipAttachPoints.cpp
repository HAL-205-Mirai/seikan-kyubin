#include "Ship/SeikanShipAttachPoints.h"

TConstArrayView<FSeikanAttachPointSpec> SeikanAttachPoints::GetTable()
{
	// The ship's attach points. Offsets are metres from the anchor, in the ship's frame: X forward, Y right, Z up.
	// To add a point: add its name to ESeikanAttachPoint, then a row here. To tune one, fly in PIE with
	// seikan.ShowAttachPoints 1 and seikan.NudgeAttachPoint, then paste the row it prints over the old one
	// (Source/SeikanKyubin/Ship/README.md, "Attach points").
	static const FSeikanAttachPointSpec Table[] = {
		// { Point, Parent, Anchor, Offset (m)[, Mirror] },
		// Cargo leaves 0.4 m ahead of the nose, as in the prototype (cargo.spawnOffset 1.4 u: nose at 1 u + 0.4 u).
		{ ESeikanAttachPoint::CargoMuzzle, ESeikanAttachParent::Body, ESeikanAttachAnchor::Nose, FVector(0.4, 0.0, 0.0) },
		{ ESeikanAttachPoint::WingTipRight, ESeikanAttachParent::Visual, ESeikanAttachAnchor::Right, FVector(0.0, 0.0, 0.0), ESeikanAttachPoint::WingTipLeft },
		{ ESeikanAttachPoint::CargoRing, ESeikanAttachParent::Visual, ESeikanAttachAnchor::Origin, FVector(0.0, 0.0, 0.0) },
	};
	return Table;
}

const FSeikanAttachPointSpec* SeikanAttachPoints::FindSpec(const ESeikanAttachPoint Point, bool* bOutMirrored)
{
	// A miss must leave a meaningful value behind: callers may read the flag before checking the pointer.
	if (bOutMirrored)
	{
		*bOutMirrored = false;
	}
	if (Point == ESeikanAttachPoint::Count)
	{
		return nullptr;
	}
	for (const FSeikanAttachPointSpec& Row : GetTable())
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

FVector SeikanAttachPoints::GetAnchorLocation(const ESeikanAttachAnchor Anchor, const FBox& ModelBox)
{
	if (!ModelBox.IsValid)
	{
		return FVector::ZeroVector;
	}
	switch (Anchor)
	{
	case ESeikanAttachAnchor::Nose:
		return FVector(ModelBox.Max.X, 0.0, 0.0);
	case ESeikanAttachAnchor::Tail:
		return FVector(ModelBox.Min.X, 0.0, 0.0);
	case ESeikanAttachAnchor::Right:
		return FVector(0.0, ModelBox.Max.Y, 0.0);
	case ESeikanAttachAnchor::Left:
		return FVector(0.0, ModelBox.Min.Y, 0.0);
	case ESeikanAttachAnchor::Top:
		return FVector(0.0, 0.0, ModelBox.Max.Z);
	case ESeikanAttachAnchor::Bottom:
		return FVector(0.0, 0.0, ModelBox.Min.Z);
	case ESeikanAttachAnchor::Origin:
	default:
		return FVector::ZeroVector;
	}
}

FName SeikanAttachPoints::GetPointName(const ESeikanAttachPoint Point)
{
	// Built once: GetAttachPoint looks components up by these names, possibly every frame. The first call comes from
	// the ship's class default object, after the module's enums are registered. Only real points get a name: Count
	// and out-of-range values return NAME_None, like FindSpec and GetAttachPoint treat them.
	static const TArray<FName> Names = []()
	{
		TArray<FName> Result;
		const UEnum* Enum = StaticEnum<ESeikanAttachPoint>();
		for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
		{
			Result.Add(FName(*Enum->GetNameStringByValue(Index)));
		}
		return Result;
	}();
	const int32 Index = static_cast<int32>(Point);
	return Names.IsValidIndex(Index) ? Names[Index] : NAME_None;
}

bool SeikanAttachPoints::FindPointByName(const FString& Name, ESeikanAttachPoint& OutPoint)
{
	for (int32 Index = 0; Index < static_cast<int32>(ESeikanAttachPoint::Count); ++Index)
	{
		const ESeikanAttachPoint Point = static_cast<ESeikanAttachPoint>(Index);
		if (GetPointName(Point).ToString().Equals(Name, ESearchCase::IgnoreCase))
		{
			OutPoint = Point;
			return true;
		}
	}
	return false;
}

FString SeikanAttachPoints::FormatRow(const FSeikanAttachPointSpec& Spec, const FVector& OffsetM)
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

	const UEnum* PointEnum = StaticEnum<ESeikanAttachPoint>();
	FString Row = FString::Printf(TEXT("{ %s, %s, %s, FVector(%s, %s, %s)"),
		*EnumValue(PointEnum, static_cast<int64>(Spec.Point)),
		*EnumValue(StaticEnum<ESeikanAttachParent>(), static_cast<int64>(Spec.Parent)),
		*EnumValue(StaticEnum<ESeikanAttachAnchor>(), static_cast<int64>(Spec.Anchor)),
		*Metres(OffsetM.X), *Metres(OffsetM.Y), *Metres(OffsetM.Z));
	if (Spec.Mirror != ESeikanAttachPoint::Count)
	{
		Row += FString::Printf(TEXT(", %s"), *EnumValue(PointEnum, static_cast<int64>(Spec.Mirror)));
	}
	return Row + TEXT(" },");
}
