#include "Misc/AutomationTest.h"
#include "UI/HudState.h"

#include <limits>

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

	// Wrapping and the compass index.
	TestEqual(TEXT("wrap 190"), FHudMath::Wrap180(190.f), -170.f, 0.001f);
	TestEqual(TEXT("wrap -180 stays positive"), FHudMath::Wrap180(-180.f), 180.f, 0.001f);
	TestEqual(TEXT("compass -45"), FHudFormat::Compass(-45.f), FString(TEXT("NW")));
	TestEqual(TEXT("compass 405"), FHudFormat::Compass(405.f), FString(TEXT("NE")));
	TestEqual(TEXT("compass 80 rounds to east"), FHudFormat::Compass(80.f), FString(TEXT("E")));
	TestEqual(TEXT("compass 359 rounds to north"), FHudFormat::Compass(359.f), FString(TEXT("N")));

	// Three count-ups in turn: the pool, the ghost from the pool to the settled score, the total once the ghost lands.
	FHudComboState Combo;
	Combo.Update(0.f, 0.f, 700.f, 1.5f);
	TestEqual(TEXT("the pool counts from zero"), Combo.DisplayPool(), 0.f, 0.001f);
	Combo.Update(Combo.Tuning.PoolCountTime * 0.5f, 0.f, 700.f, 1.5f);
	TestTrue(TEXT("the pool is counting"), Combo.DisplayPool() > 0.f && Combo.DisplayPool() < 700.f);
	Combo.Update(Combo.Tuning.PoolCountTime * 0.5f, 0.f, 700.f, 1.5f);
	TestEqual(TEXT("the pool reaches its value"), Combo.DisplayPool(), 700.f, 0.01f);

	Combo.Settle(1050.f, false);
	TestEqual(TEXT("the ghost starts at the pool"), Combo.GhostValue(), 700.f, 0.01f);
	Combo.Update(Combo.Tuning.GhostCountTime, 1050.f, 0.f, 1.f);
	TestEqual(TEXT("the ghost reaches the settled score"), Combo.GhostValue(), 1050.f, 0.01f);
	TestEqual(TEXT("the pool drops at once when the combo ends"), Combo.DisplayPool(), 0.f, 0.001f);
	TestEqual(TEXT("the ghost holds on the row after counting"), Combo.GhostFly(), 0.f, 0.001f);
	TestEqual(TEXT("the total waits for the ghost"), Combo.DisplayTotal(), 0.f, 0.001f);

	Combo.Update(0.35f, 1050.f, 0.f, 1.f);
	TestTrue(TEXT("ghost is flying at 0.75"), Combo.GhostFly() > 0.f && Combo.GhostFly() < 1.f);
	TestTrue(TEXT("ghost has faded at 0.75"), Combo.GhostOpacity() < 1.f);
	TestEqual(TEXT("the total waits while the ghost flies"), Combo.DisplayTotal(), 0.f, 0.001f);

	Combo.Update(0.15f, 1050.f, 0.f, 1.f);
	TestFalse(TEXT("ghost is gone at 0.9"), Combo.bGhost);
	Combo.Update(Combo.Tuning.TotalCountTime * 0.5f, 1050.f, 0.f, 1.f);
	TestTrue(TEXT("the total is counting after the landing"), Combo.DisplayTotal() > 0.f && Combo.DisplayTotal() < 1050.f);
	Combo.Update(Combo.Tuning.TotalCountTime * 0.5f, 1050.f, 0.f, 1.f);
	TestEqual(TEXT("the total reaches the score"), Combo.DisplayTotal(), 1050.f, 0.01f);

	// A burst of five events in one frame is shown one row per interval, three rows at most, newest on top.
	FHudComboState Burst;
	for (int32 Number = 1; Number <= 5; ++Number)
	{
		Burst.Push({ FString::Printf(TEXT("E%d"), Number), 100.f, EHudEventKind::NearMiss, 1 });
	}
	Burst.Update(0.f, 0.f, 0.f, 1.f);
	TestEqual(TEXT("a burst shows one row at first"), Burst.Events.Num(), 1);
	for (int32 Interval = 0; Interval < 4; ++Interval)
	{
		Burst.Update(Burst.Tuning.EventInterval, 0.f, 0.f, 1.f);
	}
	TestEqual(TEXT("the burst never shows more than three rows"), Burst.Events.Num(), 3);
	TestTrue(TEXT("the last of the burst is on top"), Burst.Events[0].Text.StartsWith(TEXT("E5")));
	TestTrue(TEXT("older rows are smaller"), Burst.EventScale(Burst.Events[2]) < Burst.EventScale(Burst.Events[1]));

	// The timing comes from the tuning, so a config asset can change it.
	FHudComboState Slow;
	Slow.Tuning.GhostLife = 2.f;
	Slow.Settle(100.f, false);
	Slow.Update(1.f, 100.f, 0.f, 1.f);
	TestTrue(TEXT("a longer ghost life keeps the ghost"), Slow.bGhost);
	TestEqual(TEXT("a longer ghost life keeps the total waiting"), Slow.DisplayTotal(), 0.f, 0.001f);
	Slow.Update(1.f, 100.f, 0.f, 1.f);
	TestFalse(TEXT("the ghost lands at the tuned life"), Slow.bGhost);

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

	// The guards the fix series added, pinned so they stay.
	TestEqual(TEXT("a non-finite projection falls back to the ring floor"), FHudAimState::Radius(std::numeric_limits<float>::quiet_NaN()), 12.f, 0.001f);
	{
		FHudComboState NoBlink;
		NoBlink.Tuning.TimerBlinkPeriod = 0.f;
		TestEqual(TEXT("no blink period leaves the timer bar at full alpha"), NoBlink.TimerAlpha(0.f), 1.f, 0.001f);
	}
	{
		FHudAimState IdentityLess;
		const FHudAimRing First{ INDEX_NONE, FVector2f(10.f, 10.f), 4.f, 0.f };
		const FHudAimRing Second{ INDEX_NONE, FVector2f(30.f, 10.f), 4.f, 0.5f };
		IdentityLess.Update(0.f, { First, Second });
		IdentityLess.Update(1.f, { First, Second });
		TestEqual(TEXT("the first identity-less ring ages on its own"), IdentityLess.Rings[0].Age, 1.f, 0.001f);
		TestEqual(TEXT("the second identity-less ring does not inherit the first's age"), IdentityLess.Rings[1].Age, 1.5f, 0.001f);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
