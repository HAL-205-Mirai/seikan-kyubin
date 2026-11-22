# SKKB ship

`ASKKBShipPawn` is the game's ship: the FlightControl plugin's ship with the game's scout model (a hull, two wings
and a radar, hung on the hull's sockets), the attach points gameplay reads and the distance to the solar system's
centre. The plugin owns the flight, the camera and the flight input; this page covers what gameplay adds on top.
For the flight itself, see [the plugin README](../../../Plugins/FlightControl/README.md).

## Getting the ship

Use `ASKKBShipPawn::GetPlayerShip(WorldContextObject)`. It returns player 0's ship, or `nullptr` when there is no
world, no player controller or no SKKB ship as the pawn, so always check it. Do not `Cast` the pawn yourself: this
is the one place to change if the ship is replaced.

```cpp
if (ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
{
	const FFlightTelemetry Telemetry = Ship->GetTelemetry();
	const float DistanceToCentreM = Ship->GetDistanceToSystemCentreM();
	// ...
}
```

The ship also carries the score and combo system: `GetScoreComponent()` returns its `USKKBScoreComponent`. See
[the score README](../Score/README.md) for the rules, the tuning asset, the delivery and match-end hooks, the
`NearMissTarget` tag, the audio delegates and the debug commands.

## Reading the flight

`GetTelemetry()` returns a copy of `FFlightTelemetry`; read it once per frame.

- `SpeedMs`, `HSpeedMs` and `VSpeedMs` are m/s; `AltitudeM` is m; `PitchDeg` and `RollDeg` are deg; `RatesDeg` is
  deg/s.
- `HeadingDeg` — the nose's world yaw in degrees: 0 = world +X, 90 = world +Y, turning right is positive, range
  [0, 360). A nearly vertical nose keeps the previous heading. This is the HUD compass heading.
- `Throttle` (0–1), `bAfterburner`, `bLanded` and `ActiveDevice` — for the HUD and key prompts.
- `VisualRollDeg` and `VisualPitchDeg` — the visible model's tilt, for effects that follow the model.
- `GetFlightForward()` — the control frame's nose in world space; use it for aiming and shot directions.
- `GetFlightVelocity()` — the body's world velocity in **cm/s**, not m/s like `SpeedMs`.
- `GetDistanceToSystemCentreM()` — the distance from the ship to the nearest stellar system's centre in metres: the
  closest `AStellarSystemActor` (`GetNearestStellarSystem()`), or the world origin in a level without one. Intended
  for the HUD's RAD readout (#7; whether #7's "height" means this is still open).
- The handbrake and the drift: `bHandbrake` is the handbrake held, `bDrifting` says the ship is drifting (its speed
  and slip are past the drift thresholds) and `DriftCharge` is the boost charge a released handbrake grants (0–1; a
  boost needs a charge above 0 and at least `DriftBoostMinCharge`, 0.15, with the throttle held); `SlipDeg` is the
  angle between the
  velocity and the nose; `BoostRemaining` (s) and `BoostPower` (0–1) describe the running release boost;
  `CameraRollDeg` is the camera's roll, + = the camera's right side down, the way `VisualRollDeg` is the model's.

The plugin README's "Reading the flight" section lists the rest of the telemetry.

## The expressway ride

The ship carries `USKKBExpresswayRiderComponent` as `ExpresswayRider` (it ticks before the ship). While an
expressway holds the ship, riding silences the afterburner, the handbrake and the stick's turn and pitch with
`SKKBShipReasons::Expressway`, and the component applies the flow, the pull and the slide as carried velocities
and a hit as a speed override. Read the ride with `GetRide()`, `GetFlow()`, `GetExpressway()` and
`IsRecoveringFromHit()` (all Blueprint pure); the actor, its tuning and the ride are in
[the expressway README](../Expressway/README.md).

## Events and input blocks

The plugin's hooks, used as they are:

- `OnContact` — every physics hit on the body, as an `FFlightContactEvent` (impact speed, point, normal, other
  actor). It also fires each frame while the ship rests against something, so do not treat every event as a new
  impact; the game decides what counts as damage.
- `OnReset` — after `ResetTo`. A `ResetTo` called from inside an `OnContact`, `OnAfterburnerChanged`, `OnDriftChanged` or
  `OnDriftBoost` handler moves the ship at once, but its `OnAfterburnerChanged(false)`, `OnDriftChanged(false)` and
  `OnReset` arrive after the current broadcast has reached every listener, in that order, so no listener sees them
  before the event it was being told.
- `OnAfterburnerChanged(bool bLit)` — the afterburner lit or went out.
- `OnDriftChanged(bool bDrifting)` — the drift started or ended. Time a drifting run from these events (score #8):
  add the time between `OnDriftChanged(true)` and the next `OnDriftChanged(false)`, and settle it when the drift
  ends, the way the prototype settles a drift at its end.
- `OnDriftBoost(float Charge)` — releasing the handbrake granted a release boost, with its charge (0–1). It fires
  once for that boost, even when the boost began and ended within the same frame.
- `SuspendGrip(Seconds)` — asks the flight to do without grip for at least `Seconds`: while the wait lasts, the
  grip pulls stop (`AlignGain`, `DriftAlignGain`, and the backward split's sideways turn), and the velocity keeps its
  outgoing heading — except that a held handbrake's own slide steering keeps working during the wait and still
  bends the path toward the nose. It shares the impact's own timer: the two merge into one wait, the
  larger wins (an impact asks for `ContactGripLossSeconds`); passing time shortens it, and `ResetTo` clears it (both
  the waiting request and the running wait). Call it for gameplay knock-backs and bounce-offs so the ship keeps its
  outgoing velocity.
- `BlockInput(Reason, Mask)` / `UnblockInput(Reason)` — silence flight inputs for a named reason, e.g. while a
  dialogue is open, using the plugin's `EFlightInputMask` bits. Blocking `Pitch` alone still levels off; block
  `Pitch | AutoLevel` to hold the attitude. Take the reason from `Ship/SKKBShipReasons.h`, and add a constant
  there for a new one (e.g. `Dialogue`): C++ callers then get a compile-time check against a typo. Blueprint calls
  type the name by hand, so copy the constant's text exactly. Unblocking a reason that is not blocked logs
  `UnblockInput: no input block for reason '<Reason>'` under `LogFlightControl`, once per reason per process (the
  editor counts as one process, so a later PIE session stays silent), which is how a typo shows up there; an
  unblock that lifts a block is silent.

In Blueprint these are the events and the **Block Input** / **Unblock Input** / **Suspend Grip** nodes. The plugin
README's "Gameplay hooks" section has the details.

## Tuning the ship

The ship's numbers are one data asset: `/Game/Ship/DA_SKKBShipTuning`, a `USKKBShipTuning`. `BP_SKKBShip`'s
`Tuning` points at it, and every ship spawned from the Blueprint flies it. A tuning pass edits the asset, not C++.

**The asset and the C++ defaults.** `USKKBShipTuning`'s class defaults are the game's numbers: the constructor in
`SKKBShipTuning.cpp` assigns the game's own values (the prototype's speed, view, drift and camera numbers, and the
sizes `ModelRadiusM`, `ModelYawDeg` and `CollisionRadiusM`); every other `Control.*` and `Body.*` field follows the
plugin structs' member initialisers. `skkb.Tune` prints a field as `Path = value`, e.g. `Control.TopSpeed = 60`.
These class defaults are what an asset's unedited fields follow, and UE saves only the fields of an asset that
differ from them, so:

- a freshly created asset stores nothing and flies exactly the C++ numbers;
- a field a designer changes is stored in the asset, and the asset keeps that value;
- putting a field back to its default makes it follow C++ again.

Changing a C++ default therefore changes every asset that leaves that field unedited. The test
`SKKB.Ship.TuningDefaults` in `Tests/SKKBShipTuningDefaults.spec.cpp` pins every class default in one
table; a changed default fails it with the field's path and the old and new values, and a new tunable field fails
it until it has a row. When either change is intended, update that table in the same commit — never to silence a
failure you did not mean.

**The details panel.** The asset's details panel groups the fields, in this order:

- **Size** — `ModelRadiusM`, `ModelYawDeg`, `CollisionRadiusM`.
- **Flight and Camera** — the plugin's `Control.*` values, in the subgroups Speed, Turning, Drift, Visual Tilt and
  Camera.
- **Effects** — the speed effects, in Trail (the wing tip trails, `Trail*`) and Speed Lines (`Dust*`), the scout's
  glow in Glow (`Glow*`), and the engine exhaust in Exhaust (`Exhaust*`).
- **Part Motion** — the scout model's own motion: the wings' swing (`WingSwing*`) and the radar (`Dish*`).
- **Body** — the plugin's `Body.*` values, in the subgroups Frame, Input, Camera Probe and Contact.

A field the layout has not learned yet still shows: on the ship, in its group's **Other** subgroup; on the score,
in one final **Other** group. `Body.GroundClearance` is read-only and always equals `CollisionRadiusM`: tune the
collision radius instead. The score asset (`/Game/Score/DA_ScoreTuning`) is laid out in Combo, Speed Income, Near
Miss, Sharp Turn, Drift, Delivery, Energy and Other, and [the score README](../Score/README.md) has its numbers.

In a game world, a ship with an empty `Tuning` (a pure C++ ship) flies the `USKKBShipTuning` class defaults and
warns once in PIE. A plain `UFlightControlTuning` asset, the plugin's own class, is flown for `Body` and `Control`
while the size (and, later, the effects) stay the class defaults; the ship warns once about that too.

The drift values are the prototype's (decision 2 of #3): `DriftMinSpeed` 8, `DriftMaxSpeed` 40, `DriftBoostAccel`
180 and `DriftBoostSpeed` 120. With the ship's 60 m/s top speed the plugin's ×2 defaults would be wrong: the drift
speed cap would sit above it, so entering a drift would speed the ship up. They are ordinary `Control.*` values,
so a PIE edit reaches them like any other, e.g. `skkb.Tune DriftMaxSpeed 45`.

The chase camera frames the ship by speed: at rest 11 m and 100° (measured wingspan 15.8% of screen width at 16:9),
at cruise 60 m/s 12 m and 110° (12.1%), at afterburner 100 m/s 13 m and 120° (9.3%), and at the 432 m/s star gate key
14 m and 140° (5.5%). Height starts at 2.75 m and scales with distance. The 12.6° base tilt plus up to 2.2°
speed tilt puts the ship below the crosshair. The ship-frame spring smooths turns and distance changes without
trailing straight flight. Look-ahead is 0.28 s, capped at 12°, with a 10/s look spring and 0.6 damping; it builds
at 3/s and releases at 10/s, making the ship swing inside then outside the turn. Try `skkb.Tune CameraLookAheadSec 0` for plain lead.
Aiming (right mouse, LT) removes inertia and holds the current framing distance even through speed changes;
release returns smoothly to the speed curve. Try `skkb.Tune ArmLengthGate 15` in PIE, or the spring arm with
`skkb.Tune bChaseCamera false`. The plugin README's Camera section has the details.

The free look (the mouse with the right button held, the button that also aims, or the right stick) orbits the ship
freely (#52): `FreeLookYawLimit` and `FreeLookPitchLimit` are both 180, so the view turns all the way round and over
the top, and the picture pans the way the mouse or stick pushes, upside down and on a climb or dive too (looking
sideways on a climb, the horizon tilts with the ship). Let go, it comes back to behind the ship the shorter way. `skkb.Tune FreeLookPitchLimit 80` gives the plugin's turntable back for a try: yaw
all the way round, the tilt stopping at 80.

**Editing in PIE.** Open the asset's details panel, start PIE and change a value. The flight and the camera read
the numbers every frame, and a size edit re-applies at once to every ship flying the asset: the model's transform,
the collision scale, the camera compensation and the attach points. `Body.Friction` and `Body.Restitution` are the
exception: the plugin copies them into the ship's physical material in `BeginPlay`, so they take effect when the
ship next spawns — restart PIE for those two. In the editor viewport, not playing, a change need not show until
the next PIE.

Stop PIE and the edit is still there: the asset keeps it in memory and shows as unsaved. Save the asset (Ctrl+S) to
keep it. To discard it, undo the edit (Ctrl+Z) while it is still in the undo history (Edit → Undo History shows what
is left), or close the editor without saving the asset. Stopping PIE wipes the undo history if any PIE object got into
it, so Ctrl+Z can fail after Stop; closing without saving always discards. To drop the in-memory edit while the editor
stays open, right-click the asset in the Content Browser and choose **Advanced → Reload**: it reloads the asset from
the file on disk, and when the asset has unsaved changes it asks first and then reverts them (it is not available while
PIE is running). Nothing reaches your teammates until the asset is saved and committed. The
asset is one binary file with no file lock, so let one person edit it at a time and pull the latest before starting.

**`skkb.Tune`.** In a development build, with the game running (PIE, or a packaged Development build; the command
refuses a world that is not a game world), the console command lists and sets the same values:

1. Open the console (`` ` ``) and type `skkb.Tune`: it lists the first SKKB ship's values. On a plain plugin
   tuning the listing also shows the size rows, which the command cannot set (explained below).
   Its header names the ship and the tuning it flies, e.g.
   `skkb.Tune: <Ship>: flies /Game/Ship/DA_SKKBShipTuning.DA_SKKBShipTuning`; each row is one `Path = value`
   line, e.g. `Control.TopSpeed = 60`, `Control.AfterburnerMultiplier = 1.666667` or
   `Control.bChaseCamera = true`. A ship with no tuning asset says `flies the USKKBShipTuning class defaults`,
   and a plain plugin tuning adds `skkb.Tune: size values from the USKKBShipTuning class defaults` and lists
   its own `Body.GroundClearance` (it authors it).
2. `skkb.Tune TopSpeed 70` writes the value into every distinct tuning asset the SKKB ships fly, once per
   asset, and prints one line per asset:
   `/Game/Ship/DA_SKKBShipTuning.DA_SKKBShipTuning: Control.TopSpeed = 70 (1 ship; marked unsaved, save the asset to keep it)`.
   Two ships on one asset print `(2 ships; ...)` and change together. The name is a full path
   (`Control.TopSpeed`) or a leaf exactly one value has (`TopSpeed`), ignoring case; a bool takes
   `true`/`false`/`1`/`0`. A value outside the property's editor limits (`ClampMin`/`ClampMax`) is refused and the
   limit is named; the limits are checked in the editor only. A Tune is one undo step, like a details-panel edit:
   Ctrl+Z reverts it and the ships re-apply. In a packaged Development build there is no asset to save, so the line
   ends `(1 ship; changed in memory only)`.

   A ship on the class defaults is left alone:
   `skkb.Tune: <Ship> flies the class defaults (no tuning asset); left unchanged`. The size fields exist only on
   a `USKKBShipTuning`, so a plain plugin tuning refuses them:
   `skkb.Tune: ModelRadiusM is only on a USKKBShipTuning asset; <asset> is not one`. `Body.GroundClearance` is
   always refused: on a `USKKBShipTuning`,
   `skkb.Tune: Body.GroundClearance is derived from CollisionRadiusM; set CollisionRadiusM instead`; on a plain
   tuning,
   `skkb.Tune: Body.GroundClearance belongs to a plain tuning; only a USKKBShipTuning derives it from CollisionRadiusM`.
   Setting `Body.Friction` or `Body.Restitution` adds `<Path> takes effect when the ship next spawns (restart PIE)`,
   e.g. `Body.Restitution takes effect when the ship next spawns (restart PIE)`.
3. The output is for reading the result back; there is no constructor line to paste. A value you want in C++ is a
   deliberate default change: edit `SKKBShipTuning.cpp` and update `SKKBShipTuningDefaults.spec.cpp`, per the
   tripwire above.

**Japanese field names and tooltips.** The details panel is localized in the editor only, through three editor
localization targets: `SKKBEditorPropertyNames` (field names), `SKKBEditorToolTips` (tooltips) and
`SKKBEditorText` (the group names and the overridden tooltips in the `SeikanKyubinEditor` module). Their configs
are in `Config/Localization/`, their text is under `Content/Localization/<Target>/` with the Japanese in the `ja`
`.po` files, and they are registered in `Config/DefaultEditor.ini`. They are editor-only: not part of the game's
localization, never staged. C++ stays ASCII; Japanese lives in the `.po` files and the READMEs.

After adding or renaming a field, changing a tooltip or a group name, run
`Tools/Localization/update_editor_text.bat` from the repository root: it gathers the text, imports the `ja` `.po`
files, compiles the localization, exports the `.po` files, and lists every entry that has no Japanese yet. It
never invents Japanese: write the missing entries in the `ja` `.po` files and run it again. An open editor shows
newly compiled text only after a restart. Designers work in the Japanese editor; their guide is below.

**Size and collision.** The ship's visible model is five meshes, all set on `BP_SKKBShip` (the ship's maintainer's edit;
setting a component's own mesh is overwritten on construction): `ShipModelMesh` is the hull and `ShipWingLeftMesh`,
`ShipWingRightMesh`, `ShipDishBaseMesh` and `ShipDishMesh` are the wings and the radar, hung on sockets in the hull
mesh (`WingLeft`, `WingRight`, `DishBase`) and in the radar base (`Dish`). `ModelRadiusM` is the **whole model's**
bounding-sphere radius in metres, measured at rest: every part with a mesh is placed through its socket chain with
the wings level and the radar at zero, their bounds are unioned in the hull mesh's frame, and the model is scaled
until that union sphere has the radius. `ModelYawDeg` turns the model's nose onto +X, and the union box's centre is
moved onto the pivot, so the attach point anchors follow the whole model (the scout's -90 yaw puts the box's X half
width at the ship's sides). A part with an empty mesh is hidden and left out of the bounds, and an empty hull mesh does
not switch the measuring off: the parts' own bounds are then the whole model, their socket chains starting at the
hull's origin. At runtime, set the mesh properties and call `ApplyShipTuning()`.

At the start values the whole scout is about 4.16 m wide, 2.86 m long and 1.26 m high (its union sphere is 945.88 cm
before scaling), so it is much wider and a little shorter than the 5.1 m transport it replaces.
`CollisionRadiusM` scales the physics body so its collision mesh's sphere has that radius; the visible model, the
attach points and the camera's position and scale compensate, so only the collision grows. Because the body is the
root, **the actor's scale is owned by `CollisionRadiusM`**: a scale on the spawn transform or on a ship placed in a
level is replaced by the collision scale. Attach anything a feature owns to an attach point or `GetVisualRoot()`,
not to `GetBody()`: the body's scale is the collision radius, not 1.

To change the collision radius, change `CollisionRadiusM` in the asset (try it with
`skkb.Tune CollisionRadiusM 1.5`), never the collision mesh: `SM_SKKBShipCollision` stays a 1 m sphere and the
body's scale does the rest. In PIE, the console command `show collision` draws the sphere as a wireframe; at the
default 1 m it sits inside the model, so from the chase camera it is hidden until the radius grows past the hull.
With the 1 m sphere inside the model (the scout's nose is about 1.4 m from the pivot), the nose sinks about 0.4 m
into a planet before `OnContact` fires; a wing tip reaches about 2.1 m out and sinks much deeper.

## Model motion and glow

The scout's parts move by themselves: `ModelMotion` (`USKKBShipModelMotionComponent`) swings each wing with the
model's inertia and turns the radar, and `Glow` (`USKKBShipGlowComponent`) lights the model's four glow slots. Both
are default subobjects of `ASKKBShipPawn`, so `BP_SKKBShip` needs no component wiring.

**Parts and sockets.** The hull is `ShipModel`; the pilot's left and right wings hang on the hull mesh's `WingLeft`
and `WingRight` sockets, the radar's base on `DishBase`, and the radar's dish on the base's `Dish` socket. The parts
are visual only (`NoCollision`, no overlap events) and take the hull's scale, yaw and centring; a part whose mesh is
empty is hidden and still.

**The wings.** Each wing is a spring-damper around its root hinge, driven by the vertical acceleration of its own
reference point: a point on the wing that follows the visual root (the player's view of the model, bank included).
Acceleration up swings both tips down; a roll swings them opposite ways; steady flight eases them back level.
`WingSwingMaxDeg` is the limit at every moment, `WingSwingGainDegPerMs2` maps acceleration to a swing,
`WingSwingFrequencyHz` is the spring's frequency and `WingSwingDampingRatio` its damping (below 1 overshoots a
little, the "swing" feeling). The sign is the model's: a positive angle raises the wing tip. No gravity is added:
in space there is no down. The spring integrates in substeps of at most 1/120 s, shrunk further with its frequency
and damping so that each is at most 1 / (omega (1 + zeta)) and at most 256 in all, so a low frame rate or a hitch
does not blow it up at any setting the panel allows.

**The radar.** The base turns without end at `DishYawSpeedDegS`: **positive is clockwise seen from above** (UE's
positive yaw turns +X toward +Y; 45 is the start value). The dish pitches between `DishPitchMinDeg` and
`DishPitchMaxDeg` on a sine of period `DishPitchPeriodS`; the two fields are clamped to 0..68 deg in the asset
because more hits the yoke. A positive pitch raises the dish, which is a negative UE roll. Each ship starts at phase
0, so the same numbers give the same picture in a test or a screenshot. The angles are the total time at the current
numbers, so a live edit of the speed or the period makes the dish jump (a `DishYawSpeedDegS` change moves it by the
elapsed time times the change); restart PIE to see a new setting from phase 0.

**Teleports, resets and spawns.** `OnFlightRelocated` (the flight's hook, called by `ResetTo` and `TeleportTo`)
resets the expressway ride first — `ResetRide` clears its carried velocities, speed override, steer bias and input
block — then zeroes both wings and drops their acceleration history, so a jump never shows as a swing; the radar keeps
its phase. A fresh ship starts level in `BeginPlay`, and the next two steps after a reset measure nothing. A model
edit that moves the wings' reference points in one frame — a size or yaw change, a socket, a swapped part mesh or a
wing mesh whose bounds moved — drops the history too, so it does not read as a swing either.

**Tick order.** The expressway ride has no tick of its own: it steps inside the ship's tick from `OnBeforeCommand`,
before the command is built, so the ride's levers are in this frame's command. `ModelMotion` then ticks after the ship
(it adds the ship's tick as a prerequisite, in the post-physics group) and `SpeedFx` after `ModelMotion` (the pawn's
`BeginPlay` adds that edge), so the trails sample this frame's wing tips. The ship never waits for the motion or the
speed effects.

**Glow.** The hull's `M_Thruster`, `M_NoseLens` and `M_CanopyGlass` slots and the dish's `M_FeedBall` slot each get a
dynamic material instance in a game world; the colours come from the material instances (`MI_SKKBScout*`) and the
intensities from the tuning's `GlowThrusterIntensity`, `GlowNoseLensIntensity`, `GlowCanopyIntensity` and
`GlowFeedBallIntensity`, which **replace** the instances' preview `Intensity` at runtime (the number is written
straight into the instance's `Intensity` scalar; it is not a multiplier on the preview). `ApplyShipTuning()` lights
them, so construction, `BeginPlay` (which applies the numbers unconditionally, so a ship never depends on how it
reached the game world) and a live asset edit (the same edit-version check that re-applies the size) all reach them.
A template (a class default, an archetype) and an editor world are left alone: the editor viewport (not PIE) shows
the material instances' own preview intensity, and a ship placed in a map is lit only once it plays in a game world.
Judge the colours and glow in PIE. The instances are C++-only today: `Glow->GetGlowMaterial(SlotName)` returns a
slot's material instance (it is not a `UFUNCTION`), for future glow work.

The thruster now follows the exhaust: once the exhaust is running (below) it rewrites the `M_Thruster` instance's
`Intensity` and `Color` every frame, so `GlowThrusterIntensity` is the nozzle's full-thrust brightness,
`ExhaustNozzleBurnerIntensity` its full-burner brightness and `ExhaustNozzleIdleIntensity` its brightness at rest.
`ApplyShipTuning` re-applies the exhaust's last frame right after `ApplyGlow`, so the glow's thruster write never
shows: at throttle 0 the nozzle keeps its idle glow, even while paused. The other three slots keep the plain glow
above.

**The scout assets.** They come from the Polyfork kit under CC BY 4.0; see `CREDITS.md` at the repository root. The
scout meshes and materials are imported assets owned by the ship's maintainer: to change them, ask the maintainer.
Never use the editor's **Reimport** on them: it restores Interchange's auto-generated collision and materials.

## Engine exhaust

`USKKBExhaustFxComponent` (the ship's `ExhaustFx`) is the engine exhaust (#74), in five layers: the nozzle's glow, a
halo around the nozzle, a heat haze, the motes out of the engine and the plume, a long blue-violet beam with a soft
outer glow around it. The component is a default subobject of `ASKKBShipPawn`, so `BP_SKKBShip` needs no component
wiring or resave, and it builds its halo, haze, motes and plume at `BeginPlay` on
the `ExhaustNozzle` attach point; the haze, motes and plume are turned 180 degrees so their +X points out of the
nozzle. It ticks in the post-physics group after `ModelMotion` (the pawn's `BeginPlay` adds that prerequisite), so it
writes the frame after the model has moved. Read it with `Ship->GetExhaustFx()` (in Blueprint, **Get Exhaust Fx**):
`GetThrustLevel()` and `GetBurnerLevel()` are the motes' and the haze's ramped levels, `GetPlumeThrustLevel()` and
`GetPlumeBurnerLevel()` the plume's, and `GetHalo()`, `GetHaze()`, `GetMotes()`, `GetPlume()` and `GetPlumeGlow()`
are the built layers.

**States.** The exhaust follows the throttle. A lit afterburner or a running release boost (`BoostRemaining > 0`)
drives the burner instead, at `max(afterburner ? 1 : 0, BoostPower)`, so a boost at throttle 0 shows the exhaust;
speed alone never lights it. Three pairs of levels chase the same thrust and burner targets: the motes' and the
haze's, the plume's and the nozzle's. When the input changes, all three start moving on that same step and run side
by side, each at its own rates, all linear. The motes and the haze ramp fast: their levels move at `1/ExhaustRiseS`
per second going up and `1/ExhaustFallS` going down. The plume's levels rise at the same `1/ExhaustRiseS` but fall at
`1/ExhaustPlumeFallS` (1 s by default). So after the throttle drops to 0 the motes and the haze stop spawning after
`ExhaustFallS` (motes already spawned live out their lifetime), while the beam, which began shrinking at the same
moment, keeps shrinking and fading until `ExhaustPlumeFallS`. When the afterburner goes out with the throttle still
full, the plume's burner level falls the same way, so the beam shrinks back to its full-thrust length over
`ExhaustPlumeFallS`; its `Burner`, the beam's colour, follows the plume's own burner level. With the throttle at 0
and no boost all four of these levels end at exactly 0, neither haze sprites nor motes spawn and the plume is hidden.
The nozzle's pair is ramped at `1/ExhaustNozzleRiseS` and `1/ExhaustNozzleFallS`: it brightens with a short rise,
cools down slowly, still glowing after the motes, the haze and the plume have stopped, and at rest keeps
`ExhaustNozzleIdleIntensity`, like a real engine. For every level a time of 0 jumps at once, and a level within 1e-4
of its target snaps to it.

**The layers.** The nozzle's glow is the hull's `M_Thruster` instance: `Intensity` is
`Idle + Lerp(Lerp(0, Full - Idle, NozzleThrust), Burner - Idle, NozzleBurner)` with `ExhaustNozzleIdleIntensity`,
`GlowThrusterIntensity` and `ExhaustNozzleBurnerIntensity`, so it is the idle glow at rest, the full-thrust number at
full thrust and the burner number at full burner. Its `Color` runs from the parent material's `Color` (the cyan)
to its `BurnerColor` (the violet) with the nozzle's burner level; a parent without `BurnerColor` keeps its `Color`, and a
parent without `Color` gets the intensity only. The halo is a camera-facing sprite (`<component>Halo`, a
`UMaterialBillboardComponent` drawing `M_SKKBExhaustNozzleHalo`) 10 cm behind the nozzle point, clear of the engine
housing's rim (7.15 cm), so the hull around the nozzle cannot cut it: it is `ExhaustHaloSizeM` across, takes the
nozzle's colour and shines at the nozzle's brightness times `ExhaustHaloShare`. Its material has a white core
(`CoreSize`) inside the coloured rim, so the centre stays white-hot at every colour while the nozzle itself keeps the
hue. The haze is
`NS_SKKBExhaustHaze`, soft camera-facing sprites that bend the view behind them:
`ExhaustHazeStrength`/`ExhaustHazeBurnerStrength` is how strongly the air wobbles (above 0, 40 sprites a second spawn,
each living 0.5 s; `SKKBExhaust::HazeSpritesPerSecond` and `HazeLifetimeS`), `ExhaustHazeLengthM`/
`ExhaustHazeBurnerLengthM` how far behind the nozzle a sprite drifts in its life, and `ExhaustHazeWidthM`/
`ExhaustHazeBurnerWidthM` the diameter a sprite grows to (it starts at half). The sprites also keep
`ExhaustMoteInheritShare` of the ship's velocity, like the motes. The motes spawn at
`ExhaustMotesPerSecond`/`ExhaustMotesBurnerPerSecond`, live `ExhaustMoteLifetimeS`, leave at
`ExhaustMoteEjectSpeedMs` with `ExhaustMoteSpreadMs` of scatter, are `ExhaustMoteSizeM` across and keep
`ExhaustMoteInheritShare` of the ship's velocity.

The plume is two `UStaticMeshComponent`s, `<component>Plume` (the beam) and `<component>PlumeGlow` (its outer glow),
both drawing `SM_SKKBExhaustPlume`: a soft cone 1 m long along +X from its open nozzle end, 1 m across there
(radius `50 (1 - x/100)^0.4` cm), so the relative scale is the size in metres. The beam's scale is
(`length`, `ExhaustPlumeWidthM`, `ExhaustPlumeWidthM`), where the length runs from `ExhaustPlumeLengthM` at full
thrust to `ExhaustPlumeBurnerLengthM` at full burner; the glow is the same mesh, `ExhaustPlumeGlowLengthScale` times
as long and `ExhaustPlumeGlowWidthScale` times as wide. Each has a dynamic instance of its own material instance
(`MI_SKKBExhaustPlume`, `MI_SKKBExhaustPlumeGlow`); C++ writes two scalars on it every frame: `Intensity` (the beam
from `ExhaustPlumeIntensity` to `ExhaustPlumeBurnerIntensity`, the glow `ExhaustPlumeGlowShare` of that) and
`Burner` (the plume's burner level). Both are hidden while the length is 0. The material, `M_SKKBExhaustPlume`, is one
additive unlit Custom node: it finds where the camera ray passes closest to the plume's axis, so the centre line is
bright and the edge fades to nothing from every angle; the colour runs white -> cyan -> violet along the beam, with a
white centre line near the nozzle. Its cyan-to-violet breakpoint moves with `Burner`, from 0.7 of the beam's length
at full thrust (`MidEndCruise`) to 0.45 at full burner (`MidEndBurner`), so both beams read white, cyan, then violet,
and the burner beam turns violet sooner.

Every layer's value is `Lerp(Lerp(0, Full, ThrustLevel), Burner, BurnerLevel)`: off is always 0. Both systems, the
halo and the plume are visual only (no collision, overlaps, shadow, decals or navigation), with unlit translucent
materials, so the lighting channels do not matter; the systems tick last (`ForceTickLast`), after the exhaust has
written the frame. In development builds `GetHazeCount()` and `GetMoteCount()` give the live sprite and mote counts,
for probes.

**Numbers and colours.** The numbers are the tuning asset's `Exhaust*` fields, in **Effects → Exhaust**;
`GlowThrusterIntensity` stays the nozzle's full-thrust brightness. Colours are never tuning fields. The exhaust
uses one blue-violet palette (linear): white (1, 1, 1), cyan (0.25, 0.75, 1.0) and violet (0.45, 0.15, 1.0). Cyan at
cruise and violet at burner cover the nozzle, its halo and the motes. The nozzle's two colours are
`MI_SKKBScoutThruster`'s `Color` (the cyan) and `BurnerColor` (the violet); the halo takes the nozzle's and keeps its
white core. The motes' two colours are user parameters authored in `NS_SKKBExhaustMotes`, (0.25, 0.75, 1.0, 0.8) at
cruise and (0.45, 0.15, 1.0, 1.0) at burner; C++ writes only the scalar `User.Burner` (0-1) and the system mixes the
colours itself. The plume's three colours and its shape values are in its two material instances; C++ writes only
`Intensity` and `Burner`. The nozzle's colour is always read from its parent
material, so applying the same burner frame again gives the same colour and a zero burner gives the parent's `Color`
back. A tuning edit with no step after it (a paused world) shows at once: `ReapplyFrame` puts the last levels back
with the current numbers.

**The attach point.** `ExhaustNozzle` hangs on the visual root at the model's `Tail` anchor: the engine nozzle's
centre (see Attach points below). Like every attach point it faces forward; the haze, motes and plume turn 180
degrees under it (the plume starts at the point itself), and the halo hangs 10 cm behind it, out along the exhaust.
Its offset is the measured row (0.071468, 0, -0.241803) m from `Tail`, fixed metres measured at `ModelRadiusM` 2.6;
after a size change, re-measure it with `skkb.NudgeAttachPoint`.

**The mote cap.** `NS_SKKBExhaustMotes` caps its particles at 1000 (a fixed count; in UE 5.7 that caps CPU emitters
too). C++ limits the spawn rate to `900 / max(ExhaustMoteLifetimeS, 0.1)`, so a steady exhaust keeps at most about
900 alive. A live lifetime edit can briefly overshoot, because particles keep the lifetime they were born with; the
asset's cap still holds, and development builds show Niagara's on-screen notice.

**Relocations.** A teleport, a reset or a respawn (`OnFlightRelocated`) clears every level and restarts the haze and
mote systems where the ship now is, so no burning exhaust and no old sprites or motes outlive the jump; the plume is
hidden on the same frame, even in the middle of its fade, the nozzle and its halo drop to the idle glow at once, and
the next step with zero input stays at rest.

The assets are in `Content/FX/Exhaust/`: `M_SKKBExhaustNozzleHalo` (additive and unlit, with `Color`, `Intensity`
and `CoreSize`), `NS_SKKBExhaustHaze` with its `M_SKKBExhaustHazeSprite` (pixel normal offset refraction 2, opacity
0) and `T_SKKBExhaustHazeNormal`, `NS_SKKBExhaustMotes` with its `M_SKKBExhaustMote`, and the plume's
`SM_SKKBExhaustPlume`, `M_SKKBExhaustPlume`, `MI_SKKBExhaustPlume` and `MI_SKKBExhaustPlumeGlow`. The halo's
material and the two systems are loaded in the component's constructor; the plume's three assets are loaded at
`BeginPlay` from their paths (`SKKBExhaustFxParams::Paths`). An asset a class constructor loads stays rooted for the
editor's lifetime, and rebuilding such an asset from an editor script crashes UE 5.7 (`!IsRooted()` in
`DeleteAllMaterialExpressions`), so the plume's asset tools can be run again. A missing plume asset is skipped with
the exhaust's one warning; the beam needs the mesh and its instance, the glow the mesh and its own.

## 日本語の使い方

この節は、C++ を触らないプランナー向けです。船とスコアの数値は、エディタで開けるアセットで変えます。

- 船: `Content/Ship/DA_SKKBShipTuning`
- スコア: `Content/Score/DA_ScoreTuning`

Content Browser の検索でアセット名を入力すると開けます。数値を変えるのはこの2つのアセットだけで、C++ は触りません。

### エディタを日本語にする

メニューの Edit → Editor Preferences を開き、General → Region & Language を選んで、**Editor Language** を「日本語」にします。

同じ画面の **Use Localized Property Names** は初期設定でオンです。オフにしていると項目名が英語のままになるので、オンに戻してください。

### PIE で数値を変える

1. アセットをダブルクリックして開き、詳細（Details）パネルを表示します。
2. PIE を開始し、詳細パネルで数値を変えます。飛行とカメラはその場で変わり、サイズ（見た目の大きさと当たり判定）もその場で変わります。エフェクト（翼端の軌跡、スピードライン、噴射）、発光の明るさ、パーツの動き（翼の揺れとレーダー）も同じです。
3. **摩擦（Friction）** と **反発（Restitution）** だけは、次に PIE を開始したとき（船が生まれ直すとき）に反映されます。
4. PIE を停止しても変更は残ります。アセットは未保存になります。残したいときは Ctrl+S で保存します。いらないときは、変更が取り消し履歴に残っている間に Ctrl+Z を押すか、保存せずにエディタを閉じます。PIE を停止すると、PIE のオブジェクトが履歴に入っていた場合は取り消し履歴ごと消えることがあります。エディタを開いたまま変更を捨てたいときは、Content Browser でアセットを右クリックして **Advanced → Reload** を選びます。ディスク上のファイルから読み直し、未保存の変更があれば確認のうえ破棄します（PIE 中は使えません）。
5. PIE をしていないエディタの画面では、変更がすぐ見た目に反映されないことがあります。確認は PIE で行ってください。

### 項目の並び

- 船のアセットは、上から **サイズ（Size）→ 飛行とカメラ（Flight and Camera）→ エフェクト（Effects）→ パーツの動き（Part Motion）→ 機体（Body）** の順です。エフェクトは、翼端の軌跡（Trail）、スピードライン（Speed Lines）、発光（Glow）、噴射（Exhaust）に分かれます。パーツの動きは、翼（Wings）とレーダー（Radar）に分かれます。
- 発光（Glow）は4つの明るさ（推進器・機首のライト・キャノピー・レーダーの先端）です。色はマテリアルインスタンス側で、明るさだけをこのアセットで変えます。ただし推進器の明るさは噴射（Exhaust）に合わせて変わり、推力0でアフターバーナーもブーストも出ていなければ「待機時の噴射口の発光」の明るさで光り続けます。エディタの画面（PIE でないとき）はマテリアルインスタンスのプレビュー値が出るので、見た目の確認は PIE で行ってください。
- 噴射（Exhaust）は5つの層です。噴射口の発光、噴射口のまわりの光の輪、陽炎（後ろの景色のゆらぎ）、光の粒、噴射光です。推力とアフターバーナー（またはブースト）に合わせて強くなります。推力0でも、アフターバーナーかハンドブレーキを離したときのブーストが出ている間は光ります。どちらも出ていなければ、推力を0にした瞬間から、すべての層が同時にそれぞれの時間で弱まり始めます。陽炎と光の粒は「光の粒と陽炎の消える時間」（ExhaustFallS）で出なくなります（すでに出た光の粒は寿命まで残ります）。噴射光も同じ瞬間から縮み始め、それより長い「噴射光が消えるまでの時間」（ExhaustPlumeFallS、初期値 1 秒）をかけて消えます。噴射口の発光と光の輪はさらにゆっくり冷めて、待機時の明るさに戻ります。
- 噴射光は、噴射口から後ろへ長く伸びる光の帯と、そのまわりのやわらかな輝きの2つでできています。伸びるときは陽炎や光の粒と同じ「噴射の立ち上がり時間」を使い、消えるときは自分の「噴射光が消えるまでの時間」を使います。推力を全開にしたままアフターバーナーを切ったときも、同じ時間をかけて全力噴射時の長さと色に戻ります。長さと明るさは全力噴射時とアフターバーナー時の2つずつの数値の間で変わります。太さは噴射口での直径で、先に行くほど細くなります。外側の輝きの明るさ・太さ・長さは、噴射光に対する割合や倍率で決めます。
- 噴射の色は青紫の組み合わせです。白（1, 1, 1）、シアン（0.25, 0.75, 1.0）、紫（0.45, 0.15, 1.0）を使います。噴射口、光の輪、光の粒はシアンで、アフターバーナー（またはブースト）が強いほど紫に近づきます。光の輪の中心はどの色でも白く光ります。噴射光は噴射口の近くが白く、先に向かってシアン、紫に変わります。全力噴射時もアフターバーナー時も、白、シアン、紫の順に見えます。アフターバーナー時のほうが、紫に変わる位置が噴射口に近くなります。色はこのアセットではなく、マテリアルインスタンスと Niagara システムの側にあります。
- スコアのアセットは、**コンボ（Combo）→ 速度に応じた獲得量（Speed Income）→ ニアミス（Near Miss）→ シャープターン（Sharp Turn）→ ドリフト（Drift）→ 配送（Delivery）→ エネルギー（Energy）** の順です。
- まだ分類されていない項目は「その他（Other）」に入ります。船では各グループの中、スコアでは最後のグループに表示されます。
- 「原点から船底までの距離」の項目は編集できません。衝突半径に連動しています。

単位は項目の説明に書いてあります（m、m/s、度、秒、倍率など）。

### 気をつけること

- アセットは1つのバイナリファイルで、ファイルロックはありません。同じアセットを同時に2人で編集すると競合し、片方の変更を失うおそれがあります。**一度に1人だけ**が編集し、編集を始める前に最新を pull してください。
- レーダーの回転速度（DishYawSpeedDegS）や上下の周期（DishPitchPeriodS）を PIE 中に変えると、皿の向きがその場で飛びます。角度は「PIE 開始からの経過時間 × 今の値」で決まるためです。新しい値は PIE を開始し直すと最初から確認できます。
- 保存しただけでは他の人には届きません。保存したアセットをコミットして共有します。Git の操作がわからないときは、保存してから担当のプログラマーに声をかけてください。

## Attach points

Named places on the ship, one scene component each, read with `GetAttachPoint(ESKKBAttachPoint::...)` (the
component) or `GetAttachPointTransform(...)` (its world transform); in Blueprint, **Get Attach Point** with a
dropdown. Attach your effects to the component, or spawn things at its transform.

- `CargoMuzzle` — on the body, 0.4 m ahead of the model's nose (about 1.8 m forward of the ship's centre; the nose
  itself is about 1.4 m from the pivot); cargo
  leaves at `GetAttachPointTransform(ESKKBAttachPoint::CargoMuzzle)`. It follows the flight direction, not the
  model's bank, so cargo leaves where the ship is going.
- `WingTipLeft` / `WingTipRight` — on their wings (`WingLeft` / `WingRight`), at the model's sides, read with
  `GetAttachPoint(ESKKBAttachPoint::WingTipLeft / WingTipRight)`. They follow the model's bank and extra pitch and
  the wing's own swing, so trails and speed effects leave from the visible wing tips; on a ship whose wing mesh is
  empty they fall back to the visual root. The tip offsets are fixed metres measured at `ModelRadiusM` 2.6: after a
  size change the tips sit a few centimetres off the corners, so re-place them with `skkb.NudgeAttachPoint`.
- `CargoRing` — on the visual root, at the model's origin; the held cargo ring hangs there, so it follows the model's
  bank and extra pitch.
- `ExhaustNozzle` — on the visual root, at the model's `Tail` anchor: the engine nozzle's centre, where the exhaust's
  halo, haze, motes and plume hang (the haze, motes and plume turned 180 degrees so their +X points out of the
  nozzle). Its offset is the measured (0.071468, 0, -0.241803) m, fixed metres measured at `ModelRadiusM` 2.6: after
  a size change, re-measure it with `skkb.NudgeAttachPoint`.

### The table

Every point is a row in `SKKBShipAttachPoints.cpp`:

```cpp
// { Point, Parent, Anchor, Offset (m)[, Mirror] },
{ ESKKBAttachPoint::CargoMuzzle, ESKKBAttachParent::Body, ESKKBAttachAnchor::Nose, FVector(0.4, 0.0, 0.0) },
{ ESKKBAttachPoint::WingTipRight, ESKKBAttachParent::WingRight, ESKKBAttachAnchor::Right, FVector(-0.4714, 0.0, -0.2977), ESKKBAttachPoint::WingTipLeft },
```

- **Parent**: `Body` follows the flight direction; `Visual` (the plugin's `VisualRoot`) also follows the model's bank
  and extra pitch; `WingLeft` / `WingRight` hang on that wing, so the point follows its swing too (the visual root
  while the wing's mesh is empty).
- **Anchor**: a place on the visible model, from its bounding box: `Origin`, `Nose`, `Tail`, `Right`, `Left`, `Top`,
  `Bottom`. Each lies on the ship's own axis (`Nose` is straight ahead of the centre, `Right` straight to the right),
  so a new model moves the points with it.
- **Offset**: metres from the anchor, X forward, Y right, Z up.
- **Mirror** (optional): a second point the row also makes, with Y negated, so a pair stays symmetric.

**Adding a point**: add its name to `ESKKBAttachPoint` in `SKKBShipAttachPoints.h` (anywhere before `Count`),
then a row to the table. The ship builds the component, named after the point, and finds it by that name; no
Blueprint change. The test `SKKB.Ship.AttachPoints` fails if a name has no row. **Do not rename a point**
others use: its name is the component's name and the value Blueprint pins store, so add a new point instead.

**Tuning a point** in PIE, without rebuilding (development builds only):

1. Open the console (`` ` ``) and type `skkb.ShowAttachPoints 1`: every point shows its axes (red forward, green
   right, blue up) and its name. Judge positions with the ship at rest: in flight the drawing trails the ship by
   speed / frame rate. A `HighResShot` misses them (they last one frame); `Shot showui` keeps them.
2. `skkb.NudgeAttachPoint CargoMuzzle 0.1 0 0` moves a point by metres (X forward, Y right, Z up) on the ships in
   the level, until play ends or the ship respawns. Nudging a mirrored point moves its pair. Each nudge prints the
   point's row with the ship's total offset, e.g.
   `{ ESKKBAttachPoint::CargoMuzzle, ESKKBAttachParent::Body, ESKKBAttachAnchor::Nose, FVector(0.5, 0.0, 0.0) },`
3. Paste that row over the old one in `SKKBShipAttachPoints.cpp`, update the pinned rows in
   `SKKBShipAttachPoints.spec.cpp` ("pins the game's attach point rows"), and build once.

**Do not edit `BP_SKKBShip`.** It is a binary asset owned by the ship's maintainer, and parallel edits conflict.
Attach your own components in C++ at runtime instead; a `USKKBShipModuleComponent` joins the ship when it
registers (see Adding input below).

```cpp
// ModuleClass is the module's class: the C++ class, or its Blueprint child that sets the context and action.
if (Ship && ModuleClass)
{
	UExampleShipModule* Module = NewObject<UExampleShipModule>(Ship, ModuleClass);
	Module->RegisterComponent(); // the ship binds it and adds its contexts
	// later: Module->DestroyComponent(); unregisters it and removes its contexts
}
```

Your own effects can also attach to `GetVisualRoot()` at runtime: its scale is always 1, and it follows the model's
bank and extra pitch. Do not attach to `GetBody()`: the collision radius scales it, so a child of the body would grow
with the hull. A position the whole team shares belongs in the attach point table, a text file that merges cleanly,
rather than in the Blueprint.

## Adding input: ship modules

`USKKBShipModuleComponent` is a component that rides on the ship: it brings its own mapping contexts, binds its
own actions on the ship's enhanced input component, and needs no change to the ship's Blueprint.

- One component per feature. It joins the ship when the component registers and leaves when it is destroyed.
  Attaching one after the ship is already possessed takes effect at once, and its contexts follow possession
  changes.
- Put one context per module in `InputContexts` at priority 1 or higher. The flight's context is 0, and the game's
  `IMC_Global` is 1 (equal-priority order is unstable). List only contexts your module owns: never list shared contexts
  such as `IMC_Global` or `IMC_Flight`, because unregistering a module removes its listed contexts.
- Bind the actions in C++ in `BindShipInput_Implementation`; a Blueprint child can set the context and action
  assets, but it cannot bind them. A Blueprint override of **Bind Ship Input** cannot bind anything (there is no
  Blueprint-callable `BindAction` on `UEnhancedInputComponent`), and Blueprint Enhanced Input event nodes are not
  bound for a module attached after possession. The ship calls it again whenever it binds a new input component,
  so keep it to bindings, not one-time setup.
- Free keys: gamepad R3; keyboard E, F, F2 and Q. Gamepad LT and right mouse are aiming (`IA_Aim` in `IMC_Global`),
  and gamepad X and left mouse are the cargo launch (`IA_CargoLaunch` in `IMC_Cargo`). Gamepad B is the handbrake
  (`Flight_Handbrake_Pad`), and it also closes the pause menu: do not take it. Do not take Esc, P and Menu (the pause
  menu) — `ASKKBPlayerController` owns them. The plugin README's Input section lists what the flight already uses.

```cpp
// ExampleShipModule.h — a module with its own context and one action.
#pragma once

#include "CoreMinimal.h"
#include "Ship/SKKBShipModuleComponent.h"
#include "ExampleShipModule.generated.h"

class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;

UCLASS(Blueprintable)
class SEIKANKYUBIN_API UExampleShipModule : public USKKBShipModuleComponent
{
	GENERATED_BODY()

protected:
	virtual void OnRegister() override;
	virtual void BindShipInput_Implementation(UEnhancedInputComponent* Input) override;

	/** Set them on a Blueprint child of this component, or load them in the constructor. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Input")
	TObjectPtr<UInputMappingContext> ModuleContext;

	UPROPERTY(EditDefaultsOnly, Category = "Ship|Input")
	TObjectPtr<UInputAction> ExampleAction;

private:
	void OnExampleAction();
};
```

```cpp
// ExampleShipModule.cpp
#include "ExampleShipModule.h"

#include "EnhancedInputComponent.h"
#include "InputAction.h"

void UExampleShipModule::OnRegister()
{
	// The ship reads InputContexts inside Super::OnRegister (RegisterModule), so add the context before it.
	if (ModuleContext && !InputContexts.ContainsByPredicate(
		[this](const FSKKBShipInputContext& Entry) { return Entry.Context == ModuleContext; }))
	{
		FSKKBShipInputContext& Entry = InputContexts.AddDefaulted_GetRef();
		Entry.Context = ModuleContext;
		Entry.Priority = 1; // above the flight's 0; the game's IMC_Global is also 1
	}

	Super::OnRegister();
}

void UExampleShipModule::BindShipInput_Implementation(UEnhancedInputComponent* Input)
{
	if (Input && ExampleAction)
	{
		Input->BindAction(ExampleAction, ETriggerEvent::Started, this, &UExampleShipModule::OnExampleAction);
	}
}

void UExampleShipModule::OnExampleAction()
{
}
```

## Field of view and camera shake

The flight owns the camera's field of view; a gameplay override is set by reason, like an input block:

```cpp
Ship->SetFOVOverride(SKKBShipReasons::Aim, 88.f); // ease the view to 88 deg while aiming
Ship->ClearFOVOverride(SKKBShipReasons::Aim);        // back to the flight's own FOV
```

- The value is a horizontal field of view in degrees, the unit of `UCameraComponent::FieldOfView`; the view eases
  toward it at `FOVInterpSpeed`. Several reasons may be active: the one set last wins, and clearing every reason
  returns to the speed-keyed FOV.
- Aiming uses **88°** horizontal.
- The reason comes from `Ship/SKKBShipReasons.h` (`SKKBShipReasons::Aim`), like an input block's: in C++ a
  literal defeats the compile-time typo check, and a Blueprint call must copy the same text. Clearing a reason that
  is not set logs `ClearFOVOverride: no FOV override for reason '<Reason>'` under `LogFlightControl`, once per reason
  per process (the editor counts as one process, so a later PIE session stays silent); clearing an active reason is
  silent.

Aiming also takes the chase camera's inertia away and holds framing, by the same reason:

```cpp
Ship->BlockCameraInertia(SKKBShipReasons::Aim);   // no spring on the position, the view back on the ship
Ship->HoldCameraFraming(SKKBShipReasons::Aim);    // keep the distance reached when aiming began
Ship->ReleaseCameraFraming(SKKBShipReasons::Aim); // return smoothly to speed framing
Ship->UnblockCameraInertia(SKKBShipReasons::Aim); // the inertia comes back
```

`ASKKBPlayerController::StartAim` and `StopAim` manage the hold and block with the FOV override; the plugin README's Camera section
has the details.

Camera shake needs no ship hook: call `ClientStartCameraShake` on the player controller. The player camera manager
adds that one-off shake on top of the view. The chase camera also shakes continuously, from
`Control.CameraShakeAmplitude` (0.0125 m here) and `Control.CameraBurnShakeAmplitude` (0.021 m): a slow shake that
grows with the speed's share of the afterburner's top speed, and a fast one that grows from `TopSpeed` to that top
speed. `ClientStartCameraShake` still works on top of it.

```cpp
// ShakeClass is your TSubclassOf<UCameraShakeBase>.
if (APlayerController* PC = Cast<APlayerController>(Ship->GetController()))
{
	PC->ClientStartCameraShake(ShakeClass);
}
```

The plugin README's "Camera" section has more.

## Speed effects

`USKKBSpeedFxComponent` (the ship's `SpeedFx`) flies two effects: a white ribbon on each wing tip and the lines
that stream past the camera. `FSKKBSpeedFx` (`SKKBSpeedFx.h`) holds the rules and `USKKBShipTuning` the
numbers; the component measures the ship and the camera each frame and hands the result to Niagara. Only a locally
controlled ship shows them: on any other ship the trails lay no new points and the lines' strength fades out. It
builds its Niagara components at `BeginPlay` — the ribbons on `WingTipLeft`/`WingTipRight`, the lines on the ship's
camera — so `BP_SKKBShip` needs no resave.

**Wing tip trails.** The ribbons lay 60 points a second. A new point's opacity is `TrailAlpha` (0.3) times a strength:
the ship speed's share of the way from `TrailMinSpeedMs` (20 m/s) to `TrailFullSpeedMs` (60 m/s), eased at
`TrailFollowRate` (10 /s). A point keeps the opacity it was born with. The tips lay points for as long as the strength
is above 0, so a slowing or stopping ship's trail thins out to nothing instead of ending in a flat cut, and a drift's
40 m/s shows half the strength. A point lives at most `TrailLifetimeS` (0.8 s), shortened so the ribbon is about
`TrailMaxLengthM` (20 m) long at speed. A ribbon leaves its tip at `TrailStartWidthM` (0.06 m), reaches `TrailEndWidthM`
(0.45 m) at its far end, and fades with age to nothing at 90 percent of a point's life, so the oldest live point is dark
too. `M_ShipTrail` raises the result to the power 1.1 so the tail falls away faster: a material's output is linear
light, where the prototype's numbers went straight to the screen. The ribbon's age fade reads the share of the current
speed, so after a speed change its fade is off for up to a point's life (0.8 s). A tip that jumps more than
`TrailJumpResetM` (40 m) in one step — a reset, a warp — drops both ribbons instead of stretching them across the jump.

**Speed lines.** Thin white lines that stream past the camera. Their strength is the ship speed's share of the
way from `DustMinSpeedMs` (40 m/s) to the afterburner's top speed, eased at `DustFollowRate` (6 /s): they spawn at
that share of `DustMaxPerSecond` (2000 /s) and live `DustLifetimeS` (0.6 s). The flow is the ship's own velocity,
capped at `DustMaxFlowMs` (180 m/s) to set a line's direction and length; the lines stay in the world where they were
born, so the camera passes them at its own speed. A line lies along the flow, is as long as the flow covers in
`DustStreakS` (0.045 s) and shows at `DustAlpha` (0.5) opacity, in a colour from the prototype's blue-white at
`DustWhiteness` 0 to white at 1 (the default). `M_SpeedDust` draws it one pixel thin at any distance, inside a sprite
`DustLineWidthM` (0.15 m) wide, and draws after TSR: TSR has no motion for a translucent sprite, so it smears and dims
thin fast lines. It also keeps the middle of the screen clear around the ship: no line inside 35 percent of the way from
the centre to the screen's edge, all of it from 70 percent out. A line keeps the length it was born with, so one out
during a speed change keeps its old length until its life ends (under 0.6 s).
They start in a box from `DustNearM` (4 m) to `DustFarM` (55 m) ahead of the camera, as wide and high as the view at
60 percent of `DustFarM`. Because the flow is the ship's velocity, the lines lie along the slide in a drift, sideways
to the view. Their strength comes from the ship's speed alone, with no afterburner or drift flag: straight cruise at
the top speed (60 m/s) shows a third of their strength, the afterburner's 100 m/s all of it. The camera's own motion
never lights them: looking around a ship at rest, or the camera swinging in a turn, shows no line (#56). The velocity
is the body's physics velocity, which a reset or a warp does not spike. A ship that stops leaves the last lines lying
their old way while they fade.

The tuning values above are `USKKBShipTuning` properties, one each, so they tune in PIE by name, e.g.
`skkb.Tune DustMinSpeedMs 55` or `skkb.Tune TrailMinSpeedMs 35`; paste the printed line back into
`SKKBShipTuning.cpp` (see above). The assets are in `Content/FX/Speed/`: `NS_ShipTrail` and `NS_SpeedDust` use
stock Niagara modules only, and `M_ShipTrail` and `M_SpeedDust` hold the fades. The start box is placed by
`NS_SpeedDust`'s `ShapeLocation`: its `Offset Mode`, its local offset space (bound to `User.BoxCenter`) and its
rotation following the camera are load-bearing, so leave its module settings alone — resetting them silently
misplaces every line, and the recipe rebuilds them. A new Niagara user parameter an asset
uses needs its name in `SKKBSpeedFxParams` (`SKKBSpeedFxComponent.h`) and its name and type in the matching list
of `SKKB.Ship.SpeedFxComponent`'s spec — `TrailParams` for `NS_ShipTrail`, `DustParams` for `NS_SpeedDust`,
the shared parameters in both. The spec checks each system's listed names, and a name an asset lacks silently does
nothing.
