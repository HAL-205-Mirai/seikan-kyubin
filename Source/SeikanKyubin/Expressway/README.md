# Expressway

An expressway is an `ASKKBExpressway` actor: two gates a planner drags in the level, a shaped corridor between them
(two funnels and a tube), a pull field around the whole shape, and a flow that carries a ship along the axis. All
its numbers are in a `USKKBExpresswayTuning` asset; every expressway points at the shared
`/Game/Expressway/DA_ExpresswayTuning` by default, and one that points at its own copy flies different numbers.

The ship side is `USKKBExpresswayRiderComponent`, added to the game ship as `ExpresswayRider`. It decides every
frame where the ship is (free, captured, riding or cooling down after a gate) and applies the frame's levers: the
flow and pull as carried velocities, the hit recovery as a speed override, and the input block while riding.

## What it does

- **Shape.** Along the axis an expressway is gate A, funnel, tube, funnel, gate B. The corridor's radius tapers
  from the gate's opening radius to the tube radius over each funnel's length, then stays at the tube radius. With
  `FunnelLengthM` 0 the gate sits on the tube's mouth and the corridor is a straight cylinder. A ship counts as in
  the corridor when it is between the two gate planes and inside that radius.
- **Fields.** Each gate has a sphere field (`GateFieldRadiusM`) and the tube has a capsule field
  (`TubeFieldRadiusM`) that reaches one field radius past each mouth. Overlapping fields take the stronger one. A
  ship in a field is *captured*; the pull is an acceleration toward the nearest point of the axis (toward the gate
  when the ship is outside it). It is real lateral acceleration: it does not turn the nose, so a ship at rest or
  coasting is drawn in. In the cap outside a gate the pull also draws the ship along the axis toward the corridor
  at `MaxPullSpeedMs`, which is how a ship at rest in front of a gate is sucked through it.
- **Flow.** Once in the corridor the ship is *riding*: a flow carry accelerates it along the axis to
  `FlowTopSpeedMs` at `FlowAccelMs2`. The direction is the ship's velocity along the axis, or its nose when it is
  slow. The ship keeps flying normally: the flight law, grip, the trigger and the speed cap see only the ship's own
  velocity, and the flow adds to it. So a rider with the trigger held moves at about the flow speed plus 60 m/s;
  with the trigger released it just follows the flow. The pull keeps it near the axis (a target lateral speed from
  the predicted offset, capped at `MaxPullSpeedMs`, plus a damping lead). While riding, the flow also pushes the
  stick toward its own direction (`AlignAssist`, never full stick, full push at `AlignFullErrorDeg` off), so the
  nose straightens itself; a player who holds full stick still turns out and can thrust out against it. A stick
  held below `AlignAssist` (half deflection at the defaults) cannot turn the nose more than about
  `AlignFullErrorDeg * stick / AlignAssist` off the flow, so a gentle stick never leaves the corridor sideways;
  full stick does, in about 2.2 s at the defaults.
- **Gate exit.** Crossing a gate plane starts a constant-deceleration fade (`GateExitDecelMs2`, default 531 m/s^2:
  about 0.7 s from 372 m/s, flying about 130 m; about 170 m with the trigger held). The expressway then ignores the
  ship (GateCooldown) until it has left the region, so it cannot be pulled back through the gate it just left.
- **Side exit.** Leaving the corridor anywhere else starts a half-life fade (`SideExitHalfLifeS`, default 0.3 s:
  about 2.9 s to 0.5 m/s).
- **Hits.** A hit (a planet, cargo, or the world boundary) while riding, or while any flow is still fading, absorbs
  the flow and the pull at once: their velocity stays with the ship as its own, the input block lifts, and a speed
  override brings the ship's own speed down to its flight limit at the half-life the hit recorded (R9). Re-entry is
  locked until the ship has left the corridor once. The pull comes back from the next frame even while re-entry is
  locked; the flow waits for the unlock (R7). The world boundary reports a hit like a body contact.
- **Two expressways.** A ship is held by one expressway at a time. A second one can capture it once it leaves the
  first one's region, even while the first one's flow is still fading. Each ride uses its own expressway's tuning
  asset.
- **Who captures a free ship.** Where two expressways' fields overlap, the one that captures a free ship is not
  "the one placed first": it is whichever the engine's actor iteration order reaches first. A ship that is already
  held stays with that expressway until it leaves that expressway's region. (Placing overlapping gates is
  discouraged anyway; the interaction regions are large.)

## States and the frame order

| State | Meaning | What the frame does |
|---|---|---|
| `Free` | No expressway holds the ship. | The rider scans every expressway; the first whose region holds the ship and which the ship approaches takes it. |
| `Captured` | A field holds the ship, but it is not in the corridor (or its re-entry is locked). | The pull acts while the ship approaches; no flow. |
| `Riding` | The ship is in the corridor. | The flow accelerates it along the axis and also turns the nose toward the flow, capped below full stick; the pull centres it; the afterburner and handbrake inputs are silenced. |
| `GateCooldown` | The ship left through a gate. | That expressway ignores it (no pull, no capture) until it is outside the region; the flow's gate fade runs down. |

The flow is one of `None`, `Ride`, `GateFade` (constant deceleration) or `SideFade` (half-life). A hit clears it to
`None` and starts the recovery.

Frame order, on the rider and the pawn:

1. The rider's component ticks in `TG_PrePhysics`. The pawn's tick has a prerequisite on it, so the rider sees the
   body as the previous physics step left it.
2. The rider's frame: release (a dead owner clears everything; a living owner that no longer holds the ship
   releases it), scan (with no owner), the hit transaction, the state machine, the flow order, the pull order, the
   align order, the recovery override, the input block. The align order is active only while riding: it is
   inactive in the hit transaction and cleared on every non-Riding frame. The re-entry lock clears on the first
   frame outside the corridor.
3. `StepRide` applies the orders to the pawn: `SetCarryVelocity`/`ClearCarryVelocity` for the flow and pull,
   `SetSteerBias`/`ClearSteerBias` for the align, `SetSpeedOverride`/`ClearSpeedOverride` for the hit recovery,
   `BlockInput`/`UnblockInput` for the ride.
4. The pawn's tick hands the orders and this frame's input to the physics thread; physics steps asynchronously at
   120 Hz (the project's step). A ship at 372 m/s moves about 3 m per step.

Because physics is asynchronous, a carried velocity that is cleared on the game thread can still be flown by the
physics thread for a step or two. The carry *snapshot* the rider reads reflects the order (a cleared reason reads
zero at once), while the body's speed can lag by those steps. This is deliberate and harmless: the clear never
jolts the ship, and the speed override takes over immediately.

## Tuning fields

Every field lives in `USKKBExpresswayTuning` (defaults are the C++ class defaults; `SKKBExpresswayTuningDefaults`
pins them).

| Field | Unit | Default | Raising it feels like |
|---|---|---|---|
| `GateRadiusM` | m | 30 | A wider gate opening and a wider corridor at a funneled entrance; the gate and its field are drawn larger. With no funnel it only sizes the drawn gate and the field's full-strength centre. |
| `GateFieldRadiusM` | m | 80 | The pull reaches ships farther from a gate. |
| `FunnelLengthM` | m | 0 | The taper from the gate radius to the tube radius gets longer, giving the pull more room to line a ship up; the drawn tube gets shorter. Clamped in play to half the gate-to-gate distance. |
| `TubeRadiusM` | m | 30 | A wider corridor and drawn tube: easier to stay in, easier to enter from the side. |
| `TubeFieldRadiusM` | m | 80 | The tube's field reaches farther sideways and past each mouth; more ships are captured. |
| `PullCurve` | 0-1 over depth | (0,0), (0.5,0.25), (1,1) | The pull's strength along the depth from the field's edge (0) to the corridor (1); a fuller middle pulls harder farther out. |
| `MaxPullAccelMs2` | m/s^2 | 60 | The pull reaches its target lateral speed faster; a snappier, stiffer approach. |
| `MaxPullSpeedMs` | m/s | 30 | A stronger lateral grip: harder to fly out, a stiffer ride. A ship's own lateral speed can exceed it. |
| `CenteringTimeS` | s | 1.0 | The pull aims at the offset divided by this time: larger is gentler and slower to centre. |
| `CenteringLeadS` | s | 0.3 | The pull looks this far ahead at the lateral speed: larger brakes earlier and damps overshoot. |
| `FlowAccelMs2` | m/s^2 | 250 | The flow reaches its top speed sooner (about 1.5 s at 250). |
| `FlowTopSpeedMs` | m/s | 372 | A faster ride; the ship's own speed adds to it. |
| `AlignAssist` | share of full stick | 0.5 | The flow pushes the stick this hard toward its own direction while riding: larger straightens the nose harder and fights the player's stick more, 0 turns the assist off. |
| `AlignFullErrorDeg` | deg | 10 | The nose's angle off the flow at which the push is full: smaller snaps the nose back harder, larger pushes gently over a wider error. |
| `GateExitDecelMs2` | m/s^2 | 531 | The gate fade is shorter and sharper. 0 or below clears the flow at once (see R5). |
| `SideExitHalfLifeS` | s | 0.3 | The side exit (and a hit's speed recovery) lingers longer; the ship flies farther before the flow is gone. 0 or below reads as 0.01 s. |

For a different feel or shape on one expressway, duplicate `DA_ExpresswayTuning`, edit the copy, and assign it to
that actor's `Tuning` slot. The other expressways keep the shared asset. The gates themselves are on the actor
instance, not in the asset.

## Look

The tube is drawn as an open, unlit, two-sided cylinder: the outside is white and the inside grey, and the open ends
leave the mouths clear. `M_ExpresswayTube` picks the colour per face from `TwoSidedSign`: the mesh's normals point
outward, so the front face is the outside and reads the `OuterColor` parameter (1, 1, 1, linear); the back face is
the inside and reads `InnerColor` (0.18, 0.18, 0.18, a middle grey). Crash-test markers line the tube: every
`MarkerSpacingM` metres from the first funnel's mouth (default 150) a station of eight round yellow-and-black
quartered targets sits on the wall: four inside it, facing the axis; and four just outside it, facing away, at 0, 90,
180 and 270 degrees. The inner discs are set back by the disc's bow against the curve, the drop from that circle to a
facet centre of the 64-sided mesh, plus 5 cm, so neither the curve nor a flat facet can clip their edges. Each target
is `MarkerSizeM` metres across (default 8). A station is placed only while it still lies before the second mouth;
`MarkerSpacingM` below 1 m turns the markers off, and a target at least as wide as the tube has no inside position,
so only its outer markers are drawn.

The look is on the actor, not in the tuning asset, because it is a test visual rather than a planner number:
`TubeMeshAsset`, `TubeMaterial`, `MarkerMaterial`, `MarkerSpacingM` and `MarkerSizeM` (category `Expressway|Look`).
The defaults are `/Game/Expressway/SM_ExpresswayTube`, `M_ExpresswayTube` and `M_ExpresswayMarker`; the markers are
drawn on the engine's `Plane`. The tube mesh keeps the engine cylinder's 100 cm across, 100 cm tall convention, so
the placement scaling is unchanged.

## Placement for level designers

- Drag the expressway actor into the level. Its two gates are edit widgets in the actor's own frame: select the
  actor and move `GateA` and `GateB` in the viewport (or type their world positions). The tube mesh follows in the
  editor; in play it is placed again from the live numbers.
- Keep each gate **150-200 m outside the outermost orbit** of its system. The gate fade still flies about 130 m
  (about 170 m with the trigger held), so a gate closer than that can throw the ship into a planet.
- Keep the axis within **60 degrees of horizontal** (the ship's maximum pitch is 70 degrees).
- `skkb.Expressway.Show 1` draws the gates (yellow), the two fields (green), the axis and the funnel rings (cyan)
  while playing. `0` hides them. Development builds only; Shipping has no drawing.
- The default numbers are a starting point for feel: the speed and the two exits are meant to be tuned by playing.
- For a different shape or acceleration on a single expressway, give it its own tuning asset (above).

## Known transients

- **R5: a zero gate deceleration.** `GateExitDecelMs2` at 0 or below clears the flow the moment the ship crosses
  the gate. The ship keeps its velocity and slows down by its own flight law (and its trigger). That is a
  documented degrade, not a 0.7 s warp; a half-life of 0 or below reads as 0.01 s.
- **R6: a running drift boost.** A drift boost already running when the ship enters an expressway is not
  cancelled. The ship's own speed may briefly reach 120 m/s (the drift's boost cap), so the total can be about
  490 m/s instead of 432. The expressway does not fight it.

## The test map and the probe lane

`/Game/Expressway/L_ExpresswayTest` is a copy of `L_SolarSystem` for acceptance: three expressways between the
systems (gates 170 m outside each system's edge) and a 2000 m probe lane at z = 400 m, clear of every body and
inside the world boundary. The probe lane is where the feel cases are flown; the three real ones check placement
and the gate exit. Both the test map and its probe lane are temporary: once the main level has expressways, delete
the map (the lane actor in it goes with it).

The tools that build and fly it live outside the repository in `_tools\SKKBExpressway\t7\` (the map builder, a PIE
smoke test that also captures the debug drawing, and the eight-case PIE probe).

**A note for #43:** the three systems are only 645-737 m apart edge to edge today, so a tube is 305-398 m long and
does not reach the flow's top speed (the far gate of Home-Dense sees about 335 m/s). Spreading the systems apart
would give the expressways room to reach the top speed and to feel like a sprint.
