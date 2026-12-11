#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudDestinationArrowFrame.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudDestinationArrowSpec, "SKKB.Hud.DestinationArrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FSKKBHudDestinationArrowShape Shape;
	const FSKKBHudDestinationArrowView View;
	const FSKKBHudDestinationArrowStroke Stroke;
	const FVector2D SlotSize = FVector2D(128.0, 80.0);

	TArray<FSKKBHudDestinationArrowFace> Build(const FVector& Direction) const
	{
		return SKKBHudDestinationArrow::Build(Direction, Shape, View, Stroke, SlotSize);
	}

	/** The nose and the tail centre of the right wing; false when the arrow does not give three faces. */
	bool NoseAndTail(const FVector& Direction, FVector2D& OutNose, FVector2D& OutTail)
	{
		const TArray<FSKKBHudDestinationArrowFace> Faces = Build(Direction);
		if (!TestEqual(TEXT("face count"), Faces.Num(), 3))
		{
			return false;
		}
		const FSKKBHudDestinationArrowFace* Right = Faces.FindByPredicate([](const FSKKBHudDestinationArrowFace& Face) { return Face.Face == ESKKBHudDestinationArrowFace::RightWing; });
		if (!TestNotNull(TEXT("right wing"), Right))
		{
			return false;
		}
		OutNose = Right->Fill[0];
		OutTail = Right->Fill[1];
		return true;
	}

	int32 IndexOf(const TArray<FSKKBHudDestinationArrowFace>& Faces, ESKKBHudDestinationArrowFace Face) const
	{
		return Faces.IndexOfByPredicate([Face](const FSKKBHudDestinationArrowFace& Candidate) { return Candidate.Face == Face; });
	}

	double DistanceToBoundary(const FVector2D& Point, const TStaticArray<FVector2D, 3>& Triangle) const
	{
		double Nearest = TNumericLimits<double>::Max();
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			const FVector2D& From = Triangle[Edge];
			const FVector2D& To = Triangle[(Edge + 1) % 3];
			Nearest = FMath::Min(Nearest, static_cast<double>(FMath::PointDistToSegment(FVector(Point, 0.0), FVector(From, 0.0), FVector(To, 0.0))));
		}
		return Nearest;
	}

	void ExpectOutlineStaysNearFill(const TCHAR* What, const FVector& Direction)
	{
		const double Reach = Stroke.MiterLimit * Stroke.LineThickness * 0.5 + 1.e-3;
		for (const FSKKBHudDestinationArrowFace& Face : Build(Direction))
		{
			TestTrue(*FString::Printf(TEXT("%s: outline is not empty"), What), Face.Outline.Num() > 0);
			TestEqual(*FString::Printf(TEXT("%s: outline is a triangle list"), What), Face.Outline.Num() % 3, 0);
			double Farthest = 0.0;
			bool bFinite = true;
			for (const FVector2D& Point : Face.Outline)
			{
				bFinite &= FMath::IsFinite(Point.X) && FMath::IsFinite(Point.Y);
				Farthest = FMath::Max(Farthest, DistanceToBoundary(Point, Face.Fill));
			}
			TestTrue(*FString::Printf(TEXT("%s: outline is finite"), What), bFinite);
			TestTrue(*FString::Printf(TEXT("%s: outline reach %g is within %g"), What, Farthest, Reach), Farthest <= Reach);
		}
	}

END_DEFINE_SPEC(FSKKBHudDestinationArrowSpec)

void FSKKBHudDestinationArrowSpec::Define()
{
	Describe("the nose on screen", [this]()
	{
		It("is above the tail for a target ahead", [this]()
		{
			FVector2D Nose, Tail;
			if (NoseAndTail(FVector(1.0, 0.0, 0.0), Nose, Tail))
			{
				TestTrue(*FString::Printf(TEXT("nose %s tail %s"), *Nose.ToString(), *Tail.ToString()), Nose.Y < Tail.Y);
			}
		});

		It("is right of the tail for a target on the right", [this]()
		{
			FVector2D Nose, Tail;
			if (NoseAndTail(FVector(0.0, 1.0, 0.0), Nose, Tail))
			{
				TestTrue(*FString::Printf(TEXT("nose %s tail %s"), *Nose.ToString(), *Tail.ToString()), Nose.X > Tail.X);
			}
		});

		It("is below the tail for a target behind", [this]()
		{
			FVector2D Nose, Tail;
			if (NoseAndTail(FVector(-1.0, 0.0, 0.0), Nose, Tail))
			{
				TestTrue(*FString::Printf(TEXT("nose %s tail %s"), *Nose.ToString(), *Tail.ToString()), Nose.Y > Tail.Y);
			}
		});

		It("is above the tail for a target up", [this]()
		{
			FVector2D Nose, Tail;
			if (NoseAndTail(FVector(0.0, 0.0, 1.0), Nose, Tail))
			{
				TestTrue(*FString::Printf(TEXT("nose %s tail %s"), *Nose.ToString(), *Tail.ToString()), Nose.Y < Tail.Y);
			}
		});

		It("is LengthInSlot of the slot width from the tail for a target on the right", [this]()
		{
			FVector2D Nose, Tail;
			if (NoseAndTail(FVector(0.0, 1.0, 0.0), Nose, Tail))
			{
				TestEqual(TEXT("length"), FVector2D::Distance(Nose, Tail), static_cast<double>(View.LengthInSlot) * SlotSize.X, 0.01);
			}
		});
	});

	Describe("the draw order", [this]()
	{
		It("draws the keel before both wings for a target ahead", [this]()
		{
			const TArray<FSKKBHudDestinationArrowFace> Faces = Build(FVector(1.0, 0.0, 0.0));
			if (TestEqual(TEXT("face count"), Faces.Num(), 3))
			{
				const int32 Keel = IndexOf(Faces, ESKKBHudDestinationArrowFace::Keel);
				TestTrue(TEXT("keel before the left wing"), Keel < IndexOf(Faces, ESKKBHudDestinationArrowFace::LeftWing));
				TestTrue(TEXT("keel before the right wing"), Keel < IndexOf(Faces, ESKKBHudDestinationArrowFace::RightWing));
			}
		});
	});

	Describe("no faces", [this]()
	{
		It("are given for a zero direction", [this]()
		{
			TestEqual(TEXT("face count"), Build(FVector::ZeroVector).Num(), 0);
		});

		It("are given for a slot of no size", [this]()
		{
			TestEqual(TEXT("zero slot"), SKKBHudDestinationArrow::Build(FVector(1.0, 0.0, 0.0), Shape, View, Stroke, FVector2D::ZeroVector).Num(), 0);
			TestEqual(TEXT("zero width"), SKKBHudDestinationArrow::Build(FVector(1.0, 0.0, 0.0), Shape, View, Stroke, FVector2D(0.0, 80.0)).Num(), 0);
		});
	});

	Describe("the outline", [this]()
	{
		It("stays within the mitre limit of its face for every direction", [this]()
		{
			ExpectOutlineStaysNearFill(TEXT("ahead"), FVector(1.0, 0.0, 0.0));
			ExpectOutlineStaysNearFill(TEXT("right"), FVector(0.0, 1.0, 0.0));
			ExpectOutlineStaysNearFill(TEXT("behind"), FVector(-1.0, 0.0, 0.0));
			ExpectOutlineStaysNearFill(TEXT("up"), FVector(0.0, 0.0, 1.0));
			ExpectOutlineStaysNearFill(TEXT("down"), FVector(0.0, 0.0, -1.0));
			ExpectOutlineStaysNearFill(TEXT("ahead and up"), FVector(1.0, 0.0, 1.0));
			ExpectOutlineStaysNearFill(TEXT("ahead and right"), FVector(1.0, 1.0, 0.0));
		});

		It("is finite and bounded for a face seen edge-on", [this]()
		{
			// The keel lies in the arrow's XZ plane, so every direction in the camera's XZ plane shows it edge-on.
			const TArray<FSKKBHudDestinationArrowFace> Faces = Build(FVector(0.0, 0.0, 1.0));
			const int32 Keel = IndexOf(Faces, ESKKBHudDestinationArrowFace::Keel);
			if (TestTrue(TEXT("keel exists"), Keel != INDEX_NONE))
			{
				const TStaticArray<FVector2D, 3>& Fill = Faces[Keel].Fill;
				TestTrue(TEXT("keel is collinear on screen"), FMath::Abs(FVector2D::CrossProduct(Fill[1] - Fill[0], Fill[2] - Fill[0])) < 1.e-3);
			}
			ExpectOutlineStaysNearFill(TEXT("edge-on"), FVector(0.0, 0.0, 1.0));
		});
	});

	Describe("the turn toward a new target", [this]()
	{
		const FVector Ahead(1.0, 0.0, 0.0);
		const FVector Right(0.0, 1.0, 0.0);
		const auto AngleDeg = [](const FVector& From, const FVector& To) { return FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(From, To))); };

		It("is the target at once for a speed of zero", [this, Ahead, Right]()
		{
			TestEqual(TEXT("direction"), SKKBHudDestinationArrow::TurnedToward(Ahead, Right, 0.f, 0.016f), Right, 1.e-6);
		});

		It("leaves exp(-speed x time) of the angle", [this, Ahead, Right, AngleDeg]()
		{
			const FVector Turned = SKKBHudDestinationArrow::TurnedToward(Ahead, Right, 8.f, 0.1f);
			TestEqual(TEXT("angle left"), AngleDeg(Turned, Right), 90.0 * FMath::Exp(-0.8), 0.01);
			TestEqual(TEXT("length"), Turned.Size(), 1.0, 1.e-6);
		});

		It("makes progress toward an opposite target", [this, Ahead, AngleDeg]()
		{
			const FVector Turned = SKKBHudDestinationArrow::TurnedToward(Ahead, -Ahead, 8.f, 0.1f);
			TestEqual(TEXT("angle left"), AngleDeg(Turned, -Ahead), 180.0 * FMath::Exp(-0.8), 0.01);
			TestEqual(TEXT("length"), Turned.Size(), 1.0, 1.e-6);
		});

		It("gives the same direction in two half steps as in one step", [this, Ahead, Right]()
		{
			const FVector HalfSteps = SKKBHudDestinationArrow::TurnedToward(SKKBHudDestinationArrow::TurnedToward(Ahead, Right, 8.f, 0.05f), Right, 8.f, 0.05f);
			TestEqual(TEXT("direction"), HalfSteps, SKKBHudDestinationArrow::TurnedToward(Ahead, Right, 8.f, 0.1f), 1.e-6);
		});

		It("stays on the target", [this, Right]()
		{
			TestEqual(TEXT("direction"), SKKBHudDestinationArrow::TurnedToward(Right, Right, 8.f, 0.1f), Right, 1.e-6);
		});
	});

	Describe("the destinations", [this]()
	{
		const TArray<FVector> Stops = { FVector(1.0, 2.0, 3.0) };
		const TArray<FVector> Planets = { FVector(10.0, 0.0, 0.0), FVector(20.0, 0.0, 0.0) };

		It("are the stops when there is any", [this, Stops, Planets]()
		{
			TestTrue(TEXT("stops"), SKKBHudDestinationArrow::Destinations(Stops, Planets) == Stops);
		});

		It("are the planets when there is no stop", [this, Planets]()
		{
			TestTrue(TEXT("planets"), SKKBHudDestinationArrow::Destinations({}, Planets) == Planets);
		});

		It("are none when there is neither", [this]()
		{
			TestEqual(TEXT("count"), SKKBHudDestinationArrow::Destinations({}, {}).Num(), 0);
		});
	});

#if WITH_EDITOR
	It("keeps the nose ahead of and the tail behind the centre in the Details panel", [this]()
	{
		const UScriptStruct* ShapeStruct = FSKKBHudDestinationArrowShape::StaticStruct();
		const FProperty* Nose = ShapeStruct->FindPropertyByName(GET_MEMBER_NAME_CHECKED(FSKKBHudDestinationArrowShape, NoseX));
		const FProperty* Tail = ShapeStruct->FindPropertyByName(GET_MEMBER_NAME_CHECKED(FSKKBHudDestinationArrowShape, TailX));
		if (!TestTrue(TEXT("properties"), Nose && Tail))
		{
			return;
		}
		TestEqual(TEXT("nose minimum"), Nose->GetMetaData(TEXT("ClampMin")), FString(TEXT("1")));
		TestEqual(TEXT("tail maximum"), Tail->GetMetaData(TEXT("ClampMax")), FString(TEXT("-1")));
	});
#endif
}

#endif
