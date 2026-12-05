#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoRing.h"
#include "Cargo/CargoSourceList.h"
#include "Cargo/CargoSourceSpawner.h"
#include "Cargo/ShipCargoTuning.h"
#include "CargoMap/CargoMapModel.h"
#include "Engine/World.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FCargoMapModelSpec, "SKKB.Editor.CargoMap.Model",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UStellarSystemDefinition> System;
	TStrongObjectPtr<UPlanetAttributeDefinition> Attributes;
	TStrongObjectPtr<UCargoDefinition> RedCargo;
	TArray<TStrongObjectPtr<UCargoSource>> Sources;
	UWorld* RuntimeWorld = nullptr;

	template <typename SourceType>
	SourceType* NewSource()
	{
		SourceType* Source = NewObject<SourceType>();
		Source->System = System.Get();
		Sources.Add(TStrongObjectPtr<UCargoSource>(Source));
		return Source;
	}

	FCargoMapModel BuildWith(std::initializer_list<UCargoSource*> Items)
	{
		TArray<FCargoMapSourceItem> SourceItems;
		for (UCargoSource* Item : Items)
		{
			SourceItems.Add({Item, 7});
		}
		return BuildCargoMapModel(*System, Attributes.Get(), SourceItems);
	}

	/** The system as the game builds it: bodies spawned in a game world, the system actor at the origin. */
	AStellarSystemActor* SpawnRuntimeSystem()
	{
		RuntimeWorld = UWorld::CreateWorld(EWorldType::Game, false);
		AStellarSystemActor* Runtime = RuntimeWorld->SpawnActor<AStellarSystemActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		Runtime->Definition = System.Get();
		Runtime->RebuildBodies();
		return Runtime;
	}

	FCargoSourceContext RuntimeContext(AStellarSystemActor& Runtime, AActor& Body) const
	{
		FCargoSourceContext Context;
		Context.CentreActor = &Body;
		Context.CentreCm = Body.GetActorLocation();
		Context.SystemActor = &Runtime;
		Context.Seed = 7;
		return Context;
	}

	/** How far the first band's outer edge reaches along X and Y from the centre. */
	static FVector2D OuterExtentOf(const FCargoMapArea& Area, const FVector2D& CentreCm)
	{
		FVector2D Extent = FVector2D::ZeroVector;
		for (const FVector2D& Point : Area.Bands[0].OuterCm)
		{
			Extent.X = FMath::Max(Extent.X, FMath::Abs(Point.X - CentreCm.X));
			Extent.Y = FMath::Max(Extent.Y, FMath::Abs(Point.Y - CentreCm.Y));
		}
		return Extent;
	}

	bool WasRead(const FCargoMapModel& Model, const UObject* Object) const
	{
		return Model.ReadObjects.ContainsByPredicate([Object](const TWeakObjectPtr<const UObject>& Read) { return Read.Get() == Object; });
	}

	void TestPoint(const TCHAR* What, const FVector2D& Actual, double ExpectedX, double ExpectedY)
	{
		TestNearlyEqual(*FString::Printf(TEXT("%s X"), What), Actual.X, ExpectedX, 0.01);
		TestNearlyEqual(*FString::Printf(TEXT("%s Y"), What), Actual.Y, ExpectedY, 0.01);
	}
END_DEFINE_SPEC(FCargoMapModelSpec)

void FCargoMapModelSpec::Define()
{
	BeforeEach([this]()
	{
		System.Reset(NewObject<UStellarSystemDefinition>());

		FStarDefinition& Star = System->Stars.AddDefaulted_GetRef();
		Star.StarId = TEXT("StarA");
		Star.InitialTransform = FTransform(FVector(100.0, -200.0, 999.0));

		FOrbitDefinition& Circle = System->Orbits.AddDefaulted_GetRef();
		Circle.OrbitId = TEXT("Circle");
		Circle.Shape = EStellarOrbitShape::Circle;
		Circle.SemiMajorAxis = 5000.f;

		FOrbitDefinition& Ellipse = System->Orbits.AddDefaulted_GetRef();
		Ellipse.OrbitId = TEXT("Ellipse");
		Ellipse.Shape = EStellarOrbitShape::Ellipse;
		Ellipse.CenterOffset = FVector(1000.0, 500.0, 77.0);
		Ellipse.SemiMajorAxis = 8000.f;
		Ellipse.SemiMinorAxis = 4000.f;

		FPlanetDefinition& Red = System->Planets.AddDefaulted_GetRef();
		Red.PlanetId = TEXT("PlanetRed");
		Red.OrbitId = TEXT("Circle");
		Red.InitialPhaseDeg = 90.f;

		FPlanetDefinition& Orphan = System->Planets.AddDefaulted_GetRef();
		Orphan.PlanetId = TEXT("Orphan");
		Orphan.OrbitId = TEXT("Nowhere");

		FPlanetDefinition& Bare = System->Planets.AddDefaulted_GetRef();
		Bare.PlanetId = TEXT("PlanetBare");
		Bare.OrbitId = TEXT("Ellipse");
		Bare.InitialPhaseDeg = 60.f;

		Attributes.Reset(NewObject<UPlanetAttributeDefinition>());
		Attributes->System = System.Get();
		FPlanetAttributes& Row = Attributes->Planets.AddDefaulted_GetRef();
		Row.PlanetId = TEXT("PlanetRed");
		Row.Colour = EPlanetColour::Red;
		Row.SatisfactionTarget = 10;

		RedCargo.Reset(NewObject<UCargoDefinition>());
		RedCargo->PlanetColour = EPlanetColour::Red;
	});

	AfterEach([this]()
	{
		if (RuntimeWorld)
		{
			RuntimeWorld->DestroyWorld(false);
			RuntimeWorld = nullptr;
		}
		Sources.Reset();
		RedCargo.Reset();
		Attributes.Reset();
		System.Reset();
	});

	It("puts the star at its initial location and drops Z", [this]()
	{
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get());
		if (!TestEqual(TEXT("star count"), Model.Stars.Num(), 1)) return;
		TestEqual(TEXT("star id"), Model.Stars[0].Id, FName(TEXT("StarA")));
		TestPoint(TEXT("star centre"), Model.Stars[0].CentreCm, 100.0, -200.0);
		TestNearlyEqual(TEXT("a star without a class has radius 0"), Model.Stars[0].RadiusCm, 0.0, 0.0001);
	});

	It("places a planet on its orbit at InitialPhaseDeg, labelled with colour letter and target", [this]()
	{
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get());
		if (!TestEqual(TEXT("planet count; the planet with an unknown orbit is left out"), Model.Planets.Num(), 2)) return;

		const FCargoMapPlanet& Red = Model.Planets[0];
		TestEqual(TEXT("red id"), Red.PlanetId, FName(TEXT("PlanetRed")));
		TestPoint(TEXT("red centre: 90 degrees on the circle of 5000 cm"), Red.CentreCm, 0.0, 5000.0);
		TestEqual(TEXT("red colour"), Red.Colour, EPlanetColour::Red);
		TestEqual(TEXT("red label"), Red.Label, FString(TEXT("R 10")));
	});

	It("labels a planet without an attribute row by its id and leaves its colour None", [this]()
	{
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get());
		if (!TestEqual(TEXT("planet count"), Model.Planets.Num(), 2)) return;

		const FCargoMapPlanet& Bare = Model.Planets[1];
		TestEqual(TEXT("bare id"), Bare.PlanetId, FName(TEXT("PlanetBare")));
		// x = 1000 + 8000 cos 60, y = 500 + 4000 sin 60; the orbit's Z offset is dropped.
		TestPoint(TEXT("bare centre: 60 degrees on the offset ellipse"), Bare.CentreCm, 5000.0, 3964.1016);
		TestEqual(TEXT("bare colour"), Bare.Colour, EPlanetColour::None);
		TestEqual(TEXT("bare label"), Bare.Label, FString(TEXT("PlanetBare")));

		const FCargoMapModel WithoutAttributes = BuildCargoMapModel(*System, nullptr);
		TestEqual(TEXT("no attribute asset: the red planet shows its id"), WithoutAttributes.Planets[0].Label, FString(TEXT("PlanetRed")));
	});

	It("builds each orbit as a closed polyline on its ellipse", [this]()
	{
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get());
		if (!TestEqual(TEXT("orbit count"), Model.Orbits.Num(), 2)) return;

		const TArray<FVector2D>& Circle = Model.Orbits[0].PointsCm;
		if (!TestEqual(TEXT("circle point count: 72 segments and the closing point"), Circle.Num(), 73)) return;
		TestPoint(TEXT("circle at 0 degrees"), Circle[0], 5000.0, 0.0);
		TestPoint(TEXT("circle at 180 degrees"), Circle[36], -5000.0, 0.0);
		TestPoint(TEXT("circle closes on its first point"), Circle.Last(), 5000.0, 0.0);

		const TArray<FVector2D>& Ellipse = Model.Orbits[1].PointsCm;
		if (!TestEqual(TEXT("ellipse point count"), Ellipse.Num(), 73)) return;
		TestPoint(TEXT("ellipse at 0 degrees"), Ellipse[0], 9000.0, 500.0);
		TestPoint(TEXT("ellipse at 90 degrees"), Ellipse[18], 1000.0, 4500.0);
		TestPoint(TEXT("ellipse closes on its first point"), Ellipse.Last(), 9000.0, 500.0);
		for (int32 Index = 0; Index < Ellipse.Num(); ++Index)
		{
			const double Normalised = FMath::Square((Ellipse[Index].X - 1000.0) / 8000.0) + FMath::Square((Ellipse[Index].Y - 500.0) / 4000.0);
			TestNearlyEqual(*FString::Printf(TEXT("ellipse point %d lies on the ellipse"), Index), Normalised, 1.0, 0.000001);
		}
	});

	It("bounds every item with one circle", [this]()
	{
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get());

		// X spans -7000..9000 (ellipse), Y spans -5000..5000 (circle): centre (1000, 0), half-diagonal sqrt(8000^2 + 5000^2).
		TestPoint(TEXT("bounds centre"), Model.BoundsCentreCm, 1000.0, 0.0);
		TestNearlyEqual(TEXT("bounds radius"), Model.BoundsRadiusCm, 9433.981, 0.01);
	});

	It("builds a scatter as one closed band round the system centre; angle 0 is world +Y and turns towards -X", [this]()
	{
		UScatterCargoSource* Scatter = NewSource<UScatterCargoSource>();
		Scatter->MinRadiusCm = 1000.f;
		Scatter->MaxRadiusCm = 3000.f;

		const FCargoMapModel Model = BuildWith({Scatter});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;

		const FCargoMapArea& Area = Model.Areas[0];
		TestTrue(TEXT("source"), Area.Source == Scatter);
		TestEqual(TEXT("no cargo: colour None"), Area.Colour, EPlanetColour::None);
		TestEqual(TEXT("name"), Area.Name, FString(TEXT("Scatter ?")));
		if (!TestEqual(TEXT("band count"), Area.Bands.Num(), 1)) return;

		const FCargoMapBand& Band = Area.Bands[0];
		TestTrue(TEXT("closed"), Band.bClosed);
		if (!TestEqual(TEXT("72 points, 5 degrees apart"), Band.InnerCm.Num(), 72)) return;
		TestEqual(TEXT("inner and outer have equal length"), Band.OuterCm.Num(), 72);
		TestPoint(TEXT("inner at 0 degrees"), Band.InnerCm[0], 0.0, 1000.0);
		TestPoint(TEXT("outer at 0 degrees"), Band.OuterCm[0], 0.0, 3000.0);
		TestPoint(TEXT("inner at 90 degrees"), Band.InnerCm[18], -1000.0, 0.0);
		TestPoint(TEXT("outer at 90 degrees"), Band.OuterCm[18], -3000.0, 0.0);
	});

	It("builds a ring round its planet, coloured and named by its cargo", [this]()
	{
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("PlanetRed");
		Ring->InnerRadiusCm = 600.f;
		Ring->OuterRadiusCm = 900.f;
		Ring->Cargo = RedCargo.Get();

		const FCargoMapModel Model = BuildWith({Ring});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;

		const FCargoMapArea& Area = Model.Areas[0];
		TestEqual(TEXT("colour comes from the cargo definition"), Area.Colour, EPlanetColour::Red);
		TestEqual(TEXT("name"), Area.Name, FString(TEXT("Ring R")));
		TestTrue(TEXT("source"), Area.Source == Ring);
		if (!TestEqual(TEXT("band count"), Area.Bands.Num(), 1)) return;

		// PlanetRed sits at (0, 5000); a flat ring starts at +Y.
		TestPoint(TEXT("inner at 0 degrees"), Area.Bands[0].InnerCm[0], 0.0, 5600.0);
		TestPoint(TEXT("outer at 0 degrees"), Area.Bands[0].OuterCm[0], 0.0, 5900.0);
		TestPoint(TEXT("inner at 90 degrees"), Area.Bands[0].InnerCm[18], -600.0, 5000.0);
		TestPoint(TEXT("outer at 90 degrees"), Area.Bands[0].OuterCm[18], -900.0, 5000.0);
	});

	It("builds a ring round a star at the star's location", [this]()
	{
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("StarA");
		Ring->InnerRadiusCm = 600.f;
		Ring->OuterRadiusCm = 900.f;

		const FCargoMapModel Model = BuildWith({Ring});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;

		TestPoint(TEXT("outer at 0 degrees: the star is at (100, -200)"), Model.Areas[0].Bands[0].OuterCm[0], 100.0, 700.0);
	});

	It("makes no area for a body the system does not have or a planet without an orbit", [this]()
	{
		URingCargoSource* Missing = NewSource<URingCargoSource>();
		Missing->BodyId = TEXT("Nowhere");
		URingCargoSource* Orphan = NewSource<URingCargoSource>();
		Orphan->BodyId = TEXT("Orphan");

		TestEqual(TEXT("area count"), BuildWith({Missing, Orphan}).Areas.Num(), 0);
	});

	It("projects a ring tilted 60 degrees about the X axis to half its width on the Y axis", [this]()
	{
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("StarA");
		Ring->InnerRadiusCm = 800.f;
		Ring->OuterRadiusCm = 1000.f;
		Ring->PlaneRotation = FRotator(0.0, 0.0, 60.0);

		const FCargoMapModel Model = BuildWith({Ring});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;

		double MaxAlongX = 0.0;
		double MaxAlongY = 0.0;
		for (const FVector2D& Point : Model.Areas[0].Bands[0].OuterCm)
		{
			MaxAlongX = FMath::Max(MaxAlongX, FMath::Abs(Point.X - 100.0));
			MaxAlongY = FMath::Max(MaxAlongY, FMath::Abs(Point.Y + 200.0));
		}
		// The ring's own axis along X is unchanged; the other axis is cos 60 = 0.5 of the radius.
		TestNearlyEqual(TEXT("extent along X"), MaxAlongX, 1000.0, 0.01);
		TestNearlyEqual(TEXT("extent along Y"), MaxAlongY, 500.0, 0.01);
	});

	It("builds a belt as one open band per segment from the hand-computed angles, and the whole ring as an outline", [this]()
	{
		UBeltCargoSource* Belt = NewSource<UBeltCargoSource>();
		Belt->BodyId = TEXT("PlanetRed");
		Belt->InnerRadiusCm = 1000.f;
		Belt->OuterRadiusCm = 2000.f;
		Belt->SegmentCount = 4;
		Belt->SegmentArcDeg = 30.f;
		Belt->SegmentRandomness = 0.f;

		const FCargoMapModel Model = BuildWith({Belt});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;
		const FCargoMapArea& Area = Model.Areas[0];
		TestTrue(TEXT("source"), Area.Source == Belt);
		if (!TestEqual(TEXT("four segments and the outline"), Area.Bands.Num(), 5)) return;

		for (int32 Segment = 0; Segment < 4; ++Segment)
		{
			TestFalse(*FString::Printf(TEXT("segment %d is open"), Segment), Area.Bands[Segment].bClosed);
			TestFalse(*FString::Printf(TEXT("segment %d has area"), Segment), Area.Bands[Segment].bOutlineOnly);
		}
		TestTrue(TEXT("the outline is closed"), Area.Bands[4].bClosed);
		TestTrue(TEXT("the outline has no area"), Area.Bands[4].bOutlineOnly);

		// PlanetRed sits at (0, 5000); angle A is (-sin A, cos A) from there. The segments start at 0, 90, 180 and 270 degrees.
		if (!TestEqual(TEXT("segment 0 has a point every 5 degrees up to 30"), Area.Bands[0].InnerCm.Num(), 7)) return;
		TestPoint(TEXT("segment 0 inner start"), Area.Bands[0].InnerCm[0], 0.0, 6000.0);
		TestPoint(TEXT("segment 0 outer start"), Area.Bands[0].OuterCm[0], 0.0, 7000.0);
		TestPoint(TEXT("segment 0 inner end at 30 degrees"), Area.Bands[0].InnerCm[6], -500.0, 5866.0254);
		TestPoint(TEXT("segment 0 outer end at 30 degrees"), Area.Bands[0].OuterCm[6], -1000.0, 6732.0508);
		TestPoint(TEXT("segment 1 inner start at 90 degrees"), Area.Bands[1].InnerCm[0], -1000.0, 5000.0);
		TestPoint(TEXT("segment 1 outer start at 90 degrees"), Area.Bands[1].OuterCm[0], -2000.0, 5000.0);
		TestPoint(TEXT("segment 2 inner start at 180 degrees"), Area.Bands[2].InnerCm[0], 0.0, 4000.0);
		TestPoint(TEXT("segment 2 outer start at 180 degrees"), Area.Bands[2].OuterCm[0], 0.0, 3000.0);
		TestPoint(TEXT("segment 3 inner start at 270 degrees"), Area.Bands[3].InnerCm[0], 1000.0, 5000.0);
		TestPoint(TEXT("segment 3 outer start at 270 degrees"), Area.Bands[3].OuterCm[0], 2000.0, 5000.0);
	});

	It("builds a thrust as an explosion circle of its reach and a jet wedge behind the planet's travel", [this]()
	{
		UThrustCargoSource* Thrust = NewSource<UThrustCargoSource>();
		Thrust->BodyId = TEXT("PlanetRed");
		// Constant speed: the reach is speed times lifetime, 100 x 10 and 50 x 10.
		Thrust->Explosion.SpeedRangeCmS = FFloatInterval(100.f, 100.f);
		Thrust->Explosion.LifetimeSRange = FFloatInterval(10.f, 10.f);
		Thrust->Explosion.SpeedMultiplierStart = 1.f;
		Thrust->Explosion.SpeedMultiplierEnd = 1.f;
		Thrust->Jet.SpeedRangeCmS = FFloatInterval(50.f, 50.f);
		Thrust->Jet.LifetimeSRange = FFloatInterval(10.f, 10.f);
		Thrust->Jet.SpeedMultiplierStart = 1.f;
		Thrust->Jet.SpeedMultiplierEnd = 1.f;
		Thrust->Jet.ConeHalfAngleDeg = 20.f;

		const FCargoMapModel Model = BuildWith({Thrust});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;
		const FCargoMapArea& Area = Model.Areas[0];
		TestTrue(TEXT("source"), Area.Source == Thrust);
		if (!TestEqual(TEXT("explosion and jet"), Area.Bands.Num(), 2)) return;

		const FCargoMapBand& Explosion = Area.Bands[0];
		TestTrue(TEXT("explosion is closed"), Explosion.bClosed);
		TestPoint(TEXT("explosion inner is the body centre"), Explosion.InnerCm[10], 0.0, 5000.0);
		TestPoint(TEXT("explosion outer at 0 degrees is 1000 cm from the body"), Explosion.OuterCm[0], 0.0, 6000.0);
		TestPoint(TEXT("explosion outer at 90 degrees"), Explosion.OuterCm[18], -1000.0, 5000.0);

		// PlanetRed is at 90 degrees on a circle and moves from +X towards +Y, so at (0, 5000) it travels towards -X and the jet points to +X.
		const FCargoMapBand& Jet = Area.Bands[1];
		TestFalse(TEXT("jet is open"), Jet.bClosed);
		if (!TestEqual(TEXT("jet has a point every 5 degrees across 40"), Jet.OuterCm.Num(), 9)) return;
		TestPoint(TEXT("jet inner is the body centre"), Jet.InnerCm[4], 0.0, 5000.0);
		TestPoint(TEXT("jet axis: 500 cm along +X"), Jet.OuterCm[4], 500.0, 5000.0);
		TestPoint(TEXT("jet edge 20 degrees below the axis"), Jet.OuterCm[0], 469.8463, 4828.9899);
		TestPoint(TEXT("jet edge 20 degrees above the axis"), Jet.OuterCm[8], 469.8463, 5171.0101);
	});

	It("includes the areas in the bounds", [this]()
	{
		UScatterCargoSource* Scatter = NewSource<UScatterCargoSource>();
		Scatter->MinRadiusCm = 1000.f;
		Scatter->MaxRadiusCm = 20000.f;

		const FCargoMapModel Model = BuildWith({Scatter});

		// The outer edge spans -20000..20000 on both axes: centre (0, 0), half-diagonal 20000 x sqrt 2.
		TestPoint(TEXT("bounds centre"), Model.BoundsCentreCm, 0.0, 0.0);
		TestNearlyEqual(TEXT("bounds radius"), Model.BoundsRadiusCm, 28284.271, 0.01);
	});

	It("picks a planet before an area, and the smaller of two overlapping areas", [this]()
	{
		UScatterCargoSource* Scatter = NewSource<UScatterCargoSource>();
		Scatter->MinRadiusCm = 5000.f;
		Scatter->MaxRadiusCm = 6000.f;
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("PlanetRed");
		Ring->InnerRadiusCm = 600.f;
		Ring->OuterRadiusCm = 900.f;
		const FCargoMapModel Model = BuildWith({Scatter, Ring});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 2)) return;

		// 50 cm from PlanetRed, inside the scatter and in the ring's hole.
		const FCargoMapSelection OnPlanet = PickCargoMapItem(Model, FVector2D(30.0, 5040.0), 100.0);
		TestTrue(TEXT("planet wins over the scatter"), OnPlanet == FCargoMapSelection::OfPlanet(TEXT("PlanetRed")));

		// 751.7 cm from PlanetRed and 5750 cm from the origin: inside the ring and the scatter, so the smaller ring wins.
		const FCargoMapSelection InBoth = PickCargoMapItem(Model, FVector2D(50.0, 5750.0), 100.0);
		TestTrue(TEXT("the ring, not the scatter"), InBoth == FCargoMapSelection::OfAsset(Ring));

		const FCargoMapSelection InScatterOnly = PickCargoMapItem(Model, FVector2D(100.0, -5500.0), 100.0);
		TestTrue(TEXT("the scatter alone"), InScatterOnly == FCargoMapSelection::OfAsset(Scatter));

		TestTrue(TEXT("nothing at the origin"), PickCargoMapItem(Model, FVector2D::ZeroVector, 100.0).IsNone());

		const bool bPickAreas = false;
		TestTrue(TEXT("hidden areas are not picked"), PickCargoMapItem(Model, FVector2D(100.0, -5500.0), 100.0, bPickAreas).IsNone());
		TestTrue(TEXT("a planet is picked with hidden areas"), PickCargoMapItem(Model, FVector2D(30.0, 5040.0), 100.0, bPickAreas) == OnPlanet);
	});

	It("balances each colour's SatisfactionTarget sum against the cargo its areas keep at once", [this]()
	{
		FPlanetAttributes& GreenRow = Attributes->Planets.AddDefaulted_GetRef();
		GreenRow.PlanetId = TEXT("PlanetBare");
		GreenRow.Colour = EPlanetColour::Green;
		GreenRow.SatisfactionTarget = 4;
		const TStrongObjectPtr<UCargoDefinition> BlueCargo(NewObject<UCargoDefinition>());
		BlueCargo->PlanetColour = EPlanetColour::Blue;

		UScatterCargoSource* Scatter = NewSource<UScatterCargoSource>();
		Scatter->Cargo = RedCargo.Get();
		Scatter->Count = 30;
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("PlanetRed");
		Ring->Cargo = RedCargo.Get();
		Ring->Count = 20;
		UThrustCargoSource* Thrust = NewSource<UThrustCargoSource>();
		Thrust->BodyId = TEXT("PlanetRed");
		Thrust->Cargo = RedCargo.Get();
		Thrust->Jet.MaxCount = 5;
		Thrust->Explosion.MaxCount = 7;
		UBeltCargoSource* Belt = NewSource<UBeltCargoSource>();
		Belt->BodyId = TEXT("StarA");
		Belt->Cargo = BlueCargo.Get();
		Belt->Count = 9;

		const TArray<FCargoMapBalance> Balance = BuildCargoMapBalance(BuildWith({Scatter, Ring, Thrust, Belt}));
		if (!TestEqual(TEXT("red, green and blue"), Balance.Num(), 3)) return;

		TestEqual(TEXT("red: 10 against 30 + 20 + 5 + 7"), Balance[0].ToText(), FString(TEXT("R 10 / 62")));
		TestFalse(TEXT("red is not short"), Balance[0].IsShort());
		TestEqual(TEXT("green has a planet and no area"), Balance[1].ToText(), FString(TEXT("G 4 / 0 (no source)")));
		TestTrue(TEXT("green is short"), Balance[1].IsShort());
		TestEqual(TEXT("blue has an area and no planet"), Balance[2].ToText(), FString(TEXT("B 0 / 9 (no planet)")));
		TestFalse(TEXT("blue is not short"), Balance[2].IsShort());
	});

	It("leaves a colour with no planet and no area out of the balance", [this]()
	{
		const TArray<FCargoMapBalance> Balance = BuildCargoMapBalance(BuildWith({}));
		if (!TestEqual(TEXT("red alone"), Balance.Num(), 1)) return;
		TestEqual(TEXT("red"), Balance[0].ToText(), FString(TEXT("R 10 / 0 (no source)")));
	});

	It("reports a planet without a colour and an area without a cargo colour", [this]()
	{
		UScatterCargoSource* Scatter = NewSource<UScatterCargoSource>();

		const TArray<FString> Issues = ListCargoMapModelIssues(BuildWith({Scatter}));
		if (!TestEqual(TEXT("issue count"), Issues.Num(), 2)) return;
		TestTrue(TEXT("names the planet"), Issues[0].Contains(TEXT("'PlanetBare'")));
		TestTrue(TEXT("names the area"), Issues[1].Contains(TEXT("'Scatter ?'")));
	});

	It("draws both launch ranges round the selected planet from the planet's surface", [this]()
	{
		const TStrongObjectPtr<UShipCargoTuning> Tuning(NewObject<UShipCargoTuning>());
		Tuning->ShootRangeM = 300.f;
		Tuning->AutoSendRangeM = 30.f;
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get(), TConstArrayView<FCargoMapSourceItem>(), Tuning.Get());
		const TArray<FCargoMapRangeRing> Rings = ListCargoMapRangeRings(Model, FCargoMapSelection::OfPlanet(TEXT("PlanetRed")));
		if (!TestEqual(TEXT("ring count"), Rings.Num(), 2)) return;
		TestTrue(TEXT("shoot comes first"), Rings[0].bShoot);
		TestFalse(TEXT("auto send comes second"), Rings[1].bShoot);
		TestNearlyEqual(TEXT("shoot radius: 300 m"), Rings[0].RadiusCm, 30000.0, 0.01);
		TestNearlyEqual(TEXT("auto send radius: 30 m"), Rings[1].RadiusCm, 3000.0, 0.01);
		TestPoint(TEXT("shoot centre is the planet"), Rings[0].CentreCm, 0.0, 5000.0);
		TestPoint(TEXT("auto send centre is the planet"), Rings[1].CentreCm, 0.0, 5000.0);
		TestEqual(TEXT("shoot label"), Rings[0].Label, FString(TEXT("Shoot 300 m")));
		TestEqual(TEXT("auto send label"), Rings[1].Label, FString(TEXT("Auto 30 m")));
	});

	It("draws the ranges round every planet when the ship cargo tuning is selected", [this]()
	{
		const TStrongObjectPtr<UShipCargoTuning> Tuning(NewObject<UShipCargoTuning>());
		Tuning->ShootRangeM = 300.f;
		Tuning->AutoSendRangeM = 30.f;
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get(), TConstArrayView<FCargoMapSourceItem>(), Tuning.Get());

		TestEqual(TEXT("two rings for each of the two planets"), ListCargoMapRangeRings(Model, FCargoMapSelection::OfAsset(Tuning.Get())).Num(), 4);
	});

	It("draws no range ring without a tuning, without a selection, or for a range of 0", [this]()
	{
		const TStrongObjectPtr<UShipCargoTuning> Tuning(NewObject<UShipCargoTuning>());
		Tuning->ShootRangeM = 300.f;
		Tuning->AutoSendRangeM = 0.f;
		const FCargoMapSelection PlanetSelection = FCargoMapSelection::OfPlanet(TEXT("PlanetRed"));

		const FCargoMapModel WithoutTuning = BuildCargoMapModel(*System, Attributes.Get());
		TestEqual(TEXT("no tuning"), ListCargoMapRangeRings(WithoutTuning, PlanetSelection).Num(), 0);

		const FCargoMapModel WithTuning = BuildCargoMapModel(*System, Attributes.Get(), TConstArrayView<FCargoMapSourceItem>(), Tuning.Get());
		TestEqual(TEXT("no selection"), ListCargoMapRangeRings(WithTuning, FCargoMapSelection()).Num(), 0);

		const TArray<FCargoMapRangeRing> Rings = ListCargoMapRangeRings(WithTuning, PlanetSelection);
		if (!TestEqual(TEXT("a range of 0 gives no ring"), Rings.Num(), 1)) return;
		TestTrue(TEXT("only the shoot ring is left"), Rings[0].bShoot);
	});

	It("records every object it read", [this]()
	{
		const TStrongObjectPtr<UPlanetVisualDefinition> Visual(NewObject<UPlanetVisualDefinition>());
		const TGuardValue<TObjectPtr<UPlanetVisualDefinition>> VisualScope(GetMutableDefault<APlanet>()->VisualDefinition, Visual.Get());
		System->Planets[0].PlanetClass = APlanet::StaticClass();
		System->Stars[0].StarClass = AStar::StaticClass();
		const TStrongObjectPtr<UShipCargoTuning> Tuning(NewObject<UShipCargoTuning>());
		UScatterCargoSource* Scatter = NewSource<UScatterCargoSource>();
		Scatter->Cargo = RedCargo.Get();

		TArray<FCargoMapSourceItem> Items{{Scatter, 7}};
		const FCargoMapModel Model = BuildCargoMapModel(*System, Attributes.Get(), Items, Tuning.Get());

		TestTrue(TEXT("system"), WasRead(Model, System.Get()));
		TestTrue(TEXT("attributes"), WasRead(Model, Attributes.Get()));
		TestTrue(TEXT("source item"), WasRead(Model, Scatter));
		TestTrue(TEXT("cargo definition"), WasRead(Model, RedCargo.Get()));
		TestTrue(TEXT("ship cargo tuning"), WasRead(Model, Tuning.Get()));
		TestTrue(TEXT("planet class"), WasRead(Model, APlanet::StaticClass()));
		TestTrue(TEXT("the planet class's visual definition"), WasRead(Model, Visual.Get()));
		TestTrue(TEXT("star class"), WasRead(Model, AStar::StaticClass()));
		TestFalse(TEXT("an object it did not read"), WasRead(Model, GetDefault<UShipCargoTuning>()));
	});

	It("records the object whose Seed it read: the spawner the lookup gives, or the class default", [this]()
	{
		// The lookup comes from the caller, so the case does not depend on a spawner in the editor world.
		UStellarSystemDefinition* Asset = LoadObject<UStellarSystemDefinition>(nullptr,
			TEXT("/Game/Stellar/DA_StellarSystem_Sparse.DA_StellarSystem_Sparse"));
		if (!TestNotNull(TEXT("the sparse system asset"), Asset)) return;

		const TStrongObjectPtr<ACargoSourceSpawner> Spawner(NewObject<ACargoSourceSpawner>());
		const FCargoMapSources WithSpawner = CollectCargoMapSources(*Asset,
			[&Spawner](const UCargoSourceList&) { return static_cast<const ACargoSourceSpawner*>(Spawner.Get()); });
		TestTrue(TEXT("the spawner the lookup gave was read"), WithSpawner.ReadObjects.Contains(Spawner.Get()));

		const FCargoMapSources WithoutSpawner = CollectCargoMapSources(*Asset,
			[](const UCargoSourceList&) -> const ACargoSourceSpawner* { return nullptr; });
		TestTrue(TEXT("without a spawner the class default was read"),
			WithoutSpawner.ReadObjects.Contains(GetDefault<ACargoSourceSpawner>()));
	});

	It("gives a ring on a planet of a tilted orbit the ring normal of the runtime", [this]()
	{
		System->Planets[0].PlanetClass = APlanet::StaticClass();
		System->Orbits[0].PlaneOrientation = FRotator(0.0, 0.0, 60.0);
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("PlanetRed");
		Ring->InnerRadiusCm = 800.f;
		Ring->OuterRadiusCm = 1000.f;
		Ring->Count = 1;

		AStellarSystemActor* Runtime = SpawnRuntimeSystem();
		APlanet* Planet = Runtime->FindPlanet(TEXT("PlanetRed"));
		if (!TestNotNull(TEXT("runtime planet"), Planet)) return;
		const TArray<FFieldCargo> Cargo = Ring->Generate(RuntimeContext(*Runtime, *Planet));
		if (!TestEqual(TEXT("one cargo"), Cargo.Num(), 1)) return;
		const FVector Normal = FVector::CrossProduct(Cargo[0].Orbit.StartAxis, Cargo[0].Orbit.TangentAxis).GetSafeNormal();

		const FCargoMapModel Model = BuildWith({Ring});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;
		TestPoint(TEXT("planet centre"), Model.Planets[0].CentreCm, Planet->GetActorLocation().X, Planet->GetActorLocation().Y);
		const FVector2D Extent = OuterExtentOf(Model.Areas[0], Model.Planets[0].CentreCm);
		TestNearlyEqual(TEXT("extent along X"), Extent.X, 1000.0 * FMath::Sqrt(1.0 - FMath::Square(Normal.X)), 10.0);
		TestNearlyEqual(TEXT("extent along Y"), Extent.Y, 1000.0 * FMath::Sqrt(1.0 - FMath::Square(Normal.Y)), 10.0);
	});

	It("gives a ring on a rotated star the ring normal of the runtime", [this]()
	{
		System->Stars[0].StarClass = AStar::StaticClass();
		System->Stars[0].InitialTransform = FTransform(FRotator(0.0, 0.0, 60.0), FVector(100.0, -200.0, 999.0));
		URingCargoSource* Ring = NewSource<URingCargoSource>();
		Ring->BodyId = TEXT("StarA");
		Ring->InnerRadiusCm = 800.f;
		Ring->OuterRadiusCm = 1000.f;
		Ring->Count = 1;

		AStellarSystemActor* Runtime = SpawnRuntimeSystem();
		AStar* Star = Runtime->FindStar(TEXT("StarA"));
		if (!TestNotNull(TEXT("runtime star"), Star)) return;
		const TArray<FFieldCargo> Cargo = Ring->Generate(RuntimeContext(*Runtime, *Star));
		if (!TestEqual(TEXT("one cargo"), Cargo.Num(), 1)) return;
		const FVector Normal = FVector::CrossProduct(Cargo[0].Orbit.StartAxis, Cargo[0].Orbit.TangentAxis).GetSafeNormal();

		const FCargoMapModel Model = BuildWith({Ring});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;
		const FVector2D Extent = OuterExtentOf(Model.Areas[0], FVector2D(100.0, -200.0));
		TestNearlyEqual(TEXT("extent along X"), Extent.X, 1000.0 * FMath::Sqrt(1.0 - FMath::Square(Normal.X)), 10.0);
		TestNearlyEqual(TEXT("extent along Y"), Extent.Y, 1000.0 * FMath::Sqrt(1.0 - FMath::Square(Normal.Y)), 10.0);
	});

	It("points the jet of a planet on a tilted orbit as the runtime does", [this]()
	{
		System->Planets[0].PlanetClass = APlanet::StaticClass();
		System->Planets[0].OrbitalSpeedDegS = 10.f;
		System->Planets[0].InitialPhaseDeg = 30.f;
		System->Orbits[0].PlaneOrientation = FRotator(45.0, 10.0, 30.0);
		UThrustCargoSource* Thrust = NewSource<UThrustCargoSource>();
		Thrust->BodyId = TEXT("PlanetRed");
		Thrust->Jet.ConeHalfAngleDeg = 20.f;

		AStellarSystemActor* Runtime = SpawnRuntimeSystem();
		APlanet* Planet = Runtime->FindPlanet(TEXT("PlanetRed"));
		if (!TestNotNull(TEXT("runtime planet"), Planet)) return;
		const FVector JetAxis = Thrust->GetJetAxis(RuntimeContext(*Runtime, *Planet));
		const FVector2D Expected = FVector2D(JetAxis.X, JetAxis.Y).GetSafeNormal();

		const FCargoMapModel Model = BuildWith({Thrust});
		if (!TestEqual(TEXT("area count"), Model.Areas.Num(), 1)) return;
		if (!TestEqual(TEXT("explosion and jet"), Model.Areas[0].Bands.Num(), 2)) return;
		const FCargoMapBand& Jet = Model.Areas[0].Bands[1];
		if (!TestEqual(TEXT("jet points"), Jet.OuterCm.Num(), 9)) return;
		const FVector2D Direction = (Jet.OuterCm[4] - Jet.InnerCm[4]).GetSafeNormal();
		TestPoint(TEXT("jet direction"), Direction, Expected.X, Expected.Y);
	});

	It("resolves the ship cargo tuning of the cargo rings", [this]()
	{
		const TStrongObjectPtr<UShipCargoTuning> TuningA(NewObject<UShipCargoTuning>());
		const TStrongObjectPtr<UShipCargoTuning> TuningB(NewObject<UShipCargoTuning>());
		const TStrongObjectPtr<ACargoRing> RingA(NewObject<ACargoRing>());
		const TStrongObjectPtr<ACargoRing> RingB(NewObject<ACargoRing>());
		const TStrongObjectPtr<ACargoRing> RingA2(NewObject<ACargoRing>());
		RingA->Tuning = TuningA.Get();
		RingA2->Tuning = TuningA.Get();
		RingB->Tuning = TuningB.Get();

		const FCargoMapShipCargo None = ResolveShipCargo({});
		TestTrue(TEXT("no ring: the class defaults"), None.Tuning == GetDefault<UShipCargoTuning>());
		TestEqual(TEXT("no ring: one issue"), None.Issues.Num(), 1);

		const FCargoMapShipCargo One = ResolveShipCargo({RingA.Get(), RingA2.Get()});
		TestTrue(TEXT("two rings of one tuning: that tuning"), One.Tuning == TuningA.Get());
		TestEqual(TEXT("two rings of one tuning: no issue"), One.Issues.Num(), 0);
		TestTrue(TEXT("the ring class and the tuning were read"), One.ReadObjects.Contains(ACargoRing::StaticClass()) && One.ReadObjects.Contains(TuningA.Get()));

		const FCargoMapShipCargo Several = ResolveShipCargo({RingA.Get(), RingB.Get()});
		TestTrue(TEXT("two tunings: the first"), Several.Tuning == TuningA.Get());
		if (!TestEqual(TEXT("two tunings: one issue"), Several.Issues.Num(), 1)) return;
		TestTrue(TEXT("the issue names both"), Several.Issues[0].Contains(TuningA->GetName()) && Several.Issues[0].Contains(TuningB->GetName()));

		const FCargoMapShipCargo Unset = ResolveShipCargo({RingA.Get(), RingB.Get(), nullptr});
		TestTrue(TEXT("a null ring is skipped"), Unset.Tuning == TuningA.Get());
	});

	It("finds the tuning of the ship Blueprint's cargo ring in the content", [this]()
	{
		const UShipCargoTuning* Asset = LoadObject<UShipCargoTuning>(nullptr, TEXT("/Game/Cargo/DA_ShipCargoTuning.DA_ShipCargoTuning"));
		if (!TestNotNull(TEXT("the ship cargo tuning asset"), Asset)) return;
		const FCargoMapShipCargo Found = FindShipCargo();
		TestTrue(TEXT("the tuning of BP_SaturnRing"), Found.Tuning == Asset);
		TestEqual(TEXT("no issue"), Found.Issues.Num(), 0);
	});

	It("lists an asset's IsDataValid messages with the asset's name", [this]()
	{
		Attributes->System = nullptr;

		const TArray<FString> Issues = ListDataValidationIssues({nullptr, Attributes.Get()});
		if (!TestEqual(TEXT("issue count"), Issues.Num(), 1)) return;
		TestEqual(TEXT("message"), Issues[0], FString::Printf(TEXT("%s: System is not set."), *Attributes->GetName()));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
