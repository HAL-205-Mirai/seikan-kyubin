#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudPlanetTagFrame.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudPlanetTagSpec, "SKKB.Hud.PlanetTag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FVector2D LayerSize = FVector2D(1920.0, 1080.0);
	const FVector2D CardSize = FVector2D(236.0, 80.0);
	const FSKKBHudPlanetTagTuning Tuning;

	SKKBHudPlanetTag::FPlacement PlaceAt(const FVector2D& Anchor, const FVector2D& CurrentOffset = FVector2D::ZeroVector, TConstArrayView<FBox2D> Blockers = {}) const
	{
		return SKKBHudPlanetTag::Place(Anchor, CardSize, LayerSize, Tuning, CurrentOffset, Blockers);
	}

	TOptional<SKKBHudPlanetTag::FLeader> LeaderAt(const FVector2D& Anchor, const FVector2D& CardTopLeft) const
	{
		return SKKBHudPlanetTag::LeaderOf(Anchor, CardTopLeft, CardSize, LayerSize, Tuning);
	}

	static SKKBHudPlanetTag::FPlacement TargetOf(const FVector2D& IdealTopLeft, const FVector2D& Offset)
	{
		SKKBHudPlanetTag::FPlacement Placement;
		Placement.IdealTopLeft = IdealTopLeft;
		Placement.Offset = Offset;
		return Placement;
	}

	static SKKBHudPlanetTag::FCardState ShownAt(const FVector2D& TopLeft, const FVector2D& Offset, float Opacity)
	{
		return SKKBHudPlanetTag::FCardState{ TopLeft, Offset, Opacity, true };
	}

END_DEFINE_SPEC(FSKKBHudPlanetTagSpec)

void FSKKBHudPlanetTagSpec::Define()
{
	Describe("RimPoint", [this]()
	{
		const FVector Centre(10000.0, 0.0, 0.0);
		const double Radius = 1000.0;

		It("lies on the sphere where the eye's ray touches it", [this, Centre, Radius]()
		{
			const FVector Eye(0.0, 2000.0, -500.0);
			const FVector Rim = SKKBHudPlanetTag::RimPoint(Centre, Radius, Eye, FRotator(10.0, 20.0, 0.0), SKKBHudPlanetTag::ESide::Right, 30.0);
			TestEqual(TEXT("on the sphere"), FVector::Dist(Rim, Centre), Radius, 0.01);
			TestEqual(TEXT("tangent to the eye ray"), FVector::DotProduct((Rim - Centre).GetSafeNormal(), (Rim - Eye).GetSafeNormal()), 0.0, 1e-6);
		});

		It("points the requested angle above the horizontal on the requested side", [this, Centre, Radius]()
		{
			const FVector Right = SKKBHudPlanetTag::RimPoint(Centre, Radius, FVector::ZeroVector, FRotator::ZeroRotator, SKKBHudPlanetTag::ESide::Right, 30.0);
			TestTrue(TEXT("right of the centre"), Right.Y > 0.0);
			TestEqual(TEXT("30 degrees up"), FMath::RadiansToDegrees(FMath::Atan2(Right.Z, Right.Y)), 30.0, 0.01);
			const FVector Left = SKKBHudPlanetTag::RimPoint(Centre, Radius, FVector::ZeroVector, FRotator::ZeroRotator, SKKBHudPlanetTag::ESide::Left, 30.0);
			TestTrue(TEXT("left of the centre"), Left.Y < 0.0);
			TestEqual(TEXT("same height"), Left.Z, Right.Z, 0.01);
		});
	});

	Describe("Place", [this]()
	{
		It("puts the card under the anchor, centred, with no offset", [this]()
		{
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 500.0));
			TestEqual(TEXT("ideal"), Placement.IdealTopLeft, FVector2D(842.0, 516.0));
			TestEqual(TEXT("offset"), Placement.Offset, FVector2D::ZeroVector);
			TestEqual(TEXT("bounds min"), Placement.CardBounds.Min, FVector2D(842.0, 516.0));
			TestEqual(TEXT("bounds max with the shadow"), Placement.CardBounds.Max, FVector2D(1082.0, 600.0));
		});

		It("clamps the card into each margin", [this]()
		{
			TestEqual(TEXT("left"), PlaceAt(FVector2D(50.0, 500.0)).IdealTopLeft, FVector2D(32.0, 516.0));
			TestEqual(TEXT("right"), PlaceAt(FVector2D(1900.0, 500.0)).IdealTopLeft, FVector2D(1648.0, 516.0));
			TestEqual(TEXT("top"), PlaceAt(FVector2D(960.0, 0.0)).IdealTopLeft, FVector2D(842.0, 32.0));
			TestEqual(TEXT("bottom"), PlaceAt(FVector2D(960.0, 1000.0)).IdealTopLeft, FVector2D(842.0, 964.0));
		});

		It("puts the card at the bottom of the safe area when the anchor is below the layer", [this]()
		{
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 1300.0));
			TestEqual(TEXT("ideal"), Placement.IdealTopLeft, FVector2D(842.0, 964.0));
			TestEqual(TEXT("offset"), Placement.Offset, FVector2D::ZeroVector);
		});

		It("moves off a HUD panel to the nearest free spot", [this]()
		{
			const FBox2D Blockers[] = { FBox2D(FVector2D(800.0, 500.0), FVector2D(1100.0, 700.0)) };
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 500.0), FVector2D::ZeroVector, Blockers);
			TestEqual(TEXT("ideal"), Placement.IdealTopLeft, FVector2D(842.0, 516.0));
			TestEqual(TEXT("offset, flush above the panel"), Placement.Offset, FVector2D(0.0, -100.0));
			TestEqual(TEXT("bounds min"), Placement.CardBounds.Min, FVector2D(842.0, 416.0));
			TestEqual(TEXT("bounds max"), Placement.CardBounds.Max, FVector2D(1082.0, 500.0));
		});

		It("moves off a nearer card to the nearest free spot", [this]()
		{
			const FBox2D Blockers[] = { FBox2D(FVector2D(842.0, 584.0), FVector2D(1082.0, 668.0)) };
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 500.0), FVector2D::ZeroVector, Blockers);
			TestEqual(TEXT("offset, flush above the card"), Placement.Offset, FVector2D(0.0, -16.0));
			TestEqual(TEXT("bounds min"), Placement.CardBounds.Min, FVector2D(842.0, 500.0));
		});

		It("keeps its spot while a nearer one is within the hysteresis", [this]()
		{
			const FBox2D Blockers[] = { FBox2D(FVector2D(800.0, 510.0), FVector2D(1100.0, 610.0)) };
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 500.0), FVector2D(0.0, 94.0), Blockers);
			TestEqual(TEXT("offset kept, flush below the panel"), Placement.Offset, FVector2D(0.0, 94.0));
			TestEqual(TEXT("bounds min"), Placement.CardBounds.Min, FVector2D(842.0, 610.0));
		});

		It("leaves its spot when a nearer one is beyond the hysteresis", [this]()
		{
			const FBox2D Blockers[] = { FBox2D(FVector2D(800.0, 510.0), FVector2D(1100.0, 610.0)) };
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 500.0), FVector2D(0.0, 184.0), Blockers);
			TestEqual(TEXT("offset, flush above the panel"), Placement.Offset, FVector2D(0.0, -90.0));
			TestEqual(TEXT("bounds min"), Placement.CardBounds.Min, FVector2D(842.0, 426.0));
		});

		It("goes back to the ideal spot once it is free, however near the kept spot is", [this]()
		{
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(960.0, 500.0), FVector2D(0.0, 8.0), {});
			TestEqual(TEXT("offset"), Placement.Offset, FVector2D::ZeroVector);
		});

		It("returns the clamped ideal spot when no spot is free", [this]()
		{
			const FBox2D Blockers[] = { FBox2D(FVector2D::ZeroVector, LayerSize) };
			const SKKBHudPlanetTag::FPlacement Placement = PlaceAt(FVector2D(50.0, 500.0), FVector2D::ZeroVector, Blockers);
			TestEqual(TEXT("ideal"), Placement.IdealTopLeft, FVector2D(32.0, 516.0));
			TestEqual(TEXT("offset"), Placement.Offset, FVector2D::ZeroVector);
			TestEqual(TEXT("bounds min"), Placement.CardBounds.Min, FVector2D(32.0, 516.0));
		});
	});

	Describe("LeaderOf", [this]()
	{
		It("runs vertically from the anchor to the card's top edge", [this]()
		{
			const TOptional<SKKBHudPlanetTag::FLeader> Leader = LeaderAt(FVector2D(960.0, 500.0), FVector2D(842.0, 516.0));
			if (TestTrue(TEXT("set"), Leader.IsSet()))
			{
				TestEqual(TEXT("start"), Leader->Start, FVector2D(960.0, 500.0));
				TestEqual(TEXT("end"), Leader->End, FVector2D(960.0, 516.0));
			}
		});

		It("slants to the card's edge inset when the card has moved sideways", [this]()
		{
			const TOptional<SKKBHudPlanetTag::FLeader> RightOfAnchor = LeaderAt(FVector2D(960.0, 500.0), FVector2D(1100.0, 516.0));
			if (TestTrue(TEXT("set right"), RightOfAnchor.IsSet()))
			{
				TestEqual(TEXT("end at the left inset"), RightOfAnchor->End, FVector2D(1108.0, 516.0));
			}
			const TOptional<SKKBHudPlanetTag::FLeader> LeftOfAnchor = LeaderAt(FVector2D(960.0, 500.0), FVector2D(600.0, 516.0));
			if (TestTrue(TEXT("set left"), LeftOfAnchor.IsSet()))
			{
				TestEqual(TEXT("end at the right inset"), LeftOfAnchor->End, FVector2D(828.0, 516.0));
			}
		});

		It("rounds to whole units", [this]()
		{
			const TOptional<SKKBHudPlanetTag::FLeader> Leader = LeaderAt(FVector2D(960.4, 500.6), FVector2D(842.0, 516.0));
			if (TestTrue(TEXT("set"), Leader.IsSet()))
			{
				TestEqual(TEXT("start"), Leader->Start, FVector2D(960.0, 501.0));
				TestEqual(TEXT("end"), Leader->End, FVector2D(960.0, 516.0));
			}
		});

		It("is unset when the anchor is outside the layer", [this]()
		{
			TestTrue(TEXT("anchor inside"), LeaderAt(FVector2D(960.0, 500.0), FVector2D(842.0, 516.0)).IsSet());
			TestFalse(TEXT("left of the layer"), LeaderAt(FVector2D(-5.0, 500.0), FVector2D(32.0, 516.0)).IsSet());
			TestFalse(TEXT("below the layer"), LeaderAt(FVector2D(960.0, 1100.0), FVector2D(842.0, 964.0)).IsSet());
		});

		It("is unset when the card's top is not below the anchor", [this]()
		{
			TestTrue(TEXT("card below"), LeaderAt(FVector2D(960.0, 500.0), FVector2D(842.0, 516.0)).IsSet());
			TestFalse(TEXT("card over the anchor"), LeaderAt(FVector2D(960.0, 500.0), FVector2D(842.0, 400.0)).IsSet());
			TestFalse(TEXT("card top at the anchor"), LeaderAt(FVector2D(960.0, 500.0), FVector2D(842.0, 500.0)).IsSet());
		});
	});

	Describe("StepCard", [this]()
	{
		It("takes a new card's offset at once and fades it in", [this]()
		{
			const SKKBHudPlanetTag::FCardState Next = SKKBHudPlanetTag::StepCard({}, TargetOf(FVector2D(100.0, 200.0), FVector2D(30.0, 40.0)), false, 0.05f, Tuning);
			TestEqual(TEXT("offset"), Next.Offset, FVector2D(30.0, 40.0));
			TestEqual(TEXT("top left"), Next.TopLeft, FVector2D(130.0, 240.0));
			TestEqual(TEXT("opacity"), Next.Opacity, 0.2f, 1e-5f);
			TestTrue(TEXT("has position"), Next.bHasPosition);
		});

		It("follows the ideal spot at once while the offset is smoothed", [this]()
		{
			const SKKBHudPlanetTag::FCardState Next = SKKBHudPlanetTag::StepCard(ShownAt(FVector2D(0.0, 300.0), FVector2D::ZeroVector, 1.f), TargetOf(FVector2D(500.0, 300.0), FVector2D(100.0, 0.0)), false, 0.05f, Tuning);
			TestEqual(TEXT("offset part way"), Next.Offset.X, 60.0, 1e-4);
			TestEqual(TEXT("top left"), Next.TopLeft.X, 560.0, 1e-4);
			TestEqual(TEXT("top left y"), Next.TopLeft.Y, 300.0, 1e-4);
			TestEqual(TEXT("opacity"), Next.Opacity, 1.f);
		});

		It("fades out in place without a target and forgets its position once hidden", [this]()
		{
			const SKKBHudPlanetTag::FCardState Fading = SKKBHudPlanetTag::StepCard(ShownAt(FVector2D(10.0, 10.0), FVector2D(5.0, 5.0), 1.f), {}, false, 0.05f, Tuning);
			TestEqual(TEXT("in place"), Fading.TopLeft, FVector2D(10.0, 10.0));
			TestEqual(TEXT("fading"), Fading.Opacity, 0.8f, 1e-5f);
			TestFalse(TEXT("hidden"), SKKBHudPlanetTag::StepCard(ShownAt(FVector2D(10.0, 10.0), FVector2D(5.0, 5.0), 0.1f), {}, false, 0.05f, Tuning).bHasPosition);
		});

		It("dims linearly over the ship and holds the dimmed value", [this]()
		{
			const TOptional<SKKBHudPlanetTag::FPlacement> Target = TargetOf(FVector2D::ZeroVector, FVector2D::ZeroVector);
			const SKKBHudPlanetTag::FCardState Half = SKKBHudPlanetTag::StepCard(ShownAt(FVector2D::ZeroVector, FVector2D::ZeroVector, 1.f), Target, true, 0.075f, Tuning);
			TestEqual(TEXT("half way after 0.075 s"), Half.ShipDim, 0.75f, 1e-5f);
			const SKKBHudPlanetTag::FCardState Full = SKKBHudPlanetTag::StepCard(Half, Target, true, 0.075f, Tuning);
			TestEqual(TEXT("dimmed after 0.15 s"), Full.ShipDim, 0.5f, 1e-5f);
			TestEqual(TEXT("not below the dimmed value"), SKKBHudPlanetTag::StepCard(Full, Target, true, 0.1f, Tuning).ShipDim, 0.5f, 1e-5f);
		});

		It("returns to 1 in OverShipFadeSeconds once clear of the ship", [this]()
		{
			const TOptional<SKKBHudPlanetTag::FPlacement> Target = TargetOf(FVector2D::ZeroVector, FVector2D::ZeroVector);
			SKKBHudPlanetTag::FCardState Dimmed = ShownAt(FVector2D::ZeroVector, FVector2D::ZeroVector, 1.f);
			Dimmed.ShipDim = 0.5f;
			const SKKBHudPlanetTag::FCardState Half = SKKBHudPlanetTag::StepCard(Dimmed, Target, false, 0.075f, Tuning);
			TestEqual(TEXT("half way after 0.075 s"), Half.ShipDim, 0.75f, 1e-5f);
			TestEqual(TEXT("clear after 0.15 s"), SKKBHudPlanetTag::StepCard(Half, Target, false, 0.075f, Tuning).ShipDim, 1.f, 1e-5f);
			TestEqual(TEXT("not above 1"), SKKBHudPlanetTag::StepCard(Dimmed, Target, false, 1.f, Tuning).ShipDim, 1.f, 1e-5f);
		});

		It("takes the dim at once for a new card over the ship", [this]()
		{
			const SKKBHudPlanetTag::FCardState Next = SKKBHudPlanetTag::StepCard({}, TargetOf(FVector2D::ZeroVector, FVector2D::ZeroVector), true, 0.01f, Tuning);
			TestEqual(TEXT("ship dim"), Next.ShipDim, 0.5f, 1e-5f);
		});

		It("keeps its ship dim without a target while the opacity fades", [this]()
		{
			SKKBHudPlanetTag::FCardState Dimmed = ShownAt(FVector2D(10.0, 10.0), FVector2D::ZeroVector, 1.f);
			Dimmed.ShipDim = 0.5f;
			const SKKBHudPlanetTag::FCardState Next = SKKBHudPlanetTag::StepCard(Dimmed, {}, false, 0.05f, Tuning);
			TestEqual(TEXT("ship dim"), Next.ShipDim, 0.5f, 1e-5f);
			TestEqual(TEXT("opacity"), Next.Opacity, 0.8f, 1e-5f);
		});

		It("takes the dim at once when OverShipFadeSeconds is 0", [this]()
		{
			FSKKBHudPlanetTagTuning Instant;
			Instant.OverShipFadeSeconds = 0.f;
			const TOptional<SKKBHudPlanetTag::FPlacement> Target = TargetOf(FVector2D::ZeroVector, FVector2D::ZeroVector);
			const SKKBHudPlanetTag::FCardState Dimmed = SKKBHudPlanetTag::StepCard(ShownAt(FVector2D::ZeroVector, FVector2D::ZeroVector, 1.f), Target, true, 0.01f, Instant);
			TestEqual(TEXT("dimmed"), Dimmed.ShipDim, 0.5f, 1e-5f);
			TestEqual(TEXT("cleared"), SKKBHudPlanetTag::StepCard(Dimmed, Target, false, 0.01f, Instant).ShipDim, 1.f, 1e-5f);
		});
	});

	Describe("CoversShip", [this]()
	{
		const TOptional<FBox2D> Ship = FBox2D(FVector2D(900.0, 500.0), FVector2D(1000.0, 600.0));

		It("is true when the card overlaps the ship box", [this, Ship]()
		{
			TestTrue(TEXT("overlap"), SKKBHudPlanetTag::CoversShip(FVector2D(800.0, 450.0), CardSize, Ship));
		});

		It("is false when the card only touches the ship box", [this, Ship]()
		{
			TestFalse(TEXT("touching right edge"), SKKBHudPlanetTag::CoversShip(FVector2D(1000.0, 500.0), CardSize, Ship));
			TestFalse(TEXT("touching bottom edge"), SKKBHudPlanetTag::CoversShip(FVector2D(900.0, 600.0), CardSize, Ship));
		});

		It("is false without a ship box", [this]()
		{
			TestFalse(TEXT("no box"), SKKBHudPlanetTag::CoversShip(FVector2D(800.0, 450.0), CardSize, {}));
		});

		It("does not count the shadow area", [this, Ship]()
		{
			// Card right edge is 2 units left of the ship; its 4-unit shadow would reach 2 units into it.
			TestFalse(TEXT("only the shadow reaches the ship"), SKKBHudPlanetTag::CoversShip(FVector2D(900.0 - CardSize.X - 2.0, 500.0), CardSize, Ship));
		});
	});
}

#endif
