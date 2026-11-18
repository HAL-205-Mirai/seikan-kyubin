# Expressway

An expressway is an `ASKKBExpressway` actor: two gates a planner drags in the level, a shaped corridor between them
(two funnels and a tube), a pull field around the whole shape, and a flow that carries a ship along the axis. The
shape belongs to the actor; the feel — the pull, the flow and the exits — is in a `USKKBExpresswayTuning` asset.
Every expressway points at the shared `/Game/Expressway/DA_ExpresswayTuning` by default, and one that points at its
own copy flies different feel numbers.

The ship side is `USKKBExpresswayRiderComponent`, added to the game ship as `ExpresswayRider`. It decides every
frame where the ship is (free, captured, riding or cooling down after a gate) and applies the frame's levers: the
flow, pull and slide as carried velocities, the hit recovery as a speed override, and the input block while riding.

## What it does

- **Shape.** Along the axis an expressway is gate A, funnel, tube, funnel, gate B. The corridor's radius tapers
  from the gate's opening radius to the tube radius over each funnel's length, then stays at the tube radius. With
  `FunnelLengthM` 0 the gate sits on the tube's mouth and the corridor is a straight cylinder. A ship counts as in
  the corridor when it is between the two gate planes and inside that radius. The shape numbers are on the actor
  (`Expressway|Shape`), so editing one expressway leaves the others alone.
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
  the predicted offset, capped at `MaxPullSpeedMs`, plus a damping lead). While riding the stick no longer turns the
  nose: the flow pushes it toward its own direction (`AlignAssist`, never full stick, full push at
  `AlignFullErrorDeg` off), and the ride silences the stick's turn and pitch, so the nose stays forward. The stick
  slides the whole ship sideways and up and down across the flow instead, at up to `StrafeSpeedMs`: full stick
  beats the pull's capped speed, so holding full stick slides the ship out of the 30 m tube in under a second, and
  a light touch is pulled back to the centre. The slide is a carried velocity (`StrafeAccelMs2`), so leaving the
  corridor is a quick slide rather than a hard turn, and the controls are normal again once out.
- **Gate exit.** Crossing a gate plane starts a constant-deceleration fade (`GateExitDecelMs2`, default 531 m/s^2:
  about 0.7 s from 372 m/s, flying about 130 m; about 170 m with the trigger held). The expressway then ignores the
  ship (GateCooldown) until it has left the region, so it cannot be pulled back through the gate it just left.
- **Side exit.** Leaving the corridor anywhere else eases the flow out from the speed it had when the ship left: a
  smoothstep curve to zero over `SideExitFadeS` (default 3 s). It barely brakes at first (the "thrown out" feel),
  brakes hardest in the middle (about 186 m/s^2 at the default 372 m/s) and ends gently; the flow carries the ship
  about 558 m while it does. The pull still acts, so the slide keeps its exit speed while the ship is inside the
  exited expressway's region: a full-stick slide is thrown clear of the field, and a weak one is pulled back. Once
  the ship leaves the region (or the fade ends, whichever comes first) the slide eases out too, over a duration
  chosen so its peak deceleration is `StrafeAccelMs2`. `SideExitFadeS` 0 absorbs the flow at once.
- **Hits.** A hit (a planet, cargo, or the world boundary) while riding, or while any flow or the side exit's slide
  is still running, absorbs the flow, the pull and the slide at once: their velocity stays with the ship as its own,
  the input block lifts, and a speed override brings the ship's own speed down to its flight limit at the half-life
  the hit recorded (R9). Re-entry is locked until the ship has left the corridor once. The pull comes back from the
  next frame even while re-entry is locked; the flow waits for the unlock (R7). The world boundary reports a hit like
  a body contact.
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
| `Captured` | A field holds the ship, but it is not in the corridor (or its re-entry is locked). | The pull acts while the ship approaches; a side exit's flow ease, slide hold and slide ease keep running from their exit snapshots. |
| `Riding` | The ship is in the corridor. | The flow accelerates it along the axis and turns the nose toward the flow, capped below full stick; the pull centres it; the stick slides it across the flow (up and down too); the afterburner, handbrake and the stick's turn and pitch are silenced. |
| `GateCooldown` | The ship left through a gate. | That expressway ignores it (no pull, no capture) until it is outside the region; the flow's gate fade runs down. |

The flow is one of `None`, `Ride`, `GateFade` (constant deceleration) or `SideFade` (the side exit's smoothstep
ease to zero). A hit clears it to `None` and starts the recovery.

Frame order, on the rider and the pawn:

1. The rider's component ticks in `TG_PrePhysics`. The pawn's tick has a prerequisite on it, so the rider sees the
   body as the previous physics step left it.
2. The rider's frame: release (a dead owner clears everything; a living owner that no longer holds the ship
   releases it), scan (with no owner), the hit transaction, the state machine, the flow order, the pull order, the
   strafe order, the align order, the recovery override, the input block. The strafe order is active while riding
   (the slide the stick asks for) and, after a side exit, while the slide is held in the exited expressway's region
   and then eased out; the align order is active only while riding. Both are inactive in the hit transaction; the
   align is cleared on every non-Riding frame, and so is the strafe once the slide's hold and ease are over. The
   flow ease and the slide's hold and ease keep the exiting expressway's numbers and region after the owner is
   released. The re-entry lock clears on the first frame outside the corridor.
3. `StepRide` applies the orders to the pawn: `SetCarryVelocity`/`ClearCarryVelocity` for the flow, pull and
   slide, `SetSteerBias`/`ClearSteerBias` for the align, `SetSpeedOverride`/`ClearSpeedOverride` for the hit
   recovery, `BlockInput`/`UnblockInput` for the ride.
4. The pawn's tick hands the orders and this frame's input to the physics thread; physics steps asynchronously at
   120 Hz (the project's step). A ship at 372 m/s moves about 3 m per step.

Because physics is asynchronous, a carried velocity that is cleared on the game thread can still be flown by the
physics thread for a step or two. The carry *snapshot* the rider reads reflects the order (a cleared reason reads
zero at once), while the body's speed can lag by those steps. This is deliberate and harmless: the clear never
jolts the ship, and the speed override takes over immediately.

## Shape (per expressway)

The five shape numbers are on each `ASKKBExpressway`, category `Expressway|Shape`, so a planner changes one
expressway without touching another one that shares its tuning asset. The gates travel with the actor too (`GateA`
and `GateB`, below). The defaults are the C++ class defaults, pinned by `SKKBExpresswayShapeDefaults`.

| Field | Unit | Default | Raising it feels like |
|---|---|---|---|
| `GateRadiusM` | m | 30 | A wider gate opening and a wider corridor at a funneled entrance; the gate and its field are drawn larger. With no funnel it only sizes the drawn gate and the field's full-strength centre. |
| `GateFieldRadiusM` | m | 80 | The pull reaches ships farther from a gate. |
| `FunnelLengthM` | m | 0 | The taper from the gate radius to the tube radius gets longer, giving the pull more room to line a ship up; the drawn tube gets shorter. Clamped in play to half the gate-to-gate distance. |
| `TubeRadiusM` | m | 30 | A wider corridor and drawn tube: easier to stay in, easier to enter from the side. |
| `TubeFieldRadiusM` | m | 80 | The tube's field reaches farther sideways and past each mouth; more ships are captured. |

## Editing the shape in the viewport

Select an expressway with the **Move** tool active and its five shape handles appear in the level viewport as
coloured points, each joined to the centre its value is measured from by a line of its own colour:

| Point | Field | Where the point sits |
|---|---|---|
| Yellow | `GateRadiusM` | on gate A's ring, and on gate B's ring |
| Green | `GateFieldRadiusM` | on gate A's field sphere, on the far side from gate B |
| Cyan | `FunnelLengthM` | below the axis at the gate end of each funnel; its line runs back to the tube's mouth |
| Orange | `TubeRadiusM` | on the tube's wall at its middle |
| Magenta | `TubeFieldRadiusM` | beside the tube at its middle |

Click a point to select it; the translate gizmo then sits on it, and dragging the gizmo changes only that value
along the point's own direction. The gate radius and the funnel each have a point at both ends. The cyan funnel
point sits at its gate, below the axis (100 cm below when the tube radius is 0), and its line runs back to the
tube's mouth: pull it outward to move both gates away from the tube and lengthen both funnels equally, so the tube
and its mouths stay put and its length does not change; pull it inward to bring the gates onto the mouths. The
value is shown beside the selected point ("Gate radius 30.0 m"). The tube, rings, funnels, markers and
gravity-range shells rebuild while the handle moves, and the whole drag is one undo step. Dragging a radius point
away from its centre raises the value; pulling it past the centre clamps it to 0, and the funnel stops at 0 when
the gates reach the mouths. The points are drawn only with the actor selected and the Move tool active; they leave
the `GateA`/`GateB` edit widgets and the details panel as they were. Clicking a gate's diamond ends a shape-handle
selection, so the next drag moves the gate, not the shape. `GateA` starts on the actor's own pivot, so its diamond
sits under the actor's translate gizmo: click the diamond (press and release) to hand the gizmo to the gate, then
drag the gizmo; `GateB` has no such overlap.

## Tuning fields

The feel lives in a `USKKBExpresswayTuning` asset: the pull, the flow and the exits. Defaults are the C++ class
defaults; `SKKBExpresswayTuningDefaults` pins them.

| Field | Unit | Default | Raising it feels like |
|---|---|---|---|
| `PullCurve` | 0-1 over depth | (0,0), (0.5,0.25), (1,1) | The pull's strength along the depth from the field's edge (0) to the corridor (1); a fuller middle pulls harder farther out. |
| `MaxPullAccelMs2` | m/s^2 | 60 | The pull reaches its target lateral speed faster; a snappier, stiffer approach. |
| `MaxPullSpeedMs` | m/s | 30 | A stronger lateral grip: harder to fly out, a stiffer ride. A ship's own lateral speed can exceed it. |
| `CenteringTimeS` | s | 1.0 | The pull aims at the offset divided by this time: larger is gentler and slower to centre. |
| `CenteringLeadS` | s | 0.3 | The pull looks this far ahead at the lateral speed: larger brakes earlier and damps overshoot. |
| `FlowAccelMs2` | m/s^2 | 250 | The flow reaches its top speed sooner (about 1.5 s at 250). |
| `FlowTopSpeedMs` | m/s | 372 | A faster ride; the ship's own speed adds to it. |
| `AlignAssist` | share of full stick | 0.5 | The flow pushes the stick this hard toward its own direction while riding: larger straightens the nose harder and fights the player's stick more, 0 turns the assist off. |
| `AlignFullErrorDeg` | deg | 10 | The nose's angle off the flow at which the push is full: smaller snaps the nose back harder, larger pushes gently over a wider error. |
| `StrafeSpeedMs` | m/s | 100 | The slide across the flow at full stick: larger slides the ship out of the corridor faster, and a lighter stick beats the pull. |
| `StrafeAccelMs2` | m/s^2 | 120 | How fast the slide starts and stops: larger is a snappier, twitchier slide, smaller glides into and out of it. |
| `GateExitDecelMs2` | m/s^2 | 531 | The gate fade is shorter and sharper. 0 or below clears the flow at once (see R5). |
| `SideExitFadeS` | s | 3.0 | The side exit's flow ease is longer and the ship is thrown farther; the slide's hold lasts until the ship leaves the region or this time runs out. 0 absorbs the flow at once. |
| `HitRecoveryHalfLifeS` | s | 0.3 | The hit's speed recovery lingers longer; the ship flies farther before its own speed is back to its flight limit. 0 or below reads as 0.01 s. |

For a different feel on one expressway, duplicate `DA_ExpresswayTuning`, edit the copy, and assign it to that
actor's `Tuning` slot. The other expressways keep the shared asset. The shape and the gates are on the actor
instance, not in the asset: edit `Expressway|Shape` on that actor.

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

A ring marks each gate: a torus around local Z with a 50 cm major radius and a 1 cm minor radius, drawn with the
unlit, emissive `M_ExpresswayGate` (orange) and scaled uniformly by `GateRadiusCm / 50`, so its radius is the gate's
opening (a 30 m gate's ring is about 1.2 m thick). Each funnel is an open truncated cone built at runtime by a
`UProceduralMeshComponent`: 64 segments from the gate's radius to the tube's mouth radius, no caps, the tube's own
material (white outside, grey inside). The crash-test markers stay on the tube. The rings and funnels are hidden
when the two gates meet at one point; the rings are also hidden at a zero gate radius and the funnels when the
clamped funnel length is under 1 cm.

`bShowGravityRange` (or `skkb.Expressway.ShowFields 1`) shows the three fields the ride reads as translucent shells
(`M_ExpresswayField`: unlit, two-sided, Color (0.2, 0.6, 1.0), Opacity 0.08): a sphere at each gate, and the tube
field's capsule - a cylinder from the first funnel's mouth to the second's plus a sphere at each end. Each shell is
sized to the range the math pulls from, `max(GateFieldRadiusM, GateRadiusM)` for the gate spheres and
`max(TubeFieldRadiusM, TubeRadiusM)` for the capsule: a field smaller than the gate or tube radius still pulls out
to that radius, and the shell shows it. The shells do not collide. The actor property also works in the editor
viewport; the cvar is read every frame in play and, unlike `skkb.Expressway.Show`, it exists in Shipping.

The look is on the actor, not in the tuning asset, because it is a test visual rather than a planner number:
`TubeMeshAsset`, `TubeMaterial`, `MarkerMaterial`, `GateRingMesh`, `GateMaterial`, `FieldMaterial`,
`bShowGravityRange`, `MarkerSpacingM` and `MarkerSizeM` (category `Expressway|Look`). The defaults are
`/Game/Expressway/SM_ExpresswayTube`, `M_ExpresswayTube`, `M_ExpresswayMarker`, `SM_ExpresswayGateRing`,
`M_ExpresswayGate` and `M_ExpresswayField`; the markers are drawn on the engine's `Plane` and the field spheres on
the engine's `Sphere`. The tube mesh keeps the engine cylinder's 100 cm across, 100 cm tall convention, so the
placement scaling is unchanged; the ring's mesh follows the same 100 cm convention through its 50 cm major radius.

## Placement for level designers

- Drag the expressway actor into the level. Its two gates are edit widgets in the actor's own frame: select the
  actor and move `GateA` and `GateB` in the viewport (or type their world positions). The five shape numbers
  (`GateRadiusM`, `GateFieldRadiusM`, `FunnelLengthM`, `TubeRadiusM`, `TubeFieldRadiusM`) are on the actor too, in
  the `Expressway|Shape` category of its Details panel; changing them changes only that expressway. The tube mesh
  follows in the editor; in play it is placed again from the live numbers.
- Keep each gate **150-200 m outside the outermost orbit** of its system. The gate fade still flies about 130 m
  (about 170 m with the trigger held), so a gate closer than that can throw the ship into a planet.
- Keep the axis within **60 degrees of horizontal** (the ship's maximum pitch is 70 degrees).
- `skkb.Expressway.Show 1` draws the gates (yellow), the two fields (green), the axis and the funnel rings (cyan)
  while playing. `0` hides them. Development builds only; Shipping has no drawing.
- `skkb.Expressway.ShowFields 1` shows every expressway's gravity-range shells while playing (0 hides them); the
  actor's `bShowGravityRange` does the same from the level, including the editor viewport view of the shells.
- The default numbers are a starting point for feel: the speed and the two exits are meant to be tuned by playing.
- For a different shape on a single expressway, edit its `Expressway|Shape` numbers; for a different feel or
  acceleration, give it its own tuning asset (above).

## Known transients

- **R5: a zero gate deceleration.** `GateExitDecelMs2` at 0 or below clears the flow the moment the ship crosses
  the gate. The ship keeps its velocity and slows down by its own flight law (and its trigger). That is a
  documented degrade, not a 0.7 s warp. A hit recovery's half-life of 0 or below reads as 0.01 s.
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
