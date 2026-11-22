# Score and combo

`USKKBScoreComponent` lives on every SKKB ship (`ASKKBShipPawn::GetScoreComponent()`), ticks after the ship so
it reads that frame's flight, and runs the score and combo rules of
[issue #8](https://github.com/HAL-205-Mirai/seikan-kyubin/issues/8): flight income follows the speed tier (nothing
under 5 m/s, then 5, 15, 40 and 60 points/s at 5, 50, 80 and 95 m/s) straight into the total and the energy (the same
rate, less the afterburner's 110 points/s while it is lit); near misses (200, or 300 while the afterburner is lit,
passing within 3 m of a body at 30 m/s or more), sharp turns (100 for 30 degrees at 75 % of the reachable turn rate,
0.6 s cooldown), drifts (50 per second, paid once when the drift ends) and deliveries (400 times the chain count) add
their base to the pool, the energy and the multiplier (1.00 to 5.00 in steps of 0.25, or 0.5 for a delivery) and open
or refresh a 3 s combo window; when the window runs out, a planet is newly hit, or the match ends, the pool is paid
out as `round(pool x mult)` into the total, the pool empties and the multiplier returns to 1. A new planet contact
interrupts the combo; `ResetTo` zeroes everything, total and energy included; and the rules themselves
(`ScoreComboRules.*`, `ScoreNearMiss.cpp`) are plain functions with no UObject, world or HUD type, so they run and
test without an engine world. The rules are a port of the prototype's `scoring.ts`. The issue has the tables; the
decisions made beyond them are listed in the pull request that closed the issue.

## Tuning

The numbers are a `USKKBScoreTuning` asset, `/Game/Score/DA_ScoreTuning`, found through `Config/DefaultGame.ini`
(`[/Script/SeikanKyubin.SKKBScoreComponent] TuningAsset=`). The component reads the asset every step, so an edit in
the editor applies on the next step of a running PIE session; a missing or failed load logs one error under
`LogSKKBScore` and falls back to `FSKKBScoreParams`' C++ defaults. Edit the asset, not the C++ defaults, for a
tuning pass. The details panel groups its fields as Combo, Speed Income, Near Miss, Sharp Turn, Drift, Delivery,
Energy (then Other), and [the Japanese designers' guide in the ship README](../Ship/README.md#日本語の使い方) covers
this asset too.

Three numbers stay in `SKKBScoreComponent.cpp`, because they guard the input rather than shape the feel: a step's
movement counts as a jump, and skips the near-miss sweep, past `max(2 x speed x dt, 1 m)`, and near-miss targets,
planets and tagged actors alike, are rescanned once a second.

Two rules are knobs, deliberately numbers rather than code:

- **The per-event rows.** `NearMiss`, `SharpTurn`, `Drift` and `Delivery` each carry `BasePoints`, `MultStep` and
  `bRefreshesWindow`. Turning `SharpTurn.bRefreshesWindow` off, for example, makes a held turn stop renewing the
  combo (the design's first feel experiment).
- **`InterruptPayoutRatio`.** The share of the pool an interrupt settle pays, 1.0 by default. Lowering it makes a
  crash hurt more without touching the rules.

Changing either knob's *default* away from 1.0 / `true` is a feel experiment, not a rules fix: agree it with the
leader before it becomes the shipped value. Only one spec pins the C++ defaults; the rest write their numbers out in
`Tests/ScoreTestParams.h`, so a tuning change touches one test.

## Deliveries (#14)

Call `NotifyDelivery()` on the component — the Blueprint node is **Notify Delivery**. It only counts; the delivery is
applied at the next step, where each one pays `Delivery.BasePoints x n` with `n` the running chain count (400, then
800, ...), adds another `MultStep` and refreshes the window. The chain resets when the combo settles or the score
resets.

```cpp
if (USKKBScoreComponent* Score = Ship->GetScoreComponent())
{
	Score->NotifyDelivery();
}
```

## Match end

`SettleMatchEnd()` pays an open combo out as a `MatchEnd` settle and does nothing when the combo is closed. There is
no caller yet; the race flow will call it.

## Near-miss targets

Every `APlanet` and `AStar` is a near-miss body; a planet's radius is `GetCollisionRadiusCm()`, a star's is
`GetBodyRadiusCm()` (not its glow), and an ordinary tagged actor is measured from the bounds sphere of its largest
primitive, chosen at each rescan. A tagged breakable is measured from its configured collider; if it has several
breakable components, the first component returned by the actor supplies the scoring collider and a break of any
component suppresses the actor's held miss. Tag any other actor —
debris, cargo, a race gate — with `NearMissTarget` (the tag is `SKKBScoreTags::NearMissTarget` in
`SKKBScoreComponent.h`) to make it a target. Contact with a target latches it, so the pass that follows the touch
cannot score; a tagged target never interrupts the combo. A target that is destroyed or untagged drops its latch at
the next rescan.

A target with a `USKKBBreakableComponent` (an asteroid) is a breakable body, and a rock the ship smashes never pays a
near miss. The ship's breaker only breaks a rock once its sweep touches it, but the near-miss band (3 m) is entered
several frames earlier, so the score cannot pay at the band's edge. It holds a breakable body's near miss instead
(`FScoreComboState::HeldNearMisses`, with the afterburner state it was earned at) and decides when the ship leaves the
band: it is dropped if the rock broke by then and paid if the rock is whole. A real near miss on a rock therefore pays
the moment the ship is clear of the band, about 0.1 s after the closest approach at 40 m/s, at the base it was earned at.
A break is recorded by actor identity before break listeners run, so destroying or untagging the actor cannot turn a
hit into a miss. A broken rock is out of the target list at once (`BuildBodies` skips it and passes its id as `BrokenBodyIds`), a held
near miss whose rock left the targets without breaking is paid, a jump (`bSweepValid` false) keeps holding, and a
reset forgets what is held. A ship that stays inside the band of a rock it neither breaks nor leaves does not collect
it. Planets, stars and other tagged targets are unchanged: they pay at the band's edge.

## Audio and effects

Three `BlueprintAssignable` delegates carry everything a sound or effect needs; nothing is bound in this change yet.
A C++ listener binds them with a `UFUNCTION` handler:

```cpp
// UMyAudioComponent.h
UFUNCTION()
void HandleScoreEvent(ESKKBScoreEventKind Kind, float Base, double PoolAfter, float MultAfter, int32 Chain);
UFUNCTION()
void HandleScoreSettled(ESKKBSettleKind Kind, double Score);
UFUNCTION()
void HandleScoreReset();

// UMyAudioComponent.cpp
if (USKKBScoreComponent* Score = Ship->GetScoreComponent())
{
	Score->OnScoreEvent.AddDynamic(this, &UMyAudioComponent::HandleScoreEvent);
	Score->OnScoreSettled.AddDynamic(this, &UMyAudioComponent::HandleScoreSettled);
	Score->OnScoreReset.AddDynamic(this, &UMyAudioComponent::HandleScoreReset);
}
```

- `OnScoreEvent(Kind, Base, PoolAfter, MultAfter, Chain)` — one event, after the step that made it.
- `OnScoreSettled(Kind, Score)` — one payout; `Interrupt` is the crash's.
- `OnScoreReset()` — the ship's `ResetTo`.

They fire after the step's state is final and in the rules' order (events, then settles), so a listener cannot
reorder or change what the rules did. For the HUD, `SKKBScoreHud::FillFrame` is the single consumer of
`TakeNotices()`: it reads `TakeNotices().Snapshot` together with the ordered queue of events/settles/resets up to the
first settle or reset (so a lagging HUD stays coherent). `TakeNotices` has one consumer, so a second gather would
steal notices; scoring never depends on the HUD. The queue starts with one reset notice, with no `OnScoreReset`
broadcast, so the HUD takes the real values (the energy bar among them) on its first gather instead of its own
defaults.

A combo that opens while a settle's ghost is on screen scores as usual but does not show. `FHudComboState` and
`UHudComboWidget` hide its row and timer until the ghost lands, then show its current values with no count-up, and
they drop the event rows it fires in the meantime. So a delivery behind a ghost still counts and shows no event row.
The prototype re-shows the row under the ghost; this differs on purpose.

## Adding an event kind

The combo, the settle and the HUD need nothing. The new kind needs: a value in `ESKKBScoreEventKind` and a row in
`FSKKBScoreParams` (then the asset, `MakeScoreTestParams()` and the spec that pins the defaults); a detector and a
line in `ScoreCombo::Step`; a label in `LabelFor`; a case in `EmitForDebug`, whose `Last()` trips on a kind it does
not handle; and the name and parse lists and the usage and help strings in `SKKBScoreCommands.cpp`.

## Debug tools

Development builds only (`#if !UE_BUILD_SHIPPING`):

- `skkb.ScoreDebug 1` draws the two prototype lines for the ship each frame (04 §6.3):
  `SCORE <total> POOL <pool> MULT <mult>` and `TIMER <combo timer> CHAIN <chain> ENERGY <energy>`. `skkb.ScoreDebug 0`
  hides them.
- `skkb.ScoreEvent nearMiss|sharpTurn|drift|delivery` fires one event by hand on the first SKKB ship, for trying
  the HUD and the rules without flying the trick.
- `skkb.ScoreSettle auto|interrupt|matchEnd` settles the open combo as that kind.
- `skkb.ScoreReset` resets the first SKKB ship through its own `ResetTo`, which clears the score and combo and also
  stops the ship where it is: velocity, drift, throttle and afterburner all go. It is how the HUD's reset path is
  reached until the ship gets a reset key.
- `LogSKKBScore` logs every event (game time, base, pool, multiplier, chain) and every settle (kind, game time, pool,
  multiplier, score, total); the queue and the snapshot are what the HUD reads.
