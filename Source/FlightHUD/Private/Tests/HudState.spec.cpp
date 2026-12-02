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
	TestEqual(TEXT("mult rounds 1.25 up"), FHudFormat::Mult(1.25f), FString(TEXT("1.3")));
	TestEqual(TEXT("mult rounds 2.25 up"), FHudFormat::Mult(2.25f), FString(TEXT("2.3")));
	TestEqual(TEXT("mult rounds 1.75 up"), FHudFormat::Mult(1.75f), FString(TEXT("1.8")));
	TestEqual(TEXT("mult shows the cap as 5.0"), FHudFormat::Mult(5.f), FString(TEXT("5.0")));
	TestEqual(TEXT("ghost is signed and grouped"), FHudFormat::Ghost(1200.f), FString(TEXT("+1,200")));
	TestEqual(TEXT("round time shows a full minute"), FHudFormat::RoundTime(60.f), FString(TEXT("01:00.000")));
	TestEqual(TEXT("round time keeps milliseconds"), FHudFormat::RoundTime(134.221f), FString(TEXT("02:14.221")));
	TestEqual(TEXT("round time pads seconds and milliseconds"), FHudFormat::RoundTime(7.25f), FString(TEXT("00:07.250")));
	TestEqual(TEXT("round time shows the design length"), FHudFormat::RoundTime(180.f), FString(TEXT("03:00.000")));
	TestEqual(TEXT("round time below half a millisecond is zero"), FHudFormat::RoundTime(0.0004f), FString(TEXT("00:00.000")));
	TestEqual(TEXT("negative round time is zero"), FHudFormat::RoundTime(-1.f), FString(TEXT("00:00.000")));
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

	// A settle ends the rows the combo belonged to; rows pushed while its ghost is up are dropped.
	FHudComboState Settled;
	for (int32 Number = 1; Number <= 3; ++Number)
	{
		Settled.Push({ FString::Printf(TEXT("E%d"), Number), 100.f, EHudEventKind::NearMiss, 1 });
	}
	Settled.Update(0.f, 0.f, 300.f, 1.f);
	TestEqual(TEXT("one row is shown before the settle"), Settled.Events.Num(), 1);
	Settled.Settle(300.f, false);
	TestTrue(TEXT("a settle raises the ghost"), Settled.bGhost);
	TestTrue(TEXT("a settle clears the shown rows"), Settled.Events.IsEmpty());
	TestTrue(TEXT("a settle clears the queued rows"), Settled.PendingEvents.IsEmpty());
	TestEqual(TEXT("a settle clears the row cooldown"), Settled.EventCooldown, 0.f, 0.001f);
	Settled.Push({ TEXT("NEW"), 100.f, EHudEventKind::NearMiss, 1 });
	Settled.Update(0.f, 300.f, 0.f, 1.f);
	TestTrue(TEXT("a row pushed during the ghost does not show"), Settled.Events.IsEmpty());
	TestTrue(TEXT("a row pushed during the ghost is not queued"), Settled.PendingEvents.IsEmpty());
	Settled.Update(Settled.Tuning.GhostLife, 300.f, 0.f, 1.f);
	TestFalse(TEXT("the ghost lands"), Settled.bGhost);
	Settled.Update(0.f, 300.f, 0.f, 1.f);
	TestTrue(TEXT("no row shows after the landing"), Settled.Events.IsEmpty());
	Settled.Update(Settled.Tuning.EventInterval, 300.f, 0.f, 1.f);
	TestTrue(TEXT("no row follows later either"), Settled.Events.IsEmpty());

	Settled.Push({ TEXT("AFTER"), 100.f, EHudEventKind::NearMiss, 1 });
	Settled.Update(0.f, 300.f, 0.f, 1.f);
	if (TestEqual(TEXT("a row pushed after the landing shows at once"), Settled.Events.Num(), 1))
	{
		TestTrue(TEXT("the row shown after the landing is the new one"), Settled.Events[0].Text.StartsWith(TEXT("AFTER")));
	}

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
	TestEqual(TEXT("a locked ring holds its angle"), FHudAimState::Spin(2.f), 180.f, 0.001f);

	FHudAimState Aim;
	const FHudAimRing Ring{ FVector2f(100.f, 100.f), 20.f, 0.3f };
	Aim.Update(TConstArrayView<FHudAimRing>(&Ring, 1));
	TestEqual(TEXT("a ring shows the feed's age"), Aim.Rings[0].Age, 0.3f, 0.001f);
	Aim.Update(TConstArrayView<FHudAimRing>(&Ring, 1));
	TestEqual(TEXT("the HUD does not age a ring on its own"), Aim.Rings[0].Age, 0.3f, 0.001f);
	Aim.Update(TConstArrayView<FHudAimRing>());
	TestTrue(TEXT("rings the feed no longer lists are dropped"), Aim.Rings.IsEmpty());

	// A new session restarts the HUD from the frame's energy and forgets the old combo, rows, ghost and rings.
	FHudAimState OldAim;
	const FHudAimRing Locked{ FVector2f(10.f, 10.f), 4.f, 1.f };
	OldAim.Update(TConstArrayView<FHudAimRing>(&Locked, 1));
	FHudInstrumentState OldInstrument;
	OldInstrument.DisplayEnergy = 0.9f;

	// A ghost: the reset clears it.
	FHudComboState GhostSession;
	GhostSession.Settle(100.f, false);
	GhostSession.Update(0.f, 100.f, 0.f, 1.f);
	TestTrue(TEXT("the reset test has a ghost to clear"), GhostSession.bGhost);
	HudResetForNewSession(GhostSession, OldAim, OldInstrument, 0.2f);
	TestFalse(TEXT("a new session has no ghost"), GhostSession.bGhost);
	TestTrue(TEXT("a new session has no rows"), GhostSession.Events.IsEmpty());
	TestTrue(TEXT("a new session has no queued rows"), GhostSession.PendingEvents.IsEmpty());

	// No ghost, one row shown and one queued: the reset clears both lists.
	FHudComboState RowSession;
	RowSession.Push({ TEXT("SHOWN"), 100.f, EHudEventKind::NearMiss, 1 });
	RowSession.Push({ TEXT("QUEUED"), 100.f, EHudEventKind::NearMiss, 1 });
	RowSession.Update(0.f, 0.f, 0.f, 1.f);
	TestTrue(TEXT("the reset test has a shown row to clear"), !RowSession.Events.IsEmpty());
	TestTrue(TEXT("the reset test has a queued row to clear"), !RowSession.PendingEvents.IsEmpty());
	HudResetForNewSession(RowSession, OldAim, OldInstrument, 0.2f);
	TestFalse(TEXT("a new session has no ghost"), RowSession.bGhost);
	TestTrue(TEXT("a new session has no rows"), RowSession.Events.IsEmpty());
	TestTrue(TEXT("a new session has no queued rows"), RowSession.PendingEvents.IsEmpty());
	TestEqual(TEXT("a new session has no row cooldown"), RowSession.EventCooldown, 0.f, 0.001f);

	TestTrue(TEXT("a new session has no rings"), OldAim.Rings.IsEmpty());
	TestEqual(TEXT("a new session starts the energy from the frame"), OldInstrument.DisplayEnergy, 0.2f, 0.001f);

	// A combo opened behind a ghost is not on screen yet: its pool stays current, its event rows are dropped,
	// and the landing shows the current state. Scoring is untouched; only the HUD's display waits.
	{
		FHudComboState GhostPoolCurrent;
		GhostPoolCurrent.Settle(100.f, false);
		GhostPoolCurrent.Update(0.1f, 100.f, 300.f, 2.f);
		TestEqual(TEXT("the hidden combo's pool is current at once"),
			GhostPoolCurrent.DisplayPool(), 300.f, 0.001f);
	}
	{
		FHudComboState GhostRowsDropped;
		GhostRowsDropped.Settle(100.f, false);
		GhostRowsDropped.Push({ TEXT("A"), 100.f, EHudEventKind::NearMiss, 1 });
		GhostRowsDropped.Push({ TEXT("B"), 100.f, EHudEventKind::NearMiss, 1 });
		GhostRowsDropped.Update(0.1f, 100.f, 0.f, 1.f);
		TestTrue(TEXT("no row shows while the ghost is up"), GhostRowsDropped.Events.IsEmpty());
		TestTrue(TEXT("no row waits while the ghost is up"), GhostRowsDropped.PendingEvents.IsEmpty());
		GhostRowsDropped.Update(GhostRowsDropped.Tuning.GhostLife, 100.f, 0.f, 1.f);
		TestFalse(TEXT("the ghost lands"), GhostRowsDropped.bGhost);
		TestTrue(TEXT("the dropped rows never show at the landing"), GhostRowsDropped.Events.IsEmpty());
		TestTrue(TEXT("the dropped rows are never queued"), GhostRowsDropped.PendingEvents.IsEmpty());
	}
	{
		// The widget pushes this frame's events before it settles; the settle clears what was pushed that frame.
		FHudComboState GhostSettleOrder;
		GhostSettleOrder.Push({ TEXT("BEFORE"), 100.f, EHudEventKind::NearMiss, 1 });
		GhostSettleOrder.Settle(100.f, false);
		GhostSettleOrder.Update(0.f, 100.f, 0.f, 1.f);
		TestTrue(TEXT("a row pushed before the settle never shows"), GhostSettleOrder.Events.IsEmpty());
		TestTrue(TEXT("a row pushed before the settle is not queued"), GhostSettleOrder.PendingEvents.IsEmpty());
	}
	{
		FHudComboState GhostLandingRow;
		GhostLandingRow.Settle(100.f, false);
		GhostLandingRow.Update(GhostLandingRow.Tuning.GhostLife - 0.05f, 100.f, 0.f, 1.f);
		TestTrue(TEXT("the ghost is still up before the landing"), GhostLandingRow.bGhost);
		GhostLandingRow.Push({ TEXT("LANDING"), 100.f, EHudEventKind::NearMiss, 1 });
		TestTrue(TEXT("a row pushed on the landing frame is dropped"), GhostLandingRow.PendingEvents.IsEmpty());
		GhostLandingRow.Update(0.05f, 100.f, 0.f, 1.f);
		TestFalse(TEXT("the ghost lands on that frame"), GhostLandingRow.bGhost);
		TestTrue(TEXT("the landing-frame row never shows"), GhostLandingRow.Events.IsEmpty());
	}
	{
		FHudComboState GhostLandingPool;
		GhostLandingPool.Settle(100.f, false);
		GhostLandingPool.Update(GhostLandingPool.Tuning.GhostLife - 0.05f, 100.f, 0.f, 1.f);
		TestTrue(TEXT("the ghost is still up just before the landing"), GhostLandingPool.bGhost);
		GhostLandingPool.Update(0.05f, 100.f, 500.f, 1.f);
		TestFalse(TEXT("the ghost lands on that frame"), GhostLandingPool.bGhost);
		TestEqual(TEXT("the landing frame shows the current pool"),
			GhostLandingPool.DisplayPool(), 500.f, 0.001f);

		GhostLandingPool.Update(GhostLandingPool.Tuning.PoolCountTime * 0.5f, 100.f, 700.f, 1.f);
		const float GhostLandingPoolValue = GhostLandingPool.DisplayPool();
		TestTrue(TEXT("the pool counts up again after the landing"),
			GhostLandingPoolValue > 500.f && GhostLandingPoolValue < 700.f);
	}
	{
		FHudComboState GhostHiddenSettle;
		GhostHiddenSettle.Settle(100.f, false);
		GhostHiddenSettle.Update(0.1f, 100.f, 300.f, 1.f);
		GhostHiddenSettle.Push({ TEXT("HIDDEN"), 100.f, EHudEventKind::NearMiss, 1 });
		GhostHiddenSettle.Settle(600.f, false);
		TestEqual(TEXT("the new ghost counts from the hidden combo's pool"),
			GhostHiddenSettle.GhostValue(), 300.f, 0.001f);
		TestTrue(TEXT("the hidden combo leaves no row behind"), GhostHiddenSettle.PendingEvents.IsEmpty());
		GhostHiddenSettle.Update(GhostHiddenSettle.Tuning.GhostLife, 600.f, 0.f, 1.f);
		TestFalse(TEXT("the hidden combo's ghost lands"), GhostHiddenSettle.bGhost);
		GhostHiddenSettle.Update(0.f, 600.f, 0.f, 1.f);
		TestTrue(TEXT("no row appears from the hidden combo"), GhostHiddenSettle.Events.IsEmpty());
	}
	{
		// One ghost has a hidden combo running behind it, the other has none; the ghost itself must not change.
		FHudComboState GhostComboTiming;
		FHudComboState GhostPlainTiming;
		GhostComboTiming.Settle(1000.f, true);
		GhostPlainTiming.Settle(1000.f, true);
		GhostComboTiming.Push({ TEXT("HIDDEN"), 100.f, EHudEventKind::NearMiss, 1 });
		GhostComboTiming.Update(0.25f, 1000.f, 300.f, 2.f);
		GhostPlainTiming.Update(0.25f, 1000.f, 0.f, 1.f);
		GhostComboTiming.Update(0.25f, 1000.f, 300.f, 2.f);
		GhostPlainTiming.Update(0.25f, 1000.f, 0.f, 1.f);
		TestTrue(TEXT("the hidden combo really changes the pool"),
			FMath::Abs(GhostComboTiming.DisplayPool() - GhostPlainTiming.DisplayPool()) > 1.f);
		TestTrue(TEXT("the hidden combo's row was dropped"), GhostComboTiming.PendingEvents.IsEmpty());
		TestTrue(TEXT("the hidden combo's row is not shown either"), GhostComboTiming.Events.IsEmpty());

		TestEqual(TEXT("the hidden combo's ghost fly at 0.5"),
			GhostComboTiming.GhostFly(), GhostPlainTiming.GhostFly(), 0.001f);
		TestEqual(TEXT("the hidden combo's ghost opacity at 0.5"),
			GhostComboTiming.GhostOpacity(), GhostPlainTiming.GhostOpacity(), 0.001f);
		TestEqual(TEXT("the hidden combo's ghost count at 0.5"),
			GhostComboTiming.GhostValue(), GhostPlainTiming.GhostValue(), 0.001f);
		TestEqual(TEXT("the hidden combo's total hold at 0.5"),
			GhostComboTiming.TotalHold, GhostPlainTiming.TotalHold, 0.001f);

		GhostComboTiming.Update(0.25f, 1000.f, 300.f, 1.f);
		GhostPlainTiming.Update(0.25f, 1000.f, 0.f, 1.f);
		TestEqual(TEXT("the hidden combo's ghost fly at 0.75"),
			GhostComboTiming.GhostFly(), GhostPlainTiming.GhostFly(), 0.001f);
		TestEqual(TEXT("the hidden combo's ghost opacity at 0.75"),
			GhostComboTiming.GhostOpacity(), GhostPlainTiming.GhostOpacity(), 0.001f);
		TestEqual(TEXT("the hidden combo's ghost count at 0.75"),
			GhostComboTiming.GhostValue(), GhostPlainTiming.GhostValue(), 0.001f);
		TestEqual(TEXT("the hidden combo's total hold at 0.75"),
			GhostComboTiming.TotalHold, GhostPlainTiming.TotalHold, 0.001f);

		GhostComboTiming.Update(1.f, 1000.f, 300.f, 1.f);
		GhostPlainTiming.Update(1.f, 1000.f, 0.f, 1.f);
		TestEqual(TEXT("the hidden combo's ghost fly after the landing"),
			GhostComboTiming.GhostFly(), GhostPlainTiming.GhostFly(), 0.001f);
		TestEqual(TEXT("the hidden combo's ghost opacity after the landing"),
			GhostComboTiming.GhostOpacity(), GhostPlainTiming.GhostOpacity(), 0.001f);
		TestEqual(TEXT("the hidden combo's ghost count after the landing"),
			GhostComboTiming.GhostValue(), GhostPlainTiming.GhostValue(), 0.001f);
		TestEqual(TEXT("the hidden combo's total hold after the landing"),
			GhostComboTiming.TotalHold, GhostPlainTiming.TotalHold, 0.001f);
	}

	// The guards the fix series added, pinned so they stay.
	TestEqual(TEXT("a non-finite projection falls back to the ring floor"), FHudAimState::Radius(std::numeric_limits<float>::quiet_NaN(), 2.f), 12.f, 0.001f);
	TestEqual(TEXT("the ring is the planet's size times the ratio, plus the clearance"), FHudAimState::Radius(50.f, 2.f), 106.f, 0.001f);
	TestEqual(TEXT("a far planet's ring keeps the floor"), FHudAimState::Radius(2.f, 2.f), 12.f, 0.001f);
	{
		FHudComboState NoBlink;
		NoBlink.Tuning.TimerBlinkPeriod = 0.f;
		TestEqual(TEXT("no blink period leaves the timer bar at full alpha"), NoBlink.TimerAlpha(0.f), 1.f, 0.001f);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
