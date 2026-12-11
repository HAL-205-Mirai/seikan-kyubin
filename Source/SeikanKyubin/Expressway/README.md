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
  nose: the flow turns it toward its own direction (`AlignAssist`, a share of a full stick push; full push at
  `AlignFullErrorDeg` off; 0 keeps the heading the ship entered with), and the ride silences the stick's turn and
  pitch. The stick slides the whole ship sideways and up and down across the flow instead, at up to `StrafeSpeedMs`:
  full stick beats the pull's capped speed, so holding full stick slides the ship out of the 30 m tube in under a
  second, and a light touch is pulled back to the centre. The slide is a carried velocity (`StrafeAccelMs2`), so
  leaving the corridor is a quick slide rather than a hard turn, and the controls are normal again once out.
- **Gate exit.** Leaving through a gate's opening keeps the ship's momentum: the flow eases out from the speed it had at
  the gate, with the same smoothstep as a side exit, over `GateExitFadeS` (default 1 s). At 372 m/s that carries the
  ship about 186 m past the gate (half the speed times the time) before the flow is gone; it brakes hardest in the
  middle (about 558 m/s^2) and ends gently. A 0.7 s fade carries it about 130 m. A longer `GateExitFadeS` carries it
  farther (3 s flies about 558 m, with a peak of about 186 m/s^2); 0 leaves the flow's speed with the ship at once. The
  expressway then ignores the ship (GateCooldown) until it has left the region, so it cannot be pulled back through the
  gate it just left; a gate exit has no pull and holds no slide. Which exit it is comes from the ship's path between the
  previous and the current frame: only a path that crosses the gate plane inside the gate's opening (the corridor's
  radius at that end) is a gate exit; a path that crossed the wall first is a side exit, even when the current frame is
  already past the plane.
- **Side exit.** Leaving the corridor anywhere else eases the flow out from the speed it had when the ship left: a
  smoothstep curve to zero over `SideExitFadeS` (default 0.7 s). It barely brakes at first (the "thrown out" feel),
  brakes hardest in the middle (about 797 m/s^2 at the default 372 m/s) and ends gently; the flow carries the ship
  about 130 m while it does. The pull still acts, so the slide keeps its exit speed while the ship is inside the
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
| `GateCooldown` | The ship left through a gate. | That expressway ignores it (no pull, no capture) until it is outside the region; the flow's gate ease runs down. |

The flow is one of `None`, `Ride`, `GateFade` or `SideFade` (the last two: a smoothstep ease from the exit speed to
zero, over `GateExitFadeS` or `SideExitFadeS`). A hit clears it to `None` and starts the recovery.

Frame order, on the ship and the rider (the ship's own tick is in `Plugins/FlightControl/README.md`):

1. The ship's `Tick` reads the raw input, shapes the stick and caches it (`GetUnblockedStick`).
2. The ship broadcasts `OnBeforeCommand`, and the rider steps from it. The rider has no tick of its own, so there is
   no tick order to get wrong: it reads *this frame's* stick (the first frame's included) and the body as the last
   physics step left it, and every lever it sets is read into this same frame's command in step 5. (Before this it
   ticked ahead of the ship through a prerequisite and read the stick the ship had shaped on the previous frame: the
   slide started and stopped a frame late, and the first frame had no stick.)
3. The rider's frame: release (a dead owner clears everything; a living owner that no longer holds the ship
   releases it), scan (with no owner), the hit transaction, the state machine, the flow order, then the align
   order, the pull order and the strafe order, then the recovery override and the input block. The strafe order is
   active while riding (the slide the stick asks for) and, after a side exit, while the slide is held in the exited
   expressway's region and then eased out; the align order is active only while riding. Both are inactive in the
   hit transaction; the align is cleared on every non-Riding frame, and so is the strafe once the slide's hold and
   ease are over. The flow ease and the slide's hold and ease keep the exiting expressway's numbers and region
   after the owner is released. The re-entry lock clears on the first frame outside the corridor. The ride blocks the
   afterburner, the handbrake, the stick's turn and pitch, and the level-off (a blocked pitch alone reads as a centred
   stick, which would level the nose whenever the align push is zero).
4. `StepRide` applies the orders to the ship: `SetCarryVelocity`/`ClearCarryVelocity` for the flow, pull and
   slide, `SetSteerBias`/`ClearSteerBias` for the align, `SetSpeedOverride`/`ClearSpeedOverride` for the hit
   recovery, `BlockInput`/`UnblockInput` for the ride.
5. The ship's `Tick` goes on: it applies the input blocks, the steer bias, the speed override and the carries to the
   command and hands it to the physics thread; physics steps asynchronously at 120 Hz (the project's step). A ship at
   372 m/s moves about 3 m per step.

When the rider's component ends while the ship lives on, it clears everything it set (the carries, the speed override,
the align push and the input block) before it unbinds. A hit that lands in the same frame in which another expressway
captures a ship that is still easing out of the first one keeps the fade's recorded half-life, and the re-entry lock
stays with the expressway whose flow was absorbed, not the one that has just captured the ship.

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
| Yellow | `GateRadiusM` | on gate A's warp gate ring, and on gate B's warp gate ring |
| Green | `GateFieldRadiusM` | on gate A's field sphere, on the far side from gate B |
| Cyan | `FunnelLengthM` | below the axis at the gate end of each funnel; its line runs back to the tube's mouth |
| Orange | `TubeRadiusM` | on the tunnel wall at its middle |
| Magenta | `TubeFieldRadiusM` | beside the tube at its middle |

Click a point to select it; the translate gizmo then sits on it, and dragging the gizmo changes only that value
along the point's own direction. The gate radius and the funnel each have a point at both ends. The cyan funnel
point sits at its gate, below the axis (100 cm below when the tube radius is 0), and its line runs back to the
tube's mouth: pull it outward to move both gates away from the tube and lengthen both funnels equally, so the tube
and its mouths stay put and its length does not change; pull it inward to bring the gates onto the mouths. The
value is shown beside the selected point ("Gate radius 30.0 m"). The tunnel wall, its funnels, the warp gates and the
gravity-range shells rebuild while the handle moves, and the whole drag is one undo step. Dragging a radius point away
from its centre raises the value; pulling it past the centre clamps it to 0, and the funnel stops at 0 when the gates
reach the mouths. The points are drawn only with the actor selected and the
Move tool active; they leave the `GateA`/`GateB` edit widgets and the details panel as they were. Clicking a gate's
diamond ends a shape-handle selection, so the next drag moves the gate, not the shape. `GateA` starts on the actor's
own pivot, so its diamond sits under the actor's translate gizmo: click the diamond (press and release) to hand the
gizmo to the gate, then drag the gizmo; `GateB` has no such overlap.

## Tuning fields

The feel lives in a `USKKBExpresswayTuning` asset: the pull, the flow and the exits. Defaults are the C++ class
defaults; `SKKBExpresswayTuningDefaults` pins them.

| Field | Unit | Default | Raising it feels like |
|---|---|---|---|
| `PullCurve` | 0-1 over depth | (0,0), (0.5,0.25), (1,1) | The pull's strength along the depth from the field's edge (0) to the corridor (1); a fuller middle pulls harder farther out. An empty curve reads the depth itself. |
| `MaxPullAccelMs2` | m/s^2 | 60 | The pull reaches its target lateral speed faster; a snappier, stiffer approach. |
| `MaxPullSpeedMs` | m/s | 30 | A stronger lateral grip: harder to fly out, a stiffer ride. A ship's own lateral speed can exceed it. |
| `CenteringTimeS` | s | 1.0 | The pull aims at the offset divided by this time: larger is gentler and slower to centre. Below 0.01 s reads as 0.01 s. |
| `CenteringLeadS` | s | 0.3 | The pull looks this far ahead at the lateral speed: larger brakes earlier and damps overshoot. |
| `FlowAccelMs2` | m/s^2 | 250 | The flow reaches its top speed sooner (about 1.5 s at 250). |
| `FlowTopSpeedMs` | m/s | 372 | A faster ride; the ship's own speed adds to it. |
| `AlignAssist` | share of full stick | 0.5 | The flow turns the nose toward its own direction this hard while riding, as a share of a full stick push: larger straightens the nose harder; 0 keeps the heading the ship entered with (the stick slides the ship, so nothing else turns the nose). |
| `AlignFullErrorDeg` | deg | 10 | The nose's angle off the flow at which the push is full: smaller snaps the nose back harder, larger pushes gently over a wider error. |
| `StrafeSpeedMs` | m/s | 100 | The slide across the flow at full stick: larger slides the ship out of the corridor faster, and a lighter stick beats the pull. |
| `StrafeAccelMs2` | m/s^2 | 120 | How fast the slide starts and stops: larger is a snappier, twitchier slide, smaller glides into and out of it. |
| `GateExitFadeS` | s | 1 | The gate exit's flow ease is longer and the ship carries on farther into what lies past the gate (half the flow speed times this time: about 186 m at 372 m/s over the 1 s default; 0.7 s is about 130 m and 3 s is about 558 m). 0 leaves the flow's speed with the ship at once (see R5). |
| `SideExitFadeS` | s | 0.7 | The side exit's flow ease is longer and the ship is thrown farther (half the flow speed times this time: about 130 m at 372 m/s); it also caps the slide's hold, which lasts until the ship leaves the region or this time runs out. 0 does not hold the slide and absorbs the flow at once. |
| `HitRecoveryHalfLifeS` | s | 0.3 | The hit's speed recovery lingers longer; the ship flies farther before its own speed is back to its flight limit. 0 or below reads as 0.01 s. |

For a different feel on one expressway, duplicate `DA_ExpresswayTuning`, edit the copy, and assign it to that
actor's `Tuning` slot. The other expressways keep the shared asset. The shape and the gates are on the actor
instance, not in the asset: edit `Expressway|Shape` on that actor.

## Look

An expressway draws its look in the editor viewport and in play: a warp gate at each end and a translucent tunnel
between them. The editor draws that look by default, and the gravity-range shells with it (below).

### The look

**Warp gates.** A neon star gate (`SM_NeonStarGateHK`, a hollow five-point star in the Hong Kong neon look, generated by
`Tools/NeonGate`) stands at each gate: its clear opening (`WarpGateMeshOpeningRadiusCm`, 371.41 cm) is scaled up to
`GateRadiusM`, then `WarpGateRingSizeScale` (0.83, 0.83, 0.82) resizes its width, thickness and height (150 m wide,
25 m thick and 141 m high at a 50 m gate; the depth comes from the mesh, so thickness follows width). Its clear opening is then 0.83 of the gate radius. Each gate's front (local +Y) faces away from
the tube, so a ship arriving from either direction sees a gate front. The gates' frames follow the same slide rule as
everything else, so a vertical axis falls back to world +X up (the slide's fallback) instead of producing NaNs. The
gate wears one MID per slot of the material its mesh assigns (`MI_NeonStarGateHK_Frame`, `_Energy`, `_Accent`, all
instances of `M_NeonStarGateHK`: unlit and additive). The colours come from the actor: `WarpGateColorsA` and
`WarpGateColorsB` (energy front/rear, accent inner/outer, shell, shell line A/B), written by slot name (`FrameGlass`,
`Energy`, `Accent`); their defaults are the MIs' colours. Tune the brightness and the rest in the MIs; an MI colour no
longer shows on the gates. Nothing collides. The warp gates
hide when the gate radius is 0 or the two gates are under 1 cm apart.

**Tunnel.** The corridor is drawn as a translucent wall and two entrance flares. The funnel components are transient:
their mesh sections are rebuilt on registration rather than saved in the level. Before registration, attachments to
foreign actors or templates are restored to the expressway's own root, including for Blueprint and PIE instances. The
wall spans the same funnel-clamped section the corridor math reads (the first funnel's mouth to the second's, at the
tube radius). Each flare starts at the star gate's inner outline at the gate's drawn size (it follows
`WarpGateRingSizeScale` and `GateRadiusM`) and its cross-section blends into the tube's circle by
u^`TunnelFunnelFlare`, with u running from 0 at the mouth to 1 at the gate - a trombone bell that meets the tube flat
and flares hardest at the gate. The funnel takes the gate ring's right and up, so a star tip points along the gate's up.
1 is the straight blend, 3 is the default, and higher values flare harder at the gate. The ride's corridor edge keeps
the gameplay math's circular straight taper, so the drawn funnel and the corridor edge part company: at a notch the
drawn funnel is narrower than the ride's corridor (`GateRadiusM`), and with a flare above 1 the drawn wall lies inside
the edge between the ends. This is drawing only and has no collision, and the camera layer (`TunnelInsideAmount`) still
reads the circular profile. With no funnel (`FunnelLengthM` 0, as in the test map) there is no flare, so drawing and
corridor agree. A dynamic instance of `MI_SKKBTunnelWall` (parent `M_SKKBTunnelWall`) is shared by the wall and both
funnels: unlit, translucent and two-sided, so things outside show through, and the wall is made of light only (comets,
rails, thick lines, rings and a textured haze), computed from the world position between the gates. It sorts under
everything else (`TranslucencySortPriority` -1), so the ship's trails and speed lines stay over it when seen from inside; the price is
that translucent and additive space objects seen through the wall - star glow, atmospheres, rings, cargo glow - are not
dimmed by it. At every placement the actor writes all parameters exposed by the parent material: vectors `GateACm`,
`AxisDir`, `SideDir`, `ColorA`, `ColorB` and scalars `LengthM`, `Opacity`, `Glow`, `StreakDensity`, `SparkleDensity`.
These values override the MI; the material exposes no remaining parameters for a planner to change on the MI. The MI is
the slot to copy or re-parent when a new tunnel material adds parameters; leave its base property overrides off. The
colour is by majority: each line takes one of `TunnelColorA` and `TunnelColorB`, about 85 % `TunnelColorA` at gate A,
half and half in the middle and about 85 % `TunnelColorB` at gate B. `TunnelOpacity` is how much the lines hide what is
behind them (0 hides the tunnel, 1 makes the lines solid); it does not set brightness. `TunnelGlow` is how brightly it
all burns. `TunnelStreakDensity` counts the primary comet lines around the circumference - 120 at 1, rounded, so their
spacing grows with the tube radius; the default 0.3 draws 36 - and `TunnelSparkleDensity` the small twinkles. The
funnels stop at the half-distance clamp. A cleared `TunnelWallMaterial` hides the whole tunnel: clearing it clears the material override on the wall, and the mesh's own slot is empty, so
without the hide the wall would fall back to the engine's default material. A glow slot with no material falls back to
the warp gate ring mesh's own slot material. Nothing collides.

**Camera layer.** The ship's `TunnelFx` (`USKKBTunnelFxComponent`) hangs a Niagara component on the camera and reads
the expressway the rider holds each frame - a captured or cooling-down ship still carries the camera through the
tunnel. The layer runs only for the ship a local player flies: a ship no player controls writes Amount 0 and leaves
its camera's post-process alone. The camera's own position decides how strongly it reads as inside: it fades in
over `TunnelGateFadeM` metres past a gate (about 0.2 s at 372 m/s at the default) and `TunnelWallFadeM` metres inside
the wall; 0 makes either a step. `TunnelStreaksPerSecond` is the streak spawn rate at full strength; the sparkles
emitter reads the same rate with a spawn probability of 0.2, so it adds about a fifth more particles. The particles
are world-still, in a box ahead of the camera - the ship's speed makes them stream past - and their flow direction
follows the way the ship travels, so they come at the camera whichever way it flies. The spawn box itself is the
Niagara system's own default, set in `NS_SKKBTunnelStreaks` (0-200 m ahead of the camera, +/-25 m across), not by
code. While the camera is inside, its
vignette is pushed toward `TunnelVignette` (0-2) and its scene-colour fringe toward `TunnelFringe` (0-5), both over
the camera's own values; on the first frame outside, and on EndPlay, the camera gets its own post-process values
back exactly.

### Gravity range

The gravity-range shells show the three fields the ride reads as translucent shells (`M_ExpresswayField`: unlit,
two-sided, Color (0.2, 0.6, 1.0), Opacity 0.08): a sphere at each gate, and the tube field's capsule - a cylinder
from the first funnel's mouth to the second's plus a sphere at each end. Each shell is sized to the range the math
pulls from, `max(GateFieldRadiusM, GateRadiusM)` for the gate spheres and `max(TubeFieldRadiusM, TubeRadiusM)` for
the capsule: a field smaller than the gate or tube radius still pulls out to that radius, and the shell shows it.

The editor viewport draws the shells by default (`bShowGravityRangeInEditor`, on), so the level shows the look and
the gravity range together; turning it off leaves the editor drawing only the warp gates and the tunnel. Play ignores
that switch: the shells stay hidden in play until `bShowGravityRange` (or `skkb.Expressway.ShowFields 1`) asks for
them, and the cvar is read every frame and, unlike `skkb.Expressway.Show`, exists in Shipping. `bShowGravityRange`
also shows the shells in the editor. The shells do not collide.

### Look numbers

Every look number and switch is on the actor in `Expressway|Look`; asset and material slots stay English. Each class
of start values is pinned by one defaults test (the MIs, the warp gate look, the tunnel look, the camera layer, the
gravity range), so the numbers below are starting points, to be tuned by eye in PIE.

| Field | Unit | Default | Raising it |
|---|---|---|---|
| `bShowGravityRange` | switch | off | Shows the gravity-range shells in play too (and in the editor). |
| `bShowGravityRangeInEditor` | switch | on | Draws the gravity-range shells in the editor viewport. |
| `TunnelColorA` | linear colour | (0.10, 0.55, 1.0) | The first line colour changes: about 85 % of the lines at gate A, half in the middle; the default is cyan-blue. |
| `TunnelColorB` | linear colour | (1.0, 0.40, 0.55) | The second line colour changes: about 85 % of the lines at gate B, half in the middle; the default is pink-orange. |
| `TunnelOpacity` | 0-1 | 0.3 | The lines hide more of what is behind them; 0 hides the tunnel, 1 makes the lines solid. It does not set brightness. |
| `TunnelGlow` | multiplier | 1.2 | The whole wall (comets, rails, thick lines, rings, haze) burns brighter. |
| `TunnelStreakDensity` | lines per revolution | 0.3 | More primary comet lines around the tunnel (120 at 1, rounded, so 36 at the default); their spacing grows with the tube radius. |
| `TunnelSparkleDensity` | multiplier | 1 | The small sparkles twinkle brighter; 0 removes them. |
| `TunnelFunnelFlare` | exponent | 3 | The funnel's cross-section blends from the star gate's inner outline to the tube's circle as u^flare; it leaves the tube flatter and flares harder at the gate; 1 is the straight blend. |
| `TunnelGateFadeM` | m | 80 | The camera layer fades in over a longer distance past a gate; 0 makes it a step. |
| `TunnelWallFadeM` | m | 10 | The camera layer fades in over a longer distance inside the wall; 0 makes it a step. |
| `TunnelStreaksPerSecond` | particles/s | 600 | More camera streaks at full strength; the sparkles add about a fifth more. |
| `TunnelVignette` | 0-2 | 0.9 | The camera's vignette gets stronger inside the tunnel, over the camera's own value. |
| `TunnelFringe` | 0-5 | 2 | The camera's scene-colour fringe gets stronger inside the tunnel, over the camera's own value. |

The look slots are on the actor too, not in the tuning asset: `TubeMeshAsset` (the open cylinder the tunnel wall and
the tube field's cylinder use), `FieldMaterial` (the shells), `WarpGateRingMesh` and `TunnelWallMaterial`. Their defaults are
`/Game/Expressway/SM_ExpresswayTube`, `M_ExpresswayField`, `/Game/FX/Fx_Boost/NeonStarGateHK/SM_NeonStarGateHK` and
`/Game/Expressway/Tunnel/MI_SKKBTunnelWall`. The field spheres are the engine's `Sphere`. The tube mesh keeps the
engine cylinder's 100 cm across, 100 cm tall convention, so the placement scaling is unchanged.

To use another warp gate ring, set `WarpGateRingMesh` and `WarpGateMeshOpeningRadiusCm` to its opening radius in the
mesh's own cm (default 371.41), and `WarpGateRingSizeScale` to the per-axis resize it needs (1, 1, 1 for none). The front faces local +Y, and the ring wears the materials its mesh assigns.

The neon star gate is made from sources in this repository:

- Mesh: `bun Tools/NeonGate/GenerateNeonStarGate.mjs` builds the star from `Tools/NeonGate/NeonStarGateMesh.mjs` and
  the `mesh` block of `Tools/NeonGate/NeonGateLook.json`, and writes `Extras/NeonStarGateHK/SM_NeonStarGateHK.glb`
  (generated, not committed). Reimport it over `/Game/FX/Fx_Boost/NeonStarGateHK/SM_NeonStarGateHK` with four UV
  channels at full precision, no lightmap UVs, Nanite off and no collision: UV1 to UV3 carry the effect data.
- Reference: `--check Extras/BoostTransit/SourceArt/SM_NeonStarGate.obj` builds the default star and compares it with
  the v0.5 source mesh (Git LFS) by vertex order, positions, UVs and triangles; it exits 1 on a difference.
- Material: `M_NeonStarGateHK` is one Custom node that calls `Shaders/NeonStarGateHK.ush`; the three MIs hold the
  `instances` values of `NeonGateLook.json`.
- Previews: `Tools/NeonGate/Preview/` (the gate) and `Tools/ExpresswayTunnel/Preview/` (the tunnel wall) are ES module
  pages. Serve the repository root over HTTP (for example `python -m http.server`) and open the folder; `file://`
  blocks the module imports.

The Polyfork gate assets under `/Game/Expressway/Gate` now serve the shooting gate only. They are script-made, as are
the tunnel's: the seven gate assets by the project's gate import script (kept with the
project's tools, outside this repository, and run headless with no editor of the worktree open),
`M_SKKBTunnelWall` through Monolith from `Tools/ExpresswayTunnel/TunnelWallMaterialGraph.json` with the shader in
`Shaders/ExpresswayTunnel.ush` (the nodes of its earlier node graph are still in the asset, unconnected: Monolith's
delete of them crashed the editor), and `NS_SKKBTunnelStreaks` and `M_SKKBTunnelStreak` by the Niagara
build script through Monolith. Do not use the editor's Reimport on `SM_SKKBWarpGate*`: their Interchange source data
points at a deleted scratch folder and a reimport could reassign the material slots. Do not hand-edit any of these
assets without updating the script that makes them.

### Editor text and script-made assets

All of the look text is editor text like the rest: every number and switch above has a Japanese display name and
tooltip for planners, as do the `SetShowGravityRange` function and the shape tool's undo label, Drag Expressway
Shape, while the asset and material slots, the components and the class text stay English (the Task 16 ruling). The
strict editor-text test (`Source/SeikanKyubinEditor/Private/Tests/SKKBEditorText.spec.cpp`) covers the actor's 26
planner fields, its asset slots and components, and its one callable function.

The warp gate model is by Polyfork: Warp Gate (https://polyfork.dev/asset/warp-gate-b507bf), CC BY 4.0
(https://creativecommons.org/licenses/by/4.0/). It was modified for this project (base removed, ring bottom patched,
split into ring and radar parts at their pivots, glow material slots separated); the full credit line is in
`CREDITS.md`.

## Placement for level designers

- Drag `/Game/Expressway/BP_SKKBExpressway` into the level. Its two gates are edit widgets in the actor's own frame:
  select the actor and move `GateA` and `GateB` in the viewport (or type them in the actor's frame, in centimetres). The
  five shape numbers (`GateRadiusM`, `GateFieldRadiusM`, `FunnelLengthM`, `TubeRadiusM`, `TubeFieldRadiusM`) are on the
  actor too, in the `Expressway|Shape` category of its Details panel; changing them changes only that expressway. The
  whole look follows in the editor; in play it is placed again from the live numbers.
- Keep each gate **150-200 m outside the outermost orbit** of its system. A gate exit carries the flow on a little:
  about 186 m at the defaults (372 m/s over `GateExitFadeS` 1 s), plus whatever speed the ship has of its own; the
  ship then flies on under its own power. Check what lies on the lane behind each gate; a longer `GateExitFadeS`
  carries it farther (3 s is about 558 m), a shorter one stops it sooner.
- Keep the axis within **60 degrees of horizontal** (the ship's maximum pitch is 70 degrees).
- `skkb.Expressway.Show 1` draws the gates (yellow), the two fields (green), the axis (grey) and the funnel rings
  (cyan) while playing. `0` hides them. Development builds only; Shipping has no drawing.
- `skkb.Expressway.ShowFields 1` shows every expressway's gravity-range shells while playing (0 hides them); the
  actor's `bShowGravityRange` does the same from the level. The editor viewport draws the shells by default
  (`bShowGravityRangeInEditor`, on); turn it off to see the level without them.
- The default numbers are a starting point for feel: the speed and the two exits are meant to be tuned by playing.
- For a different shape on a single expressway, edit its `Expressway|Shape` numbers; for a different feel or
  acceleration, give it its own tuning asset (above).

## Known transients

- **R5: a zero gate exit fade.** `GateExitFadeS` at 0 clears the flow the moment the ship crosses the gate. The
  ship keeps its velocity and slows down by its own flight law (and its trigger). That is a documented degrade, not
  an ease; `SideExitFadeS` 0 does the same at the side. A hit recovery's half-life of 0 or below reads as 0.01 s.
- **R6: a running drift boost.** A drift boost already running when the ship enters an expressway is not
  cancelled. The ship's own speed may briefly reach 120 m/s (the drift's boost cap), so the total can be about
  490 m/s instead of 432. The expressway does not fight it.
- **Capture-then-hit overlap.** When a hit lands in the very frame in which a second expressway captures a ship
  that is still easing out of the first one, the absorbed flow becomes the ship's own speed (up to 372 m/s, recovering
  at the first expressway's recorded half-life), and the second expressway is not locked (the lock belongs to the
  first). If the ship is already in the second one's corridor, its flow ramps up at `FlowAccelMs2` on top of that
  recovering own speed for a short while, a brief overshoot like R6's. It needs a hit in that exact frame and no
  probe covers it.

## The test map and the probe lane

`/Game/World/L_SolarSystem` carries the three inter-system expressways (Home-Dense, Dense-Sparse and Home-Sparse), as
`BP_SKKBExpressway` instances: their gates sit 170 m outside each system's edge, and each lane spans the gap between its
two systems. Each lane has a gap at either end equal to 10% of its gate-to-gate length, 50 m gates and 100 m gate
fields.

`/Game/Expressway/L_ExpresswayTest` is a copy of `L_SolarSystem` for acceptance: the three native expressways with their
older shape plus a 2000 m probe lane at z = 400 m, clear of every body and inside the world boundary. The probe lane is
where the feel cases are flown. The test map's three lanes keep the older shape used by the probe and are no longer kept
in sync with the main level's lanes. The test map and its probe lane are temporary: once the probe lane's feel cases are
settled, delete the map (the probe lane actor goes with it).

The tools that build and fly it live outside the repository in `_tools\SKKBExpressway\t7\` (the map builder, a PIE
smoke test, and the 12-case PIE probe with its 74 checks).

The map was rebuilt from the current `L_SolarSystem` after the systems moved (tools in
`_tools\SKKBExpressway\map-refresh\`): the systems are now about 1660-1700 m apart edge to edge, so each tube is
1318-1355 m from gate to gate and the flow reaches its top speed (372 m/s) before the far gate. The main level's
funnels shorten the tube between them. Each system's edge is the farthest
any of its moving bodies can reach, plus that body's radius.
