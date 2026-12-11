#include "UI/Hud/SKKBHudDestinationArrowFrame.h"

#include "Delivery/Presentation/DestinationArrowPose.h"

namespace
{
	enum EArrowPoint : int32
	{
		Nose,
		LeftTip,
		RightTip,
		TailCentre,
		KeelTip,
		ArrowPointCount,
	};

	struct FFaceCorners
	{
		ESKKBHudDestinationArrowFace Face;
		int32 Corners[3];
	};

	constexpr FFaceCorners FaceCorners[] = {
		{ ESKKBHudDestinationArrowFace::LeftWing, { Nose, LeftTip, TailCentre } },
		{ ESKKBHudDestinationArrowFace::RightWing, { Nose, TailCentre, RightTip } },
		{ ESKKBHudDestinationArrowFace::Keel, { Nose, TailCentre, KeelTip } },
	};

	struct FRotatedFace
	{
		const FFaceCorners* Corners = nullptr;
		double MeanDepth = 0.0;
	};

	FVector2D LeftNormal(const FVector2D& Direction)
	{
		return FVector2D(-Direction.Y, Direction.X);
	}

	void AppendQuad(TArray<FVector2D>& Triangles, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D)
	{
		Triangles.Append({ A, B, C, A, C, D });
	}

	/** A bevel on the outer side of the corner, plus the mitre tip when it stays within the limit. */
	void AppendJoin(TArray<FVector2D>& Triangles, const FVector2D& Corner, const FVector2D& IncomingDirection, const FVector2D& OutgoingDirection,
		double HalfThickness, double MiterLimit)
	{
		const FVector2D IncomingNormal = LeftNormal(IncomingDirection);
		const FVector2D OutgoingNormal = LeftNormal(OutgoingDirection);
		const double OuterSide = FVector2D::CrossProduct(IncomingDirection, OutgoingDirection) > 0.0 ? -1.0 : 1.0;
		const FVector2D IncomingEdge = Corner + OuterSide * HalfThickness * IncomingNormal;
		const FVector2D OutgoingEdge = Corner + OuterSide * HalfThickness * OutgoingNormal;
		Triangles.Append({ Corner, IncomingEdge, OutgoingEdge });

		const double Denominator = 1.0 + FVector2D::DotProduct(IncomingNormal, OutgoingNormal);
		if (Denominator <= KINDA_SMALL_NUMBER)
		{
			return;
		}
		const FVector2D MiterTip = Corner + OuterSide * HalfThickness * (IncomingNormal + OutgoingNormal) / Denominator;
		if (FVector2D::Distance(MiterTip, Corner) <= MiterLimit * HalfThickness)
		{
			Triangles.Append({ IncomingEdge, MiterTip, OutgoingEdge });
		}
	}

	TArray<FVector2D> BuildOutline(const TStaticArray<FVector2D, 3>& Fill, const FSKKBHudDestinationArrowStroke& Stroke)
	{
		const double HalfThickness = Stroke.LineThickness * 0.5;
		FVector2D EdgeDirections[3];
		TArray<FVector2D> Triangles;
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			const FVector2D& From = Fill[Edge];
			const FVector2D& To = Fill[(Edge + 1) % 3];
			EdgeDirections[Edge] = (To - From).GetSafeNormal();
			const FVector2D Offset = LeftNormal(EdgeDirections[Edge]) * HalfThickness;
			AppendQuad(Triangles, From + Offset, To + Offset, To - Offset, From - Offset);
		}
		for (int32 Corner = 0; Corner < 3; ++Corner)
		{
			AppendJoin(Triangles, Fill[Corner], EdgeDirections[(Corner + 2) % 3], EdgeDirections[Corner], HalfThickness, Stroke.MiterLimit);
		}
		return Triangles;
	}
}

FVector SKKBHudDestinationArrow::TurnedToward(const FVector& Current, const FVector& Target, float InterpSpeed, float DeltaSeconds)
{
	if (InterpSpeed <= 0.f)
	{
		return Target;
	}
	const double PartOfAngle = 1.0 - FMath::Exp(-static_cast<double>(InterpSpeed) * DeltaSeconds);
	return FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Current, Target), PartOfAngle).RotateVector(Current);
}

TArray<FVector> SKKBHudDestinationArrow::Destinations(TConstArrayView<FVector> StopLocations, TConstArrayView<FVector> PlanetLocations)
{
	return StopLocations.IsEmpty() ? TArray<FVector>(PlanetLocations) : TArray<FVector>(StopLocations);
}

TArray<FSKKBHudDestinationArrowFace> SKKBHudDestinationArrow::Build(const FVector& DirectionInCameraSpace, const FSKKBHudDestinationArrowShape& Shape,
	const FSKKBHudDestinationArrowView& View, const FSKKBHudDestinationArrowStroke& Stroke, const FVector2D& SlotSize)
{
	if (DirectionInCameraSpace.IsNearlyZero() || SlotSize.X <= 0.0 || SlotSize.Y <= 0.0)
	{
		return {};
	}

	const FVector ArrowPoints[ArrowPointCount] = {
		FVector(Shape.NoseX, 0.0, 0.0),
		FVector(Shape.TailX, -Shape.WingHalfSpan, Shape.WingLift),
		FVector(Shape.TailX, Shape.WingHalfSpan, Shape.WingLift),
		FVector(Shape.TailX, 0.0, 0.0),
		FVector(Shape.TailX, 0.0, -Shape.KeelDrop),
	};

	const FQuat Rotation = DestinationArrowPose::TiltedArrowRotation(DirectionInCameraSpace, View.ViewElevationDeg);
	const double SlotUnitsPerShapeUnit = View.LengthInSlot * SlotSize.X / (Shape.NoseX - Shape.TailX);
	FVector Rotated[ArrowPointCount];
	FVector2D Projected[ArrowPointCount];
	for (int32 Point = 0; Point < ArrowPointCount; ++Point)
	{
		Rotated[Point] = Rotation.RotateVector(ArrowPoints[Point]);
		const double Perspective = View.PerspectiveDistance / (View.PerspectiveDistance + Rotated[Point].X);
		Projected[Point] = FVector2D(Rotated[Point].Y, -Rotated[Point].Z) * Perspective * SlotUnitsPerShapeUnit + SlotSize * 0.5;
	}

	TArray<FRotatedFace, TInlineAllocator<3>> Order;
	for (const FFaceCorners& Corners : FaceCorners)
	{
		const double MeanDepth = (Rotated[Corners.Corners[0]].X + Rotated[Corners.Corners[1]].X + Rotated[Corners.Corners[2]].X) / 3.0;
		Order.Add({ &Corners, MeanDepth });
	}
	Order.StableSort([](const FRotatedFace& A, const FRotatedFace& B) { return A.MeanDepth > B.MeanDepth; });

	TArray<FSKKBHudDestinationArrowFace> Faces;
	for (const FRotatedFace& Entry : Order)
	{
		FSKKBHudDestinationArrowFace& Face = Faces.AddDefaulted_GetRef();
		Face.Face = Entry.Corners->Face;
		for (int32 Corner = 0; Corner < 3; ++Corner)
		{
			Face.Fill[Corner] = Projected[Entry.Corners->Corners[Corner]];
		}
		Face.Outline = BuildOutline(Face.Fill, Stroke);
	}
	return Faces;
}
