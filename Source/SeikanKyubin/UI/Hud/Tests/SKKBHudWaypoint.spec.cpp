#include "Misc/AutomationTest.h"

#include "Engine/Texture2D.h"
#include "UI/Hud/SKKBHudWaypointFrame.h"
#include "UObject/StrongObjectPtr.h"
#include "UI/Hud/SKKBHudWaypointRanges.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudWaypointSpec, "SKKB.Hud.Waypoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FVector2D LayerSize = FVector2D(1920.0, 1080.0);
	const FSKKBHudWaypointTuning Tuning;
	const FSKKBHudWaypointBands Bands{ 200.f, 2000.f, 6000.f };

	static constexpr float CloseM = 100.f;
	static constexpr float MidM = 500.f;
	static constexpr float LongM = 3000.f;
	static constexpr float FarM = 6000.f;

	/** A planet of radius 0, so its marker centre sits Lift above Centre. */
	FSKKBHudWaypointTarget Target(uint32 Id, double X, double Y, float DistanceM, ESKKBHudWaypointKind Kind = ESKKBHudWaypointKind::Destination) const
	{
		FSKKBHudWaypointTarget Result;
		Result.Id = Id;
		Result.Kind = Kind;
		Result.Centre = FVector2D(X, Y);
		Result.Radius = 0.f;
		Result.DistanceM = DistanceM;
		return Result;
	}

	/** An off-screen target in the direction (X, Y), which need not be a unit vector. */
	FSKKBHudWaypointTarget EdgeTarget(uint32 Id, double X, double Y, float DistanceM, ESKKBHudWaypointKind Kind = ESKKBHudWaypointKind::Destination) const
	{
		FSKKBHudWaypointTarget Result = Target(Id, 0.0, 0.0, DistanceM, Kind);
		Result.bOffScreen = true;
		Result.EdgeDirection = FVector2D(X, Y).GetSafeNormal();
		return Result;
	}

	TArray<FSKKBHudWaypointMarker> Build(const TArray<FSKKBHudWaypointTarget>& Targets, const TArray<FBox2D>& AvoidRects = {}) const
	{
		return SKKBHudWaypoint::Build(Targets, LayerSize, Bands, Tuning, AvoidRects);
	}

	using FAutomationSpecBase::TestEqual;

	bool TestEqual(const TCHAR* What, ESKKBHudWaypointRange Actual, ESKKBHudWaypointRange Expected)
	{
		return TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	bool TestEqual(const TCHAR* What, ESKKBHudWaypointKind Actual, ESKKBHudWaypointKind Expected)
	{
		return TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	/** The key of the one marker the targets give; a default key when the count is wrong. */
	FSKKBHudWaypointKey SoleKey(const TArray<FSKKBHudWaypointTarget>& Targets)
	{
		const TArray<FSKKBHudWaypointMarker> Markers = Build(Targets);
		return TestEqual(TEXT("marker count"), Markers.Num(), 1) ? Markers[0].Key : FSKKBHudWaypointKey();
	}

	FString Merged(int32 Count) const
	{
		return FString::Chr(TCHAR(0x00D7)) + FString::FromInt(Count);
	}

	bool ExpectVector(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected)
	{
		return TestTrue(*FString::Printf(TEXT("%s: %s is %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 1.e-3));
	}

	void ExpectDistance(float DistanceM, const TCHAR* Number, const TCHAR* Unit)
	{
		FString OutNumber;
		FString OutUnit;
		SKKBHudWaypoint::FormatDistance(DistanceM, OutNumber, OutUnit);
		TestEqual(*FString::Printf(TEXT("%g m: number"), DistanceM), OutNumber, FString(Number));
		TestEqual(*FString::Printf(TEXT("%g m: unit"), DistanceM), OutUnit, FString(Unit));
	}

END_DEFINE_SPEC(FSKKBHudWaypointSpec)

void FSKKBHudWaypointSpec::Define()
{
	Describe("the range", [this]()
	{
		It("is Close below the close range and Mid from it", [this]()
		{
			TestEqual(TEXT("just below"), SKKBHudWaypoint::RangeOf(199.9f, Bands), ESKKBHudWaypointRange::Close);
			TestEqual(TEXT("at the threshold"), SKKBHudWaypoint::RangeOf(200.f, Bands), ESKKBHudWaypointRange::Mid);
			TestEqual(TEXT("zero"), SKKBHudWaypoint::RangeOf(0.f, Bands), ESKKBHudWaypointRange::Close);
		});

		It("is Mid below the mid range and Long from it", [this]()
		{
			TestEqual(TEXT("just below"), SKKBHudWaypoint::RangeOf(1999.9f, Bands), ESKKBHudWaypointRange::Mid);
			TestEqual(TEXT("at the threshold"), SKKBHudWaypoint::RangeOf(2000.f, Bands), ESKKBHudWaypointRange::Long);
		});

		It("is Long below the long range and Ignore from it", [this]()
		{
			TestEqual(TEXT("just below"), SKKBHudWaypoint::RangeOf(5999.9f, Bands), ESKKBHudWaypointRange::Long);
			TestEqual(TEXT("at the threshold"), SKKBHudWaypoint::RangeOf(6000.f, Bands), ESKKBHudWaypointRange::Ignore);
			TestEqual(TEXT("far"), SKKBHudWaypoint::RangeOf(50000.f, Bands), ESKKBHudWaypointRange::Ignore);
		});

		It("follows the bands the DataAsset gives", [this]()
		{
			const FSKKBHudWaypointBands Defaults = GetDefault<USKKBHudWaypointRanges>()->GetBands();
			TestEqual(TEXT("close"), Defaults.CloseM, 200.f);
			TestEqual(TEXT("mid"), Defaults.MidM, 1500.f);
			TestEqual(TEXT("long"), Defaults.LongM, 4000.f);
			TestEqual(TEXT("Mid under its band"), SKKBHudWaypoint::RangeOf(1499.f, Defaults), ESKKBHudWaypointRange::Mid);
			TestEqual(TEXT("Long from its band"), SKKBHudWaypoint::RangeOf(1500.f, Defaults), ESKKBHudWaypointRange::Long);
		});
	});

	Describe("the distance text", [this]()
	{
		It("prints whole metres under 1000 m", [this]()
		{
			ExpectDistance(0.f, TEXT("0"), TEXT("m"));
			ExpectDistance(20.4f, TEXT("20"), TEXT("m"));
			ExpectDistance(999.4f, TEXT("999"), TEXT("m"));
		});

		It("rounds to whole metres first, then prints km with one decimal", [this]()
		{
			ExpectDistance(999.6f, TEXT("1.0"), TEXT("km"));
			ExpectDistance(1000.f, TEXT("1.0"), TEXT("km"));
			ExpectDistance(1249.f, TEXT("1.2"), TEXT("km"));
			ExpectDistance(2400.f, TEXT("2.4"), TEXT("km"));
		});
	});

	Describe("the placement", [this]()
	{
		It("lifts the marker above the planet's top", [this]()
		{
			ExpectVector(TEXT("centre y minus radius minus lift"), SKKBHudWaypoint::PlaceAbovePlanet(FVector2D(1340.0, 520.0), 44.f, LayerSize, Tuning), FVector2D(1340.0, 428.0));
		});

		It("rounds to whole units", [this]()
		{
			ExpectVector(TEXT("rounded"), SKKBHudWaypoint::PlaceAbovePlanet(FVector2D(500.4, 520.4), 0.f, LayerSize, Tuning), FVector2D(500.0, 472.0));
		});

		It("keeps the reserved box inside the layer margin", [this]()
		{
			ExpectVector(TEXT("right and bottom"), SKKBHudWaypoint::PlaceAbovePlanet(FVector2D(5000.0, 5000.0), 0.f, LayerSize, Tuning), FVector2D(1848.0, 1008.0));
			ExpectVector(TEXT("left and top"), SKKBHudWaypoint::PlaceAbovePlanet(FVector2D(-50.0, -50.0), 0.f, LayerSize, Tuning), FVector2D(136.0, 72.0));
		});

		It("does not move a marker that fits", [this]()
		{
			ExpectVector(TEXT("on the limits"), SKKBHudWaypoint::PlaceAbovePlanet(FVector2D(136.0, 120.0), 0.f, LayerSize, Tuning), FVector2D(136.0, 72.0));
		});
	});

	Describe("the leader line", [this]()
	{
		It("runs from the line start to the line end short of the planet's top", [this]()
		{
			const TOptional<FSKKBHudWaypointLine> Line = SKKBHudWaypoint::LeaderLine(FVector2D(1340.0, 428.0), FVector2D(1340.0, 476.0), Tuning);
			if (TestTrue(TEXT("has a line"), Line.IsSet()))
			{
				ExpectVector(TEXT("start"), Line->Start, FVector2D(1340.0, 448.0));
				ExpectVector(TEXT("end"), Line->End, FVector2D(1340.0, 472.0));
			}
		});

		It("is at most LineMax from the marker centre", [this]()
		{
			const TOptional<FSKKBHudWaypointLine> Line = SKKBHudWaypoint::LeaderLine(FVector2D(100.0, 100.0), FVector2D(100.0, 400.0), Tuning);
			if (TestTrue(TEXT("has a line"), Line.IsSet()))
			{
				ExpectVector(TEXT("start"), Line->Start, FVector2D(100.0, 120.0));
				ExpectVector(TEXT("end"), Line->End, FVector2D(100.0, 196.0));
			}
		});

		It("points along a slanted direction", [this]()
		{
			const TOptional<FSKKBHudWaypointLine> Line = SKKBHudWaypoint::LeaderLine(FVector2D(0.0, 0.0), FVector2D(60.0, 80.0), Tuning);
			if (TestTrue(TEXT("has a line"), Line.IsSet()))
			{
				ExpectVector(TEXT("start"), Line->Start, FVector2D(12.0, 16.0));
				ExpectVector(TEXT("end"), Line->End, FVector2D(57.6, 76.8));
			}
		});

		It("is unset when the marker is on or too near the planet's top", [this]()
		{
			TestFalse(TEXT("on the top"), SKKBHudWaypoint::LeaderLine(FVector2D(100.0, 100.0), FVector2D(100.0, 100.0), Tuning).IsSet());
			TestFalse(TEXT("under 2 units of line"), SKKBHudWaypoint::LeaderLine(FVector2D(100.0, 100.0), FVector2D(100.0, 125.0), Tuning).IsSet());
			TestTrue(TEXT("2 units of line"), SKKBHudWaypoint::LeaderLine(FVector2D(100.0, 100.0), FVector2D(100.0, 126.0), Tuning).IsSet());
		});
	});

	Describe("the markers", [this]()
	{
		It("gives a Close target a line and no text", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, CloseM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("range"), Markers[0].Range, ESKKBHudWaypointRange::Close);
				ExpectVector(TEXT("centre lifted by the Close scale"), Markers[0].Centre, FVector2D(800.0, 504.0));
				TestTrue(TEXT("line"), Markers[0].Line.IsSet());
				TestEqual(TEXT("number"), Markers[0].Number, FString());
				TestEqual(TEXT("unit"), Markers[0].Unit, FString());
			}
		});

		It("gives a Mid target a line and the distance", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, 1249.f) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("range"), Markers[0].Range, ESKKBHudWaypointRange::Mid);
				TestTrue(TEXT("line"), Markers[0].Line.IsSet());
				TestEqual(TEXT("number"), Markers[0].Number, FString(TEXT("1.2")));
				TestEqual(TEXT("unit"), Markers[0].Unit, FString(TEXT("km")));
			}
		});

		It("gives a Long target neither line nor text", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, LongM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("range"), Markers[0].Range, ESKKBHudWaypointRange::Long);
				TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
				TestEqual(TEXT("number"), Markers[0].Number, FString());
				TestEqual(TEXT("unit"), Markers[0].Unit, FString());
			}
		});

		It("gives an Ignore target no marker", [this]()
		{
			TestEqual(TEXT("no marker"), Build({ Target(1, 800.0, 600.0, FarM) }).Num(), 0);
			TestEqual(TEXT("no targets"), Build({}).Num(), 0);
		});

		It("keeps the target's kind", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM, ESKKBHudWaypointKind::Pickup) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("kind"), Markers[0].Kind, ESKKBHudWaypointKind::Pickup);
			}
		});

		It("puts the line on the marker's own planet", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1) && TestTrue(TEXT("line"), Markers[0].Line.IsSet()))
			{
				ExpectVector(TEXT("start"), Markers[0].Line->Start, FVector2D(800.0, 572.0));
				ExpectVector(TEXT("end"), Markers[0].Line->End, FVector2D(800.0, 596.0));
			}
		});

		It("lists the markers by key Id", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(5, 400.0, 600.0, MidM), Target(2, 900.0, 600.0, MidM), Target(9, 1400.0, 600.0, MidM) });
			if (TestEqual(TEXT("three markers"), Markers.Num(), 3))
			{
				TestEqual(TEXT("first"), Markers[0].Key.Id, 2u);
				TestEqual(TEXT("second"), Markers[1].Key.Id, 5u);
				TestEqual(TEXT("third"), Markers[2].Key.Id, 9u);
			}
		});
	});

	Describe("the merge", [this]()
	{
		It("merges two Long targets within the merge radius", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, LongM), Target(2, 530.0, 500.0, LongM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("count text"), Markers[0].Number, Merged(2));
				TestEqual(TEXT("no unit"), Markers[0].Unit, FString());
				TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
				TestEqual(TEXT("range"), Markers[0].Range, ESKKBHudWaypointRange::Long);
				ExpectVector(TEXT("average of the marker centres"), Markers[0].Centre, FVector2D(515.0, 452.0));
			}
		});

		It("merges three Long targets at the rounded average", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, LongM), Target(2, 520.0, 500.0, LongM), Target(3, 510.0, 520.0, LongM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("count text"), Markers[0].Number, Merged(3));
				ExpectVector(TEXT("average of the marker centres"), Markers[0].Centre, FVector2D(510.0, 459.0));
			}
		});

		It("merges a chain whose ends are further apart than the radius", [this]()
		{
			// A to B 40, B to C 40, A to C 80.
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, LongM), Target(2, 540.0, 500.0, LongM), Target(3, 580.0, 500.0, LongM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("count text"), Markers[0].Number, Merged(3));
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(540.0, 452.0));
			}
		});

		It("compares the marker centres, not the planet centres", [this]()
		{
			FSKKBHudWaypointTarget Small = Target(1, 500.0, 500.0, LongM);
			FSKKBHudWaypointTarget Big = Target(2, 520.0, 560.0, LongM);
			Big.Radius = 60.f;
			// Planet centres are about 63 apart, marker centres 20.
			TestEqual(TEXT("one marker"), Build({ Small, Big }).Num(), 1);
		});

		It("keeps Long targets that are further apart than the radius", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, LongM), Target(2, 549.0, 500.0, LongM) });
			if (TestEqual(TEXT("two markers"), Markers.Num(), 2))
			{
				TestEqual(TEXT("first has no text"), Markers[0].Number, FString());
				TestEqual(TEXT("second has no text"), Markers[1].Number, FString());
			}
		});

		It("does not merge Long targets exactly the merge radius apart", [this]()
		{
			TestEqual(TEXT("two markers"), Build({ Target(1, 500.0, 500.0, LongM), Target(2, 548.0, 500.0, LongM) }).Num(), 2);
		});

		It("keeps a Close or Mid target out of the merge", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, CloseM), Target(2, 510.0, 500.0, LongM), Target(3, 520.0, 500.0, MidM) });
			if (TestEqual(TEXT("three markers"), Markers.Num(), 3))
			{
				TestEqual(TEXT("Close"), Markers[0].Range, ESKKBHudWaypointRange::Close);
				TestEqual(TEXT("Long alone"), Markers[1].Range, ESKKBHudWaypointRange::Long);
				TestEqual(TEXT("Long alone has no text"), Markers[1].Number, FString());
				TestEqual(TEXT("Mid"), Markers[2].Range, ESKKBHudWaypointRange::Mid);
				TestEqual(TEXT("Mid keeps its distance"), Markers[2].Number, FString(TEXT("500")));
			}
		});

		It("merges only the Long targets near each other", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, LongM), Target(2, 520.0, 500.0, LongM), Target(3, 1500.0, 500.0, LongM) });
			if (TestEqual(TEXT("two markers"), Markers.Num(), 2))
			{
				TestEqual(TEXT("merged first"), Markers[0].Number, Merged(2));
				TestEqual(TEXT("lone second"), Markers[1].Number, FString());
			}
		});

		It("takes the kind of the lowest Id member", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({
				Target(7, 500.0, 500.0, LongM, ESKKBHudWaypointKind::Pickup),
				Target(3, 520.0, 500.0, LongM, ESKKBHudWaypointKind::Destination) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("kind"), Markers[0].Kind, ESKKBHudWaypointKind::Destination);
			}
		});

		It("ignores the targets out of range when it merges", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 500.0, 500.0, LongM), Target(2, 510.0, 500.0, FarM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("no text"), Markers[0].Number, FString());
			}
		});
	});

	Describe("the edge place", [this]()
	{
		It("meets the inset rectangle on each side", [this]()
		{
			ExpectVector(TEXT("right"), SKKBHudWaypoint::EdgePlace(FVector2D(1.0, 0.0), LayerSize, Tuning), FVector2D(1848.0, 540.0));
			ExpectVector(TEXT("left"), SKKBHudWaypoint::EdgePlace(FVector2D(-1.0, 0.0), LayerSize, Tuning), FVector2D(136.0, 540.0));
			ExpectVector(TEXT("top"), SKKBHudWaypoint::EdgePlace(FVector2D(0.0, -1.0), LayerSize, Tuning), FVector2D(960.0, 72.0));
			ExpectVector(TEXT("bottom"), SKKBHudWaypoint::EdgePlace(FVector2D(0.0, 1.0), LayerSize, Tuning), FVector2D(960.0, 1008.0));
		});

		It("meets a corner on the diagonal of the inset half sizes", [this]()
		{
			ExpectVector(TEXT("up right"), SKKBHudWaypoint::EdgePlace(FVector2D(1.0, -1.0).GetSafeNormal(), LayerSize, Tuning), FVector2D(1428.0, 72.0));
		});

		It("rounds to whole units", [this]()
		{
			ExpectVector(TEXT("slanted"), SKKBHudWaypoint::EdgePlace(FVector2D(1.0, 0.02).GetSafeNormal(), LayerSize, Tuning), FVector2D(1848.0, 558.0));
		});

		It("gives the direction of a camera space point", [this]()
		{
			ExpectVector(TEXT("right and up"), SKKBHudWaypoint::EdgeDirectionOfView(FVector(-100.0, 300.0, 400.0)), FVector2D(0.6, -0.8));
			ExpectVector(TEXT("on the view axis"), SKKBHudWaypoint::EdgeDirectionOfView(FVector(-10.0, 0.0, 0.0)), FVector2D(0.0, 1.0));
		});
	});

	Describe("the chevron offset", [this]()
	{
		const FVector2D Half(74.0, 31.0);
		const FVector2D Centre(-37.0, 0.0);

		It("rests on the box side the angle points to", [this, Half, Centre]()
		{
			ExpectVector(TEXT("right"), SKKBHudWaypoint::ArrowOffset(0.f, Half, Centre), FVector2D(37.0, 0.0));
			ExpectVector(TEXT("down"), SKKBHudWaypoint::ArrowOffset(90.f, Half, Centre), FVector2D(-37.0, 31.0));
			ExpectVector(TEXT("left"), SKKBHudWaypoint::ArrowOffset(180.f, Half, Centre), FVector2D(-111.0, 0.0));
			ExpectVector(TEXT("up"), SKKBHudWaypoint::ArrowOffset(-90.f, Half, Centre), FVector2D(-37.0, -31.0));
		});

		It("takes the nearer side on a diagonal", [this, Half, Centre]()
		{
			ExpectVector(TEXT("45 degrees"), SKKBHudWaypoint::ArrowOffset(45.f, Half, Centre), FVector2D(-37.0 + 31.0, 31.0));
		});
	});

	Describe("the edge markers", [this]()
	{
		It("puts an off-screen target on the edge with a chevron and no line", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ EdgeTarget(1, 1.0, 0.0, MidM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(1848.0, 540.0));
				TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
				if (TestTrue(TEXT("chevron"), Markers[0].ArrowAngleDeg.IsSet()))
				{
					TestEqual(TEXT("angle to the right"), *Markers[0].ArrowAngleDeg, 0.f, 1.e-3f);
				}
			}
		});

		It("points the chevron along the screen direction", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Down = Build({ EdgeTarget(1, 0.0, 1.0, MidM) });
			const TArray<FSKKBHudWaypointMarker> Left = Build({ EdgeTarget(1, -1.0, 0.0, MidM) });
			const TArray<FSKKBHudWaypointMarker> Up = Build({ EdgeTarget(1, 0.0, -1.0, MidM) });
			if (TestEqual(TEXT("one marker each"), Down.Num() + Left.Num() + Up.Num(), 3))
			{
				TestEqual(TEXT("down"), Down[0].ArrowAngleDeg.Get(0.f), 90.f, 1.e-3f);
				TestEqual(TEXT("left"), Left[0].ArrowAngleDeg.Get(0.f), 180.f, 1.e-3f);
				TestEqual(TEXT("up"), Up[0].ArrowAngleDeg.Get(0.f), -90.f, 1.e-3f);
			}
		});

		It("keeps the range text rules", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({
				EdgeTarget(1, 1.0, 0.0, CloseM), EdgeTarget(2, -1.0, 0.0, MidM), EdgeTarget(3, 0.0, 1.0, LongM), EdgeTarget(4, 0.0, -1.0, FarM) });
			if (TestEqual(TEXT("Ignore has no marker"), Markers.Num(), 3))
			{
				TestEqual(TEXT("Close has no text"), Markers[0].Number, FString());
				TestEqual(TEXT("Mid has the distance"), Markers[1].Number, FString(TEXT("500")));
				TestEqual(TEXT("Mid unit"), Markers[1].Unit, FString(TEXT("m")));
				TestEqual(TEXT("Long has no text"), Markers[2].Number, FString());
			}
		});

		It("merges edge markers closer than the merge radius in every range", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ EdgeTarget(5, 1.0, 0.02, MidM), EdgeTarget(2, 1.0, -0.02, CloseM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("count text"), Markers[0].Number, Merged(2));
				TestEqual(TEXT("no unit"), Markers[0].Unit, FString());
				TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
				ExpectVector(TEXT("centre is the mean"), Markers[0].Centre, FVector2D(1848.0, 540.0));
				TestEqual(TEXT("chevron along the mean direction"), Markers[0].ArrowAngleDeg.Get(90.f), 0.f, 1.e-3f);
				TestEqual(TEXT("range of the nearest member"), Markers[0].Range, ESKKBHudWaypointRange::Close);
				TestEqual(TEXT("lowest Id"), Markers[0].Key.Id, 2u);
				TestTrue(TEXT("merged"), Markers[0].Key.bMerged);
				TestFalse(TEXT("not long"), Markers[0].Key.bLong);
			}
		});

		It("keeps edge markers apart that are further than the merge radius", [this]()
		{
			TestEqual(TEXT("two markers"), Build({ EdgeTarget(1, 1.0, 0.1, MidM), EdgeTarget(2, 1.0, -0.1, MidM) }).Num(), 2);
		});

		It("does not merge an edge marker with an on-screen marker", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ EdgeTarget(1, 1.0, 0.0, LongM), Target(2, 1848.0, 588.0, LongM) });
			TestEqual(TEXT("two markers"), Markers.Num(), 2);
		});

		It("keeps the key of a target between on-screen and the edge", [this]()
		{
			TestTrue(TEXT("Mid"), SoleKey({ Target(4, 800.0, 600.0, MidM) }) == SoleKey({ EdgeTarget(4, 1.0, 0.0, MidM) }));
			TestTrue(TEXT("Long"), SoleKey({ Target(4, 800.0, 600.0, LongM) }) == SoleKey({ EdgeTarget(4, 1.0, 0.0, LongM) }));
		});
	});

	Describe("the HUD avoidance", [this]()
	{
		It("does not move a marker whose box is clear of the panels", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM) }, { FBox2D(FVector2D(0.0, 800.0), FVector2D(300.0, 1000.0)) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(800.0, 552.0));
				TestTrue(TEXT("line"), Markers[0].Line.IsSet());
				TestFalse(TEXT("no chevron"), Markers[0].ArrowAngleDeg.IsSet());
			}
		});

		It("moves a blocked marker to the free place nearest to its own", [this]()
		{
			// The box is (696, 512) to (840, 592) at the ideal centre; the nearest free ring place is straight up by 60.
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM) }, { FBox2D(FVector2D(600.0, 540.0), FVector2D(1000.0, 700.0)) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(800.0, 492.0));
			}
		});

		It("shows the chevron towards the planet and no line when the move passes the offset", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM) }, { FBox2D(FVector2D(600.0, 540.0), FVector2D(1000.0, 700.0)) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
				if (TestTrue(TEXT("chevron"), Markers[0].ArrowAngleDeg.IsSet()))
				{
					TestEqual(TEXT("angle points down to the planet"), *Markers[0].ArrowAngleDeg, 90.f, 1.e-3f);
				}
			}
		});

		It("keeps the line when the move stays within the offset", [this]()
		{
			// The nearest free ring place is straight up by 36, under the offset of 45.
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM) }, { FBox2D(FVector2D(600.0, 560.0), FVector2D(1000.0, 700.0)) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(800.0, 516.0));
				TestTrue(TEXT("line"), Markers[0].Line.IsSet());
				TestFalse(TEXT("no chevron"), Markers[0].ArrowAngleDeg.IsSet());
			}
		});

		It("shows the chevron when the screen clamp moves the marker past the offset", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 20.0, 600.0, MidM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("clamped centre"), Markers[0].Centre, FVector2D(136.0, 552.0));
				TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
				TestTrue(TEXT("chevron"), Markers[0].ArrowAngleDeg.IsSet());
			}
		});

		It("keeps the place above the planet when no place is free", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM) }, { FBox2D(FVector2D(0.0, 0.0), LayerSize) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(800.0, 552.0));
				TestTrue(TEXT("line"), Markers[0].Line.IsSet());
			}
		});

		It("does not move a blocked marker onto its own target", [this]()
		{
			FSKKBHudWaypointTarget UnderPanel = Target(1, 800.0, 100.0, MidM);
			UnderPanel.Radius = 20.f;
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ UnderPanel }, { FBox2D(FVector2D(600.0, 0.0), FVector2D(1000.0, 70.0)) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				const FMargin& Box = Tuning.ReservedBox;
				const FBox2D Reserved(Markers[0].Centre - FVector2D(Box.Left, Box.Top), Markers[0].Centre + FVector2D(Box.Right, Box.Bottom));
				TestFalse(TEXT("box over the target"), Reserved.Intersect(FBox2D(FVector2D(780.0, 80.0), FVector2D(820.0, 120.0))));
				TestFalse(TEXT("box over the panel"), Reserved.Intersect(FBox2D(FVector2D(600.0, 0.0), FVector2D(1000.0, 70.0))));
			}
		});

		It("slides an edge marker along its edge to the nearest free place", [this]()
		{
			// On the right edge the box is (1744, 500) to (1888, 580); free places are y <= 432 or y >= 664 on the 8 unit grid.
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ EdgeTarget(1, 1.0, 0.0, MidM) }, { FBox2D(FVector2D(1700.0, 480.0), FVector2D(1920.0, 620.0)) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(1848.0, 432.0));
			}
		});

		It("keeps an edge marker in place when its whole edge is blocked", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ EdgeTarget(1, 1.0, 0.0, MidM) }, { FBox2D(FVector2D(0.0, 0.0), LayerSize) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(1848.0, 540.0));
			}
		});
	});

	Describe("the HUD avoidance on a fractional layer", [this]()
	{
		const auto ExpectEdgeMarkerClearOf = [this](const FVector2D& Direction, const FBox2D& Panel)
		{
			const FVector2D FractionalLayerSize(1922.67, 1081.83);
			const TArray<FSKKBHudWaypointTarget> Targets = { EdgeTarget(1, Direction.X, Direction.Y, MidM) };
			const TArray<FSKKBHudWaypointMarker> Markers = SKKBHudWaypoint::Build(Targets, FractionalLayerSize, Bands, Tuning, { Panel });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				const FMargin& Box = Tuning.ReservedBox;
				const FVector2D Centre = Markers[0].Centre;
				TestFalse(TEXT("box over the panel"), FBox2D(Centre - FVector2D(Box.Left, Box.Top), Centre + FVector2D(Box.Right, Box.Bottom)).Intersect(Panel));
				TestTrue(TEXT("centre inside the layer"), FBox2D(FVector2D::ZeroVector, FractionalLayerSize).IsInside(Centre));
			}
		};

		It("moves a bottom edge marker off a panel", [this, ExpectEdgeMarkerClearOf]()
		{
			ExpectEdgeMarkerClearOf(FVector2D(0.0, 1.0), FBox2D(FVector2D(897.0, 969.0), FVector2D(1025.0, 1049.0)));
		});

		It("moves a right edge marker off a panel", [this, ExpectEdgeMarkerClearOf]()
		{
			ExpectEdgeMarkerClearOf(FVector2D(1.0, 0.0), FBox2D(FVector2D(1800.0, 480.0), FVector2D(1922.0, 600.0)));
		});
	});

	Describe("the cargo icon", [this]()
	{
		It("goes from a target to its marker", [this]()
		{
			const TStrongObjectPtr<UTexture2D> Icon(NewObject<UTexture2D>(GetTransientPackage()));
			FSKKBHudWaypointTarget OnScreen = Target(1, 800.0, 600.0, MidM, ESKKBHudWaypointKind::Pickup);
			FSKKBHudWaypointTarget LongAlone = Target(2, 1400.0, 600.0, LongM, ESKKBHudWaypointKind::Pickup);
			FSKKBHudWaypointTarget OnEdge = EdgeTarget(3, 1.0, 0.0, MidM, ESKKBHudWaypointKind::Pickup);
			OnScreen.Icon = Icon.Get();
			LongAlone.Icon = Icon.Get();
			OnEdge.Icon = Icon.Get();
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ OnScreen, LongAlone, OnEdge });
			if (TestEqual(TEXT("three markers"), Markers.Num(), 3))
			{
				TestTrue(TEXT("on screen"), Markers[0].Icon.Get() == Icon.Get());
				TestTrue(TEXT("Long alone"), Markers[1].Icon.Get() == Icon.Get());
				TestTrue(TEXT("on the edge"), Markers[2].Icon.Get() == Icon.Get());
			}
		});

		It("is unset for a target without one", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM, ESKKBHudWaypointKind::Pickup) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestFalse(TEXT("no icon"), Markers[0].Icon.IsValid());
			}
		});

		It("is the lowest Id member's on a merged marker", [this]()
		{
			const TStrongObjectPtr<UTexture2D> LowIcon(NewObject<UTexture2D>(GetTransientPackage()));
			const TStrongObjectPtr<UTexture2D> HighIcon(NewObject<UTexture2D>(GetTransientPackage()));
			FSKKBHudWaypointTarget Low = Target(3, 520.0, 500.0, LongM, ESKKBHudWaypointKind::Pickup);
			FSKKBHudWaypointTarget High = Target(7, 500.0, 500.0, LongM, ESKKBHudWaypointKind::Pickup);
			Low.Icon = LowIcon.Get();
			High.Icon = HighIcon.Get();
			const TArray<FSKKBHudWaypointMarker> Long = Build({ High, Low });

			FSKKBHudWaypointTarget LowEdge = EdgeTarget(3, 1.0, 0.02, MidM, ESKKBHudWaypointKind::Pickup);
			FSKKBHudWaypointTarget HighEdge = EdgeTarget(7, 1.0, -0.02, MidM, ESKKBHudWaypointKind::Pickup);
			LowEdge.Icon = LowIcon.Get();
			HighEdge.Icon = HighIcon.Get();
			const TArray<FSKKBHudWaypointMarker> Edge = Build({ HighEdge, LowEdge });

			if (TestEqual(TEXT("one Long marker"), Long.Num(), 1) && TestEqual(TEXT("one edge marker"), Edge.Num(), 1))
			{
				TestTrue(TEXT("Long"), Long[0].Icon.Get() == LowIcon.Get());
				TestTrue(TEXT("edge"), Edge[0].Icon.Get() == LowIcon.Get());
			}
		});
	});

	Describe("the close-range scale", [this]()
	{
		It("is 1 from the close range on", [this]()
		{
			TestEqual(TEXT("at the border"), SKKBHudWaypoint::ScaleOf(200.f, Bands, Tuning), 1.f);
			TestEqual(TEXT("Mid"), SKKBHudWaypoint::ScaleOf(MidM, Bands, Tuning), 1.f);
		});

		It("is the close range over the distance inside it", [this]()
		{
			TestEqual(TEXT("half the range"), SKKBHudWaypoint::ScaleOf(100.f, Bands, Tuning), 2.f, 1.e-4f);
			TestEqual(TEXT("a fifth under"), SKKBHudWaypoint::ScaleOf(160.f, Bands, Tuning), 1.25f, 1.e-4f);
		});

		It("is capped by CloseMaxScale, also at 0 m", [this]()
		{
			FSKKBHudWaypointTuning Capped;
			Capped.CloseMaxScale = 1.5f;
			TestEqual(TEXT("capped"), SKKBHudWaypoint::ScaleOf(100.f, Bands, Capped), 1.5f, 1.e-4f);
			TestEqual(TEXT("50 m"), SKKBHudWaypoint::ScaleOf(50.f, Bands, Tuning), 2.f, 1.e-4f);
			TestEqual(TEXT("0 m"), SKKBHudWaypoint::ScaleOf(0.f, Bands, Tuning), 2.f, 1.e-4f);
		});

		It("grows a Close marker and lifts it by the scale", [this]()
		{
			// Scale 2: lift 96, reserved box (208, 80, 80, 80), line start 40.
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, CloseM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				TestEqual(TEXT("scale"), Markers[0].Scale, 2.f, 1.e-4f);
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(800.0, 504.0));
				if (TestTrue(TEXT("line"), Markers[0].Line.IsSet()))
				{
					ExpectVector(TEXT("start"), Markers[0].Line->Start, FVector2D(800.0, 544.0));
					ExpectVector(TEXT("end"), Markers[0].Line->End, FVector2D(800.0, 596.0));
				}
				if (TestTrue(TEXT("line target"), Markers[0].LineTo.IsSet()))
				{
					ExpectVector(TEXT("planet top"), *Markers[0].LineTo, FVector2D(800.0, 600.0));
				}
			}
		});

		It("clamps with the scaled reserved box", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 100.0, 600.0, CloseM) });
			if (TestEqual(TEXT("one marker"), Markers.Num(), 1))
			{
				ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(240.0, 504.0));
			}
		});

		It("leaves Mid, edge and merged markers at scale 1", [this]()
		{
			const TArray<FSKKBHudWaypointMarker> Markers = Build({ Target(1, 800.0, 600.0, MidM), EdgeTarget(2, 1.0, 0.0, CloseM) });
			if (TestEqual(TEXT("two markers"), Markers.Num(), 2))
			{
				TestEqual(TEXT("Mid"), Markers[0].Scale, 1.f);
				TestEqual(TEXT("edge"), Markers[1].Scale, 1.f);
			}
		});
	});

	Describe("the motion", [this]()
	{
		const FSKKBHudWaypointKey Key{ 1, false, false };
		const FSKKBHudWaypointKey Other{ 2, false, false };
		constexpr float Delta = 0.05f;
		constexpr float Speed = 12.f;

		auto MarkerOf = [](const FSKKBHudWaypointKey& MarkerKey, double X, double Y, float Scale)
		{
			FSKKBHudWaypointMarker Marker;
			Marker.Key = MarkerKey;
			Marker.Centre = FVector2D(X, Y);
			Marker.Scale = Scale;
			return Marker;
		};

		It("takes a new key's values at once", [this, Key, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> Markers = { MarkerOf(Key, 100.0, 100.0, 1.f) };
			Motion.Advance(Markers, Delta, Speed, Tuning);
			ExpectVector(TEXT("centre"), Markers[0].Centre, FVector2D(100.0, 100.0));
			TestEqual(TEXT("scale"), Markers[0].Scale, 1.f);
		});

		It("moves a known key part of the way", [this, Key, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> First = { MarkerOf(Key, 100.0, 100.0, 1.f) };
			Motion.Advance(First, Delta, Speed, Tuning);
			TArray<FSKKBHudWaypointMarker> Second = { MarkerOf(Key, 200.0, 100.0, 2.f) };
			Motion.Advance(Second, Delta, Speed, Tuning);
			ExpectVector(TEXT("centre 60 percent of the way"), Second[0].Centre, FVector2D(160.0, 100.0));
			TestEqual(TEXT("scale 60 percent of the way"), Second[0].Scale, 1.6f, 1.e-4f);
		});

		It("keeps moving from where it was", [this, Key, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> First = { MarkerOf(Key, 100.0, 100.0, 1.f) };
			Motion.Advance(First, Delta, Speed, Tuning);
			TArray<FSKKBHudWaypointMarker> Second = { MarkerOf(Key, 200.0, 100.0, 1.f) };
			Motion.Advance(Second, Delta, Speed, Tuning);
			TArray<FSKKBHudWaypointMarker> Third = { MarkerOf(Key, 200.0, 100.0, 1.f) };
			Motion.Advance(Third, Delta, Speed, Tuning);
			ExpectVector(TEXT("centre"), Third[0].Centre, FVector2D(184.0, 100.0));
		});

		It("jumps with a speed of 0", [this, Key, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> First = { MarkerOf(Key, 100.0, 100.0, 1.f) };
			Motion.Advance(First, Delta, 0.f, Tuning);
			TArray<FSKKBHudWaypointMarker> Second = { MarkerOf(Key, 200.0, 100.0, 2.f) };
			Motion.Advance(Second, Delta, 0.f, Tuning);
			ExpectVector(TEXT("centre"), Second[0].Centre, FVector2D(200.0, 100.0));
			TestEqual(TEXT("scale"), Second[0].Scale, 2.f);
		});

		It("forgets a key that is gone", [this, Key, Other, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> First = { MarkerOf(Key, 100.0, 100.0, 1.f) };
			Motion.Advance(First, Delta, Speed, Tuning);
			TArray<FSKKBHudWaypointMarker> Gap = { MarkerOf(Other, 500.0, 500.0, 1.f) };
			Motion.Advance(Gap, Delta, Speed, Tuning);
			TArray<FSKKBHudWaypointMarker> Back = { MarkerOf(Key, 200.0, 100.0, 1.f) };
			Motion.Advance(Back, Delta, Speed, Tuning);
			ExpectVector(TEXT("centre"), Back[0].Centre, FVector2D(200.0, 100.0));
		});

		It("keeps each key's own pose", [this, Key, Other, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> First = { MarkerOf(Key, 100.0, 100.0, 1.f), MarkerOf(Other, 500.0, 500.0, 1.f) };
			Motion.Advance(First, Delta, Speed, Tuning);
			TArray<FSKKBHudWaypointMarker> Second = { MarkerOf(Key, 200.0, 100.0, 1.f), MarkerOf(Other, 500.0, 500.0, 1.f) };
			Motion.Advance(Second, Delta, Speed, Tuning);
			ExpectVector(TEXT("moved"), Second[0].Centre, FVector2D(160.0, 100.0));
			ExpectVector(TEXT("still"), Second[1].Centre, FVector2D(500.0, 500.0));
		});

		It("aims the line from the smoothed centre", [this, Key, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			FSKKBHudWaypointMarker Seed = MarkerOf(Key, 100.0, 100.0, 1.f);
			Seed.LineTo = FVector2D(100.0, 300.0);
			TArray<FSKKBHudWaypointMarker> First = { Seed };
			Motion.Advance(First, Delta, Speed, Tuning);
			FSKKBHudWaypointMarker Next = MarkerOf(Key, 100.0, 200.0, 1.f);
			Next.LineTo = FVector2D(100.0, 300.0);
			TArray<FSKKBHudWaypointMarker> Second = { Next };
			Motion.Advance(Second, Delta, Speed, Tuning);
			ExpectVector(TEXT("centre"), Second[0].Centre, FVector2D(100.0, 160.0));
			if (TestTrue(TEXT("line"), Second[0].Line.IsSet()))
			{
				ExpectVector(TEXT("start"), Second[0].Line->Start, FVector2D(100.0, 180.0));
				ExpectVector(TEXT("end"), Second[0].Line->End, FVector2D(100.0, 256.0));
			}
		});

		It("leaves a marker without a line target without a line", [this, Key, MarkerOf]()
		{
			FSKKBHudWaypointMotion Motion;
			TArray<FSKKBHudWaypointMarker> Markers = { MarkerOf(Key, 100.0, 100.0, 1.f) };
			Motion.Advance(Markers, Delta, Speed, Tuning);
			TestFalse(TEXT("no line"), Markers[0].Line.IsSet());
		});
	});

	Describe("the keys", [this]()
	{
		It("is the target's Id for a single marker", [this]()
		{
			const FSKKBHudWaypointKey Close = SoleKey({ Target(4, 800.0, 600.0, CloseM) });
			TestEqual(TEXT("Id"), Close.Id, 4u);
			TestFalse(TEXT("not long"), Close.bLong);
			TestFalse(TEXT("not merged"), Close.bMerged);

			const FSKKBHudWaypointKey Long = SoleKey({ Target(4, 800.0, 600.0, LongM) });
			TestEqual(TEXT("Id"), Long.Id, 4u);
			TestTrue(TEXT("long"), Long.bLong);
			TestFalse(TEXT("not merged"), Long.bMerged);
		});

		It("keeps the key from Close to Mid", [this]()
		{
			TestTrue(TEXT("same key"), SoleKey({ Target(4, 800.0, 600.0, CloseM) }) == SoleKey({ Target(4, 800.0, 600.0, MidM) }));
		});

		It("changes the key from Mid to Long", [this]()
		{
			TestFalse(TEXT("new key"), SoleKey({ Target(4, 800.0, 600.0, MidM) }) == SoleKey({ Target(4, 800.0, 600.0, LongM) }));
		});

		It("is the lowest member Id for a merged marker", [this]()
		{
			const FSKKBHudWaypointKey Merged3 = SoleKey({ Target(8, 500.0, 500.0, LongM), Target(3, 520.0, 500.0, LongM), Target(5, 510.0, 520.0, LongM) });
			TestEqual(TEXT("Id"), Merged3.Id, 3u);
			TestTrue(TEXT("long"), Merged3.bLong);
			TestTrue(TEXT("merged"), Merged3.bMerged);
		});

		It("is new when a Long marker merges or unmerges", [this]()
		{
			const FSKKBHudWaypointKey Alone = SoleKey({ Target(1, 500.0, 500.0, LongM) });
			const FSKKBHudWaypointKey Together = SoleKey({ Target(1, 500.0, 500.0, LongM), Target(2, 520.0, 500.0, LongM) });
			TestFalse(TEXT("merging gives a new key"), Alone == Together);
		});
	});

	Describe("the fade", [this]()
	{
		const FSKKBHudWaypointKey Key{ 1, false, false };
		const FSKKBHudWaypointKey Other{ 2, false, false };
		constexpr float Fade = 0.12f;
		constexpr float Tolerance = 1.e-4f;

		It("starts at 0 on the tick a key appears", [this, Key]()
		{
			FSKKBHudWaypointFades Fades;
			Fades.Advance({ Key }, 0.016f);
			TestEqual(TEXT("opacity"), Fades.OpacityOf(Key, Fade), 0.f, Tolerance);
		});

		It("rises linearly to 1 and stays there", [this, Key]()
		{
			FSKKBHudWaypointFades Fades;
			Fades.Advance({ Key }, 0.016f);
			Fades.Advance({ Key }, 0.06f);
			TestEqual(TEXT("half"), Fades.OpacityOf(Key, Fade), 0.5f, Tolerance);
			Fades.Advance({ Key }, 0.06f);
			TestEqual(TEXT("full"), Fades.OpacityOf(Key, Fade), 1.f, Tolerance);
			Fades.Advance({ Key }, 1.f);
			TestEqual(TEXT("stays full"), Fades.OpacityOf(Key, Fade), 1.f, Tolerance);
		});

		It("starts again after a tick without the key", [this, Key, Other]()
		{
			FSKKBHudWaypointFades Fades;
			Fades.Advance({ Key }, 0.016f);
			Fades.Advance({ Key }, 1.f);
			Fades.Advance({ Other }, 0.016f);
			Fades.Advance({ Key }, 0.016f);
			TestEqual(TEXT("opacity"), Fades.OpacityOf(Key, Fade), 0.f, Tolerance);
		});

		It("fades each key by its own age", [this, Key, Other]()
		{
			FSKKBHudWaypointFades Fades;
			Fades.Advance({ Key }, 0.016f);
			Fades.Advance({ Key, Other }, 0.06f);
			TestEqual(TEXT("the older key"), Fades.OpacityOf(Key, Fade), 0.5f, Tolerance);
			TestEqual(TEXT("the new key"), Fades.OpacityOf(Other, Fade), 0.f, Tolerance);
		});

		It("is 1 without a fade time and for a key it never saw", [this, Key, Other]()
		{
			FSKKBHudWaypointFades Fades;
			Fades.Advance({ Key }, 0.016f);
			TestEqual(TEXT("zero fade time"), Fades.OpacityOf(Key, 0.f), 1.f, Tolerance);
			TestEqual(TEXT("unknown key"), Fades.OpacityOf(Other, Fade), 1.f, Tolerance);
		});
	});

	Describe("the nearer point of a destination", [this]()
	{
		const FVector Ship = FVector::ZeroVector;
		const FVector Planet = FVector(1000.0, 0.0, 0.0);
		const FVector NearGate = FVector(0.0, 400.0, 0.0);
		const FVector FarGate = FVector(0.0, 0.0, 5000.0);

		It("is the planet without a shooting gate", [this, Ship, Planet]()
		{
			const TOptional<FVector> Point = SKKBHudWaypoint::NearerPoint(Ship, Planet, {});
			if (TestTrue(TEXT("set"), Point.IsSet()))
			{
				TestEqual(TEXT("point"), *Point, Planet);
			}
		});

		It("is the nearest shooting gate without a planet", [this, Ship, NearGate, FarGate]()
		{
			const TOptional<FVector> Point = SKKBHudWaypoint::NearerPoint(Ship, {}, { FarGate, NearGate });
			if (TestTrue(TEXT("set"), Point.IsSet()))
			{
				TestEqual(TEXT("point"), *Point, NearGate);
			}
		});

		It("is the shooting gate when it is nearer than the planet", [this, Ship, Planet, NearGate, FarGate]()
		{
			const TOptional<FVector> Point = SKKBHudWaypoint::NearerPoint(Ship, Planet, { FarGate, NearGate });
			if (TestTrue(TEXT("set"), Point.IsSet()))
			{
				TestEqual(TEXT("point"), *Point, NearGate);
			}
		});

		It("is the planet when every shooting gate is farther", [this, Ship, Planet, FarGate]()
		{
			const TOptional<FVector> Point = SKKBHudWaypoint::NearerPoint(Ship, Planet, { FarGate });
			if (TestTrue(TEXT("set"), Point.IsSet()))
			{
				TestEqual(TEXT("point"), *Point, Planet);
			}
		});

		It("is the planet on a tie", [this, Ship, Planet]()
		{
			const TOptional<FVector> Point = SKKBHudWaypoint::NearerPoint(Ship, Planet, { FVector(0.0, 1000.0, 0.0) });
			if (TestTrue(TEXT("set"), Point.IsSet()))
			{
				TestEqual(TEXT("point"), *Point, Planet);
			}
		});

		It("is unset with no planet and no shooting gate", [this, Ship]()
		{
			TestFalse(TEXT("set"), SKKBHudWaypoint::NearerPoint(Ship, {}, {}).IsSet());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
