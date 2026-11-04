#include "Misc/AutomationTest.h"
#include "UI/HudState.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudStateTest, "FlightHUD.Hud.State",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHudStateTest::RunTest(const FString& Parameters)
{
	// Formatting, contract §12.
	TestEqual(TEXT("heading rounds past 360 back to zero"), FHudFormat::Heading(359.7f), FString(TEXT("000")));
	TestEqual(TEXT("speed keeps one decimal"), FHudFormat::Speed(62.54f), FString(TEXT("62.5")));
	TestEqual(TEXT("radius pads to three digits"), FHudFormat::Radius(18.f), FString(TEXT("018")));
	TestEqual(TEXT("score has thousands separators"), FHudFormat::Score(1250.f), FString(TEXT("1,250")));
	TestEqual(TEXT("mult keeps one decimal"), FHudFormat::Mult(2.549f), FString(TEXT("2.5")));
	TestEqual(TEXT("ghost is signed and grouped"), FHudFormat::Ghost(1200.f), FString(TEXT("+1,200")));
	TestEqual(TEXT("delivery chain"), FHudFormat::EventLine({ TEXT("納品"), 200.f, EHudEventKind::Delivery, 3 }), FString(TEXT("納品 +200 ×3")));
	TestEqual(TEXT("a single delivery has no chain"), FHudFormat::EventLine({ TEXT("納品"), 200.f, EHudEventKind::Delivery, 1 }), FString(TEXT("納品 +200")));

	const TArray<FHudEventLine> Merged = {
		{ TEXT("納品"), 200.f, EHudEventKind::Delivery, 1 },
		{ TEXT("ニアミス"), 200.f, EHudEventKind::NearMiss, 1 },
	};
	TestEqual(TEXT("merged events join labels then sum"), FHudFormat::MergeEvents(Merged), FString(TEXT("納品 + ニアミス +400")));

	// Wrapping and the compass index.
	TestEqual(TEXT("wrap 190"), FHudMath::Wrap180(190.f), -170.f, 0.001f);
	TestEqual(TEXT("wrap -180 stays positive"), FHudMath::Wrap180(-180.f), 180.f, 0.001f);
	TestEqual(TEXT("compass -45"), FHudFormat::Compass(-45.f), FString(TEXT("NW")));
	TestEqual(TEXT("compass 405"), FHudFormat::Compass(405.f), FString(TEXT("NE")));

	// The settle ghost: still, then flying, then gone.
	FHudComboState Combo;
	Combo.Settle(400.f, false);
	Combo.Update(0.4f, 850.f, 1.f);
	TestTrue(TEXT("ghost is still on the row at 0.4"), Combo.bGhost);
	TestEqual(TEXT("ghost is opaque at 0.4"), Combo.GhostOpacity(), 1.f, 0.001f);
	TestEqual(TEXT("ghost has not moved at 0.4"), Combo.GhostY(), FHudComboState::RowY, 0.001f);

	Combo.Update(0.15f, 850.f, 1.f);
	TestTrue(TEXT("ghost is flying at 0.55"), Combo.GhostFly() > 0.f && Combo.GhostFly() < 1.f);
	TestTrue(TEXT("ghost has faded at 0.55"), Combo.GhostOpacity() < 1.f);
	TestTrue(TEXT("ghost has risen at 0.55"), Combo.GhostY() < FHudComboState::RowY);

	Combo.Update(0.15f, 850.f, 1.f);
	TestFalse(TEXT("ghost is gone at 0.7"), Combo.bGhost);

	const float Before = Combo.DisplayTotal;
	Combo.Update(0.1f, 1250.f, 1.f);
	TestTrue(TEXT("the total chases the score once the ghost has landed"), Combo.DisplayTotal > Before);

	// The energy bar takes one time constant to cover 63.2% of a full jump.
	FHudInstrumentState Energy;
	Energy.DisplayEnergy = 0.f;
	Energy.Update(1.f, 0.25f);
	TestEqual(TEXT("one time constant"), Energy.DisplayEnergy, 0.632f, 0.01f);

	// Ring acquisition.
	TestEqual(TEXT("a fresh ring is five times too big"), FHudAimState::Scale(0.f), 5.f, 0.001f);
	TestEqual(TEXT("a fresh ring is invisible"), FHudAimState::Opacity(0.f), 0.f, 0.001f);
	TestEqual(TEXT("the fade is done at 0.2"), FHudAimState::Opacity(0.2f), 1.f, 0.001f);
	TestEqual(TEXT("a full age ring is at its size"), FHudAimState::Scale(1.f), 1.f, 0.001f);
	TestFalse(TEXT("a ring is not locked before one second"), FHudAimState::IsLocked(0.9f));
	TestTrue(TEXT("a ring locks at one second"), FHudAimState::IsLocked(1.f));

	FHudAimState Aim;
	const FHudAimRing Ring{ 7, FVector2f(100.f, 100.f), 20.f, 0.f };
	Aim.Update(0.5f, TConstArrayView<FHudAimRing>(&Ring, 1));
	TestEqual(TEXT("a new ring starts at zero"), Aim.Rings[0].Age, 0.f, 0.001f);
	Aim.Update(0.5f, TConstArrayView<FHudAimRing>(&Ring, 1));
	TestEqual(TEXT("a tracked ring ages"), Aim.Rings[0].Age, 0.5f, 0.001f);
	Aim.Update(0.5f, TConstArrayView<FHudAimRing>());
	TestTrue(TEXT("rings the feed no longer lists are dropped"), Aim.Rings.IsEmpty());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
