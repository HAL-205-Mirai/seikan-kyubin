#include "UI/Hud/SKKBHudWaypointFrame.h"

namespace
{
	FVector2D RoundToWholeUnits(const FVector2D& Point)
	{
		return FVector2D(FMath::RoundToDouble(Point.X), FMath::RoundToDouble(Point.Y));
	}

	FVector2D PlanetTopOf(const FSKKBHudWaypointTarget& Target)
	{
		return FVector2D(Target.Centre.X, Target.Centre.Y - Target.Radius);
	}

	constexpr double RingStep = 12.0;
	constexpr double RingAngleStepDeg = 30.0;
	constexpr double EdgeSlideStep = 8.0;

	FMargin ScaledReservedBox(const FSKKBHudWaypointTuning& Tuning, float Scale)
	{
		const FMargin& Box = Tuning.ReservedBox;
		return FMargin(Box.Left * Scale, Box.Top * Scale, Box.Right * Scale, Box.Bottom * Scale);
	}

	/** The rectangle the marker centre stays in so that the reserved box keeps the screen margin; whole units, so a rounded place on its border stays inside. */
	FBox2D InsetRectOf(const FVector2D& LayerSize, const FSKKBHudWaypointTuning& Tuning, float Scale = 1.f)
	{
		const FMargin Box = ScaledReservedBox(Tuning, Scale);
		return FBox2D(FVector2D(FMath::CeilToDouble(Tuning.ScreenMargin + Box.Left), FMath::CeilToDouble(Tuning.ScreenMargin + Box.Top)),
			FVector2D(FMath::FloorToDouble(LayerSize.X - Tuning.ScreenMargin - Box.Right), FMath::FloorToDouble(LayerSize.Y - Tuning.ScreenMargin - Box.Bottom)));
	}

	FVector2D ClampIntoRect(const FVector2D& Point, const FBox2D& Rect)
	{
		return FVector2D(FMath::Clamp(Point.X, Rect.Min.X, Rect.Max.X), FMath::Clamp(Point.Y, Rect.Min.Y, Rect.Max.Y));
	}

	/** Where a marker may stand: inside the inset rectangle with its reserved box clear of the HUD panels. */
	struct FFreeSpace
	{
		FBox2D Inset;
		FMargin ReservedBox;
		TConstArrayView<FBox2D> AvoidRects;

		bool IsFree(const FVector2D& Centre) const
		{
			if (!Inset.IsInsideOrOn(Centre))
			{
				return false;
			}
			const FBox2D Reserved(Centre - FVector2D(ReservedBox.Left, ReservedBox.Top), Centre + FVector2D(ReservedBox.Right, ReservedBox.Bottom));
			return !AvoidRects.ContainsByPredicate([&Reserved](const FBox2D& Rect) { return Reserved.Intersect(Rect); });
		}
	};

	/** The free place nearest to Ideal on rings around it, each clamped into the inset rectangle; Ideal when none is free. */
	FVector2D NearestFreePlaceAround(const FVector2D& Ideal, const FFreeSpace& Space, float SearchRadius)
	{
		if (Space.IsFree(Ideal))
		{
			return Ideal;
		}
		FVector2D Nearest = Ideal;
		double NearestDistance = TNumericLimits<double>::Max();
		for (double Ring = RingStep; Ring <= SearchRadius; Ring += RingStep)
		{
			for (double AngleDeg = 0.0; AngleDeg < 360.0; AngleDeg += RingAngleStepDeg)
			{
				const double AngleRad = FMath::DegreesToRadians(AngleDeg);
				const FVector2D Candidate = RoundToWholeUnits(ClampIntoRect(Ideal + FVector2D(FMath::Cos(AngleRad), FMath::Sin(AngleRad)) * Ring, Space.Inset));
				const double Distance = FVector2D::Distance(Candidate, Ideal);
				if (Distance < NearestDistance && Space.IsFree(Candidate))
				{
					Nearest = Candidate;
					NearestDistance = Distance;
				}
			}
		}
		return Nearest;
	}

	/** The free place nearest to Place along the edge it stands on; Place when none is free. */
	FVector2D NearestFreePlaceAlongEdge(const FVector2D& Place, const FFreeSpace& Space)
	{
		if (Space.IsFree(Place))
		{
			return Place;
		}
		const int32 SlideAxis = (Place.X <= Space.Inset.Min.X || Place.X >= Space.Inset.Max.X) ? 1 : 0;
		FVector2D Nearest = Place;
		double NearestDistance = TNumericLimits<double>::Max();
		for (double Along = Space.Inset.Min[SlideAxis]; Along < Space.Inset.Max[SlideAxis] + EdgeSlideStep; Along += EdgeSlideStep)
		{
			FVector2D Candidate = Place;
			Candidate[SlideAxis] = FMath::Min(Along, Space.Inset.Max[SlideAxis]);
			Candidate = RoundToWholeUnits(Candidate);
			const double Distance = FVector2D::Distance(Candidate, Place);
			if (Distance < NearestDistance && Space.IsFree(Candidate))
			{
				Nearest = Candidate;
				NearestDistance = Distance;
			}
		}
		return Nearest;
	}

	/** A marker moved far from its place above the planet points at the planet instead of drawing a leader line. */
	TOptional<float> ArrowIfDisplaced(const FSKKBHudWaypointTarget& Target, const FVector2D& MarkerCentre, const FSKKBHudWaypointTuning& Tuning, float Scale)
	{
		const FVector2D PlaceAbove(Target.Centre.X, Target.Centre.Y - Target.Radius - Tuning.Lift * Scale);
		if (FVector2D::Distance(MarkerCentre, PlaceAbove) <= Tuning.AvoidArrowOffset)
		{
			return {};
		}
		const FVector2D ToTarget = Target.Centre - MarkerCentre;
		return FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X));
	}

	/** A target that may merge, with the marker centre it would have alone. */
	struct FPlacedTarget
	{
		const FSKKBHudWaypointTarget* Target = nullptr;
		FVector2D MarkerCentre = FVector2D::ZeroVector;
		ESKKBHudWaypointRange Range = ESKKBHudWaypointRange::Ignore;
		TOptional<float> ArrowAngleDeg;
	};

	/** Single-link groups: a target joins a group when it is closer than MergeRadius to any member. */
	TArray<TArray<int32>> GroupByProximity(TConstArrayView<FPlacedTarget> LongTargets, float MergeRadius)
	{
		TArray<int32> GroupOf;
		GroupOf.Init(INDEX_NONE, LongTargets.Num());
		TArray<TArray<int32>> Groups;
		for (int32 Seed = 0; Seed < LongTargets.Num(); ++Seed)
		{
			if (GroupOf[Seed] != INDEX_NONE)
			{
				continue;
			}
			const int32 GroupIndex = Groups.Num();
			TArray<int32>& Group = Groups.AddDefaulted_GetRef();
			GroupOf[Seed] = GroupIndex;
			Group.Add(Seed);
			for (int32 Next = 0; Next < Group.Num(); ++Next)
			{
				for (int32 Other = 0; Other < LongTargets.Num(); ++Other)
				{
					if (GroupOf[Other] == INDEX_NONE
						&& FVector2D::Distance(LongTargets[Group[Next]].MarkerCentre, LongTargets[Other].MarkerCentre) < MergeRadius)
					{
						GroupOf[Other] = GroupIndex;
						Group.Add(Other);
					}
				}
			}
		}
		return Groups;
	}

	FSKKBHudWaypointMarker MarkerOfLongGroup(TConstArrayView<FPlacedTarget> LongTargets, const TArray<int32>& Group)
	{
		const FPlacedTarget* Lowest = &LongTargets[Group[0]];
		FVector2D Sum = FVector2D::ZeroVector;
		for (const int32 Index : Group)
		{
			Sum += LongTargets[Index].MarkerCentre;
			if (LongTargets[Index].Target->Id < Lowest->Target->Id)
			{
				Lowest = &LongTargets[Index];
			}
		}

		FSKKBHudWaypointMarker Marker;
		Marker.Key = { Lowest->Target->Id, true, Group.Num() > 1 };
		Marker.Kind = Lowest->Target->Kind;
		Marker.Range = ESKKBHudWaypointRange::Long;
		Marker.Centre = RoundToWholeUnits(Sum / Group.Num());
		if (Group.Num() > 1)
		{
			Marker.Number = FString::Printf(TEXT("×%d"), Group.Num());
		}
		else
		{
			Marker.ArrowAngleDeg = Lowest->ArrowAngleDeg;
		}
		Marker.Icon = Lowest->Target->Icon;
		return Marker;
	}

	/** A group of one is a plain edge marker; its key matches the one it has on screen, so crossing the screen border does not fade it in again. */
	FSKKBHudWaypointMarker MarkerOfEdgeGroup(TConstArrayView<FPlacedTarget> EdgeTargets, const TArray<int32>& Group)
	{
		const FPlacedTarget* Lowest = &EdgeTargets[Group[0]];
		const FPlacedTarget* Nearest = Lowest;
		FVector2D CentreSum = FVector2D::ZeroVector;
		FVector2D DirectionSum = FVector2D::ZeroVector;
		for (const int32 Index : Group)
		{
			const FPlacedTarget& Member = EdgeTargets[Index];
			CentreSum += Member.MarkerCentre;
			DirectionSum += Member.Target->EdgeDirection;
			if (Member.Target->Id < Lowest->Target->Id)
			{
				Lowest = &Member;
			}
			if (Member.Target->DistanceM < Nearest->Target->DistanceM)
			{
				Nearest = &Member;
			}
		}

		const bool bMerged = Group.Num() > 1;
		const FVector2D Direction = DirectionSum.IsNearlyZero() ? EdgeTargets[Group[0]].Target->EdgeDirection : DirectionSum;
		FSKKBHudWaypointMarker Marker;
		Marker.Key = { Lowest->Target->Id, !bMerged && Nearest->Range == ESKKBHudWaypointRange::Long, bMerged };
		Marker.Kind = Lowest->Target->Kind;
		Marker.Range = Nearest->Range;
		Marker.Icon = Lowest->Target->Icon;
		Marker.Centre = RoundToWholeUnits(CentreSum / Group.Num());
		Marker.ArrowAngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
		if (bMerged)
		{
			Marker.Number = FString::Printf(TEXT("×%d"), Group.Num());
		}
		else if (Marker.Range == ESKKBHudWaypointRange::Mid)
		{
			SKKBHudWaypoint::FormatDistance(Nearest->Target->DistanceM, Marker.Number, Marker.Unit);
		}
		return Marker;
	}
}

ESKKBHudWaypointRange SKKBHudWaypoint::RangeOf(float DistanceM, const FSKKBHudWaypointBands& Bands)
{
	if (DistanceM < Bands.CloseM)
	{
		return ESKKBHudWaypointRange::Close;
	}
	if (DistanceM < Bands.MidM)
	{
		return ESKKBHudWaypointRange::Mid;
	}
	return DistanceM < Bands.LongM ? ESKKBHudWaypointRange::Long : ESKKBHudWaypointRange::Ignore;
}

void SKKBHudWaypoint::FormatDistance(float DistanceM, FString& OutNumber, FString& OutUnit)
{
	const int32 WholeMetres = FMath::Max(0, FMath::RoundToInt(DistanceM));
	if (WholeMetres < 1000)
	{
		OutNumber = FString::FromInt(WholeMetres);
		OutUnit = TEXT("m");
	}
	else
	{
		OutNumber = FString::Printf(TEXT("%.1f"), WholeMetres / 1000.0);
		OutUnit = TEXT("km");
	}
}

float SKKBHudWaypoint::ScaleOf(float DistanceM, const FSKKBHudWaypointBands& Bands, const FSKKBHudWaypointTuning& Tuning)
{
	if (DistanceM >= Bands.CloseM)
	{
		return 1.f;
	}
	return FMath::Clamp(Bands.CloseM / FMath::Max(DistanceM, UE_KINDA_SMALL_NUMBER), 1.f, Tuning.CloseMaxScale);
}

FVector2D SKKBHudWaypoint::PlaceAbovePlanet(const FVector2D& PlanetCentre, float PlanetRadius, const FVector2D& LayerSize, const FSKKBHudWaypointTuning& Tuning, float Scale)
{
	return RoundToWholeUnits(ClampIntoRect(FVector2D(PlanetCentre.X, PlanetCentre.Y - PlanetRadius - Tuning.Lift * Scale), InsetRectOf(LayerSize, Tuning, Scale)));
}

FVector2D SKKBHudWaypoint::EdgeDirectionOfView(const FVector& ViewPos)
{
	const FVector2D Direction(ViewPos.Y, -ViewPos.Z);
	return Direction.IsNearlyZero() ? FVector2D(0.0, 1.0) : Direction.GetSafeNormal();
}

bool SKKBHudWaypoint::IsDeeperThanSphere(const FVector& ViewPos, double RadiusCm, double NearClipCm)
{
	return ViewPos.X > RadiusCm + NearClipCm;
}

FVector2D SKKBHudWaypoint::IconCentrePivot(const FMargin& ReservedBox)
{
	const float Width = FMath::Max(ReservedBox.Left + ReservedBox.Right, 1.f);
	const float Height = FMath::Max(ReservedBox.Top + ReservedBox.Bottom, 1.f);
	return FVector2D(ReservedBox.Left / Width, ReservedBox.Top / Height);
}

FVector2D SKKBHudWaypoint::EdgePlace(const FVector2D& Direction, const FVector2D& LayerSize, const FSKKBHudWaypointTuning& Tuning)
{
	const FBox2D Inset = InsetRectOf(LayerSize, Tuning);
	const FVector2D LayerCentre = LayerSize * 0.5;
	const auto DistanceToSide = [](double From, double Step, double SideMin, double SideMax)
	{
		if (Step > 0.0)
		{
			return (SideMax - From) / Step;
		}
		return Step < 0.0 ? (SideMin - From) / Step : TNumericLimits<double>::Max();
	};
	const double Along = FMath::Min(DistanceToSide(LayerCentre.X, Direction.X, Inset.Min.X, Inset.Max.X), DistanceToSide(LayerCentre.Y, Direction.Y, Inset.Min.Y, Inset.Max.Y));
	return RoundToWholeUnits(LayerCentre + Direction * Along);
}

FVector2D SKKBHudWaypoint::ArrowOffset(float AngleDeg, const FVector2D& HalfSize, const FVector2D& Centre)
{
	const double AngleRad = FMath::DegreesToRadians(AngleDeg);
	const FVector2D Direction(FMath::Cos(AngleRad), FMath::Sin(AngleRad));
	const double Reach = FMath::Min(HalfSize.X / FMath::Abs(Direction.X), HalfSize.Y / FMath::Abs(Direction.Y));
	return Centre + Direction * Reach;
}

TOptional<FSKKBHudWaypointLine> SKKBHudWaypoint::LeaderLine(const FVector2D& MarkerCentre, const FVector2D& PlanetTop, const FSKKBHudWaypointTuning& Tuning, float Scale)
{
	const double LineStart = Tuning.LineStart * Scale;
	const FVector2D ToTop = PlanetTop - MarkerCentre;
	const double Distance = ToTop.Size();
	if (Distance <= 0.0)
	{
		return {};
	}
	const double EndOffset = FMath::Min<double>(Distance - Tuning.LineEnd, Tuning.LineMax);
	if (EndOffset - LineStart < 2.0)
	{
		return {};
	}
	const FVector2D Direction = ToTop / Distance;
	return FSKKBHudWaypointLine{ MarkerCentre + Direction * LineStart, MarkerCentre + Direction * EndOffset };
}

TArray<FSKKBHudWaypointMarker> SKKBHudWaypoint::Build(TConstArrayView<FSKKBHudWaypointTarget> Targets, const FVector2D& LayerSize, const FSKKBHudWaypointBands& Bands, const FSKKBHudWaypointTuning& Tuning, TConstArrayView<FBox2D> AvoidRects)
{
	TArray<FSKKBHudWaypointMarker> Markers;
	TArray<FPlacedTarget> LongTargets;
	TArray<FPlacedTarget> EdgeTargets;
	const FFreeSpace EdgeSpace{ InsetRectOf(LayerSize, Tuning), Tuning.ReservedBox, AvoidRects };
	for (const FSKKBHudWaypointTarget& Target : Targets)
	{
		const ESKKBHudWaypointRange Range = RangeOf(Target.DistanceM, Bands);
		if (Range == ESKKBHudWaypointRange::Ignore)
		{
			continue;
		}
		if (Target.bOffScreen)
		{
			EdgeTargets.Add({ &Target, NearestFreePlaceAlongEdge(EdgePlace(Target.EdgeDirection, LayerSize, Tuning), EdgeSpace), Range });
			continue;
		}
		const float Scale = ScaleOf(Target.DistanceM, Bands, Tuning);
		TArray<FBox2D> PanelsAndTarget(AvoidRects);
		PanelsAndTarget.Add(FBox2D(Target.Centre - FVector2D(Target.Radius), Target.Centre + FVector2D(Target.Radius)));
		const FFreeSpace Space{ InsetRectOf(LayerSize, Tuning, Scale), ScaledReservedBox(Tuning, Scale), PanelsAndTarget };
		const FVector2D Centre = NearestFreePlaceAround(PlaceAbovePlanet(Target.Centre, Target.Radius, LayerSize, Tuning, Scale), Space, Tuning.AvoidSearchRadius);
		const TOptional<float> ArrowAngleDeg = ArrowIfDisplaced(Target, Centre, Tuning, Scale);
		if (Range == ESKKBHudWaypointRange::Long)
		{
			LongTargets.Add({ &Target, Centre, Range, ArrowAngleDeg });
			continue;
		}

		FSKKBHudWaypointMarker& Marker = Markers.AddDefaulted_GetRef();
		Marker.Key = { Target.Id, false, false };
		Marker.Kind = Target.Kind;
		Marker.Range = Range;
		Marker.Centre = Centre;
		Marker.Scale = Scale;
		Marker.ArrowAngleDeg = ArrowAngleDeg;
		Marker.Icon = Target.Icon;
		if (!ArrowAngleDeg)
		{
			Marker.LineTo = PlanetTopOf(Target);
			Marker.Line = LeaderLine(Centre, *Marker.LineTo, Tuning, Scale);
		}
		if (Range == ESKKBHudWaypointRange::Mid)
		{
			FormatDistance(Target.DistanceM, Marker.Number, Marker.Unit);
		}
	}

	for (const TArray<int32>& Group : GroupByProximity(LongTargets, Tuning.MergeRadius))
	{
		Markers.Add(MarkerOfLongGroup(LongTargets, Group));
	}
	for (const TArray<int32>& Group : GroupByProximity(EdgeTargets, Tuning.MergeRadius))
	{
		Markers.Add(MarkerOfEdgeGroup(EdgeTargets, Group));
	}

	Markers.Sort([](const FSKKBHudWaypointMarker& A, const FSKKBHudWaypointMarker& B) { return A.Key.Id < B.Key.Id; });
	return Markers;
}

void FSKKBHudWaypointMotion::Advance(TArray<FSKKBHudWaypointMarker>& Markers, float DeltaSeconds, float Speed, const FSKKBHudWaypointTuning& Tuning)
{
	TMap<FSKKBHudWaypointKey, FPose> Next;
	for (FSKKBHudWaypointMarker& Marker : Markers)
	{
		FPose Pose{ Marker.Centre, Marker.Scale };
		if (const FPose* Previous = PoseByKey.Find(Marker.Key); Previous && Speed > 0.f)
		{
			Pose.Centre = FMath::Vector2DInterpTo(Previous->Centre, Marker.Centre, DeltaSeconds, Speed);
			Pose.Scale = FMath::FInterpTo(Previous->Scale, Marker.Scale, DeltaSeconds, Speed);
		}
		Marker.Centre = Pose.Centre;
		Marker.Scale = Pose.Scale;
		if (Marker.LineTo)
		{
			Marker.Line = SKKBHudWaypoint::LeaderLine(Pose.Centre, *Marker.LineTo, Tuning, Pose.Scale);
		}
		Next.Add(Marker.Key, Pose);
	}
	PoseByKey = MoveTemp(Next);
}

void FSKKBHudWaypointFades::Advance(TConstArrayView<FSKKBHudWaypointKey> ShownKeys, float DeltaSeconds)
{
	TMap<FSKKBHudWaypointKey, float> Next;
	for (const FSKKBHudWaypointKey& Key : ShownKeys)
	{
		const float* Age = AgeByKey.Find(Key);
		Next.Add(Key, Age ? *Age + DeltaSeconds : 0.f);
	}
	AgeByKey = MoveTemp(Next);
}

float FSKKBHudWaypointFades::OpacityOf(const FSKKBHudWaypointKey& Key, float FadeInSeconds) const
{
	const float* Age = AgeByKey.Find(Key);
	if (!Age || FadeInSeconds <= 0.f)
	{
		return 1.f;
	}
	return FMath::Clamp(*Age / FadeInSeconds, 0.f, 1.f);
}
