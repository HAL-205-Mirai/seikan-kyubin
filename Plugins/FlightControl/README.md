# Flight Control

## What it is

Ship flight control ported from the Jet4 prototype (commit `af98902`): the left stick turns the ship flat and
pitches it with the wings held level, the trigger thrusts, the afterburner raises the top speed, and the visible
model banks and pitches with the stick for show while the physics body does not, its extra pitch held inside
`MaxPitch`. The plugin depends only on the engine and Enhanced Input; it references no `/Game/` content, and
everything it ships lives under `/FlightControl/`.

Two modules:

- **FlightCore** — the flight laws and plain data, no actors: input shaping, the translation and rotation laws, the
  pilot's trigger/afterburner/free-look state, telemetry, contact, the visual tilt, and the tuning structs. Its
  automation tests run headless.
- **FlightShip** — `AFlightShipPawn`, the camera and input wiring, `UFlightPlayerSettings`, the gameplay hooks
  (events, reset/teleport, impulses, input blocks) and the project-configuration checks. It depends on Enhanced
  Input and Chaos (the async physics tick handle the forces are applied through).

The plugin's own content has a `Game/` folder (`/FlightControl/Game/BP_FlightTestGameMode`), so a plain
`grep "/Game/"` matches that path. The precise check that the plugin references none of the project's content is:

```
grep -rnE "['\"]/Game/" Plugins/FlightControl/Source Plugins/FlightControl/Scripts
```

## Set up a project

### 1. Enable the plugin

In the project's `.uproject`:

```json
"Plugins": [
    { "Name": "FlightControl", "Enabled": true }
]
```

Enhanced Input is enabled by the plugin's own descriptor. The Python Script plugin is only needed to run the smoke
script below.

### 2. Async physics

In `Config/DefaultEngine.ini`:

```ini
[/Script/Engine.PhysicsSettings]
bTickPhysicsAsync=True
AsyncFixedTimeStepSize=0.008333
```

The flight laws run on `AFlightShipPawn::AsyncPhysicsTickActor` and apply forces and torques through the body's async
physics handle. With async physics off, that tick never runs and the ship does not fly.

### 3. Enhanced Input

In `Config/DefaultInput.ini`:

```ini
[/Script/Engine.InputSettings]
DefaultPlayerInputClass=/Script/EnhancedInput.EnhancedPlayerInput
DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent

[/Script/EnhancedInput.EnhancedInputDeveloperSettings]
bEnableUserSettings=True
```

Without the first two the pawn is given a plain `UInputComponent` and reads no bound actions. `bEnableUserSettings`
lets Enhanced Input keep the player's rebound keys.

### What `LogFlightControl` reports when something is missing

`AFlightShipPawn::BeginPlay` checks the project settings and logs one `LogFlightControl` **Error** per problem,
once per process:

- `Project Settings > Engine > Physics > Tick Physics Async is off: the ship will not fly. Set
  [/Script/Engine.PhysicsSettings] bTickPhysicsAsync=True (and AsyncFixedTimeStepSize=0.008333) in
  Config/DefaultEngine.ini.`
- `The async physics step is not 1/120 s: the flight laws are tuned for it and the ship would fly unevenly. Set
  [/Script/Engine.PhysicsSettings] AsyncFixedTimeStepSize=0.008333 in Config/DefaultEngine.ini.`
- `Enhanced Input user settings are off: rebound flight keys will not be kept. Set
  [/Script/EnhancedInput.EnhancedInputDeveloperSettings] bEnableUserSettings=True in Config/DefaultInput.ini.`
- `Project Settings > Engine > Input > Default Classes > Default Input Component Class is not Enhanced Input: the
  ship ignores player input. Set [/Script/Engine.InputSettings]
  DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent in Config/DefaultInput.ini.`

A ship whose `InputActions` is not fully assigned logs a **Warning** when possessed:
`<pawn>: InputActions are not all assigned (see the ship Blueprint); the ship ignores player input.`

## Make a ship

Make a Blueprint subclass of `AFlightShipPawn` and set:

- **BodyMesh** — the body's static mesh; it carries the collision, the mass and the camera.
- **Tuning** — a `UFlightControlTuning` data asset (see *Tuning*); with none set the code defaults are flown.
- **InputActions** — the ten input actions and the `IMC_Flight` context (see *Input*).

The body is the simulated, collidable root and is hidden in game. `VisualRoot` is its child and carries the visible
model, which tilts with the stick while the body, collision and camera do not.

The Body's **scale** reaches `VisualRoot` and everything attached to it — the visible model, engine trails, muzzles.
The sample ship keeps its Body unscaled at `(1, 1, 1)` and sizes the hull in the mesh asset itself, so a model copied
from it comes out at its mesh size. Keep the Body unscaled (size the collision mesh asset instead), or give
`VisualRoot` a compensating relative scale.

### Showing the ship: two styles

- **`bVisualCopiesBody = true`** (the default): `VisualMesh` shows the body's mesh and materials, so one mesh does
  both jobs.
- **`bVisualCopiesBody = false`**: `VisualMesh` stays empty; hang your own static (or skeletal) meshes under
  **`VisualRoot`** and centre them on `VisualRoot`'s origin. The visual root sits at the body's origin, so a model
  whose centre is not there will swing when the model tilts.

### `MeshYawOffsetDeg`

In the tuning asset's **Body** group: the yaw, in degrees, from the control frame (+X forward) to the body mesh's
frame. Use `0` for a mesh whose nose points along +X, `90` for one whose nose points along +Y, and so on. The camera
looks along the control frame's nose (the mesh's nose), and `GetFlightForward` returns that nose in world space.

### `GroundClearance`

In the tuning asset's **Body** group: the distance, in metres, from the actor origin to the hull's bottom. Altitude
and the landing detector measure from the hull bottom. For a mesh centred on its origin, set it to the hull's
half-height — the sample hull is 1 m tall and uses `0.5`. The related contact values (`ContactAltitude`,
`LandedMaxSpeed`, `LandedMaxAngularSpeed`, `LandedHoldTime`, `MinImpactSpeed`) are in the same group.

## Tuning

`/FlightControl/Tuning/DA_FlightControlTuning_Default` is a `UFlightControlTuning` data asset with two structs:

- **Body** (`FFlightBodyParams`) — the mesh frame (`MeshYawOffsetDeg`), input shaping (stick/trigger deadzones and
  stick curve), the camera probe radius, contact (friction, restitution, contact window/altitude, landed and impact
  thresholds, `GroundClearance`) and the altitude trace range.
- **Control** (`FFlightControlParams`) — speed (`Acceleration`, `Deceleration`, `TopSpeed`,
  `AfterburnerMultiplier`, `AlignGain`, `ContactGripLossSeconds`), turn (`TurnRate`, `PitchRate`, `bInvertPitch`,
  `ControlInterpSpeed`, `MaxAngularAccel`, `AutoLevelGain`, `MaxPitch`, `PitchLimitGain`), the drift (the `Drift…`
  values: seconds per level, min, hold and max speed, slide angle, arc rates, switch seconds, boost seconds,
  acceleration and speed — listed in [Drift](#drift)), the model tilt (`MaxVisualRoll`, `MaxVisualPitch`,
  `VisualTiltSpeed`) and the camera (arm length, height, lag, FOV, afterburner FOV bonus, free look, the chase
  camera: `bChaseCamera`, the inertia (`CameraPositionDamping`, `CameraLookLagSpeed`, `CameraLookDamping`,
  `CameraLookMaxOffsetDeg`, `bCameraLookLeads`), `CameraSpeedTiltDeg`, `CameraTiltInterpSpeed`, the shake (`CameraShakeAmplitude`,
  `CameraBurnShakeAmplitude`), framing (`bCameraFramingCurve`, `ArmLengthCruise`, `FOVCruise`, `ArmLengthBurn`,
  `FOVBurn`, `ArmLengthGate`, `FOVGate`, `CameraFramingGateSpeedMs`, `CameraBaseTiltDeg`, `bCameraFollowInShipFrame`)
  and look-ahead (`CameraLookAheadSec`, `CameraLookAheadBuildRate`, `CameraLookAheadReleaseRate`,
  `bCameraLookAheadFromVelocity`, `bCameraLookAheadSlowerHeading`), the drift slide (`CameraDriftSlideLagSec`), and the camera roll: `CameraRollMax`, `CameraRollDeadzone`,
  `CameraRollInterpSpeed`).

`TurnRate` (flat turn) and `PitchRate` are fixed rates in degrees per second, independent of speed; only the pitch
limit slows the nose near `MaxPitch`. The model's extra pitch is held inside the same limit: body pitch plus model
pitch never passes `MaxPitch`, the model adding none at the limit and pulling back if the body is past it. The
values can be edited while flying in PIE, except `Friction` and `Restitution`: those two are read once at
`BeginPlay` into the body's physical material.

The asset is binary. Tune a copy locally and send the numbers back to the team rather than committing the asset:
editing `DA_FlightControlTuning_Default` itself makes the asset test fail, which pins it to the code defaults.
Before pulling, throw local changes away with:

```
git checkout -- Plugins/FlightControl/Content/Tuning/DA_FlightControlTuning_Default.uasset
```

## Input

`/FlightControl/Input/IMC_Flight` maps the actions as follows (actions with a name can be rebound through Enhanced
Input user settings):

| Action | Gamepad | Keyboard / mouse | Rebindable name |
| --- | --- | --- | --- |
| Turn | Left stick X | A / D | `Flight_TurnLeft_KBM`, `Flight_TurnRight_KBM` |
| Pitch | Left stick Y (stick forward = nose down) | W / S (W = nose down) | `Flight_PitchDown_KBM`, `Flight_PitchUp_KBM` |
| Throttle | Right trigger, or A held (full thrust) | Left Shift | `Flight_Thrust_Pad`, `Flight_ThrustButton_Pad`, `Flight_Thrust_KBM` |
| Afterburner | A with the right trigger pulled | Space (with Left Shift) | `Flight_Afterburner_Pad`, `Flight_Afterburner_KBM` |
| Handbrake | B | C | `Flight_Handbrake_Pad`, `Flight_Handbrake_KBM` |
| Auto level | Y (hold) | R (hold) | `Flight_AutoLevel_Pad`, `Flight_AutoLevel_KBM` |
| Free look | Right stick | Right mouse held + mouse | `Flight_FreeLook_KBM` |
| Look | Right stick (`IA_FlightLookStick`) | Mouse (`IA_FlightLook`) | fixed axes |

Hold Y or R to level off; the pitch also levels off by itself whenever the pitch stick is centred (W / S released),
so the button is only needed to level off while the stick is held away from centre.

The free look stops at `FreeLookYawLimit` (170) left and right and `FreeLookPitchLimit` (80) up and down from centre;
a limit of 180 is no limit, and that axis turns all the way round. With both at 180 the view orbits freely: each push
turns it about its own up and right, so the picture pans the way the input pushes, over the top and upside down too.
The frame follows the ship's pitch as the camera lags it, so the picture pans on a climb or dive as well; looking
sideways on a climb, the horizon tilts with the ship, as it does on the spring arm. Let go, the view comes back to centre the shorter way on a critically damped
spring at `FreeLookReturnSpeed`: from a held view or the mouse it starts softly, a stick's swing carries on a little
before it turns back (so a stick crossing its dead zone does not jerk), and it lands exactly on centre (in about
0.8 s at the default 8). A limit changed while flying keeps where the view looks.

The stick axes and the look axes are fixed; the layout follows the web prototype. The pad's A carries two names
(`Flight_ThrustButton_Pad` and `Flight_Afterburner_Pad`); rebind both together to move it.

`InputMappingPriority` on the pawn (default `0`) is the priority its context is added at. A game's own mapping
contexts go above it (higher priority) so they can take keys from the flight when needed.

### Player settings

`UFlightPlayerSettings` is a `ULocalPlayerSubsystem` (get it from the local player). It applies to the flight every
frame and keeps no save — the game's own settings screen owns persistence:

- `SetInvertPitch` / `IsPitchInverted` — flips the pitch (stick and keys together).
- `SetInvertFreeLook` / `IsFreeLookInverted` — flips the free-look pitch.
- `SetMouseSensitivityScale` (clamped to 0.1–10) / `GetMouseSensitivityScale` — scales the mouse free look, not the
  stick rate.
- `SetSteerExponentScale` (clamped to 0.1–10) / `GetSteerExponentScale` — multiplies the left stick's response
  exponent (pitch and turn); below 1 responds quicker, full deflection and the right stick do not change.
- `GetActiveDevice` — `KeyboardMouse` or `Gamepad`, the device the player used last (for a key overlay).

## Drift

The handbrake — **C** on the keyboard, **B** on the pad; both keys are rebindable as `Flight_Handbrake_KBM` /
`Flight_Handbrake_Pad` — is the drift button. Holding it has three stages:

- *Ready*: the button is held and no side is picked. The ship flies as in normal flight (thrust along the nose, the
  stick turns at `TurnRate`) with the drift's speed rule below. Nothing charges.
- *Drifting*: the button is held, the stick is at least 0.1 to one side (the shaped input) and the ship is faster than
  `DriftMinSpeed` (16 m/s). That side is the drift direction. `OnDriftChanged(true)` fires and the charge runs. The
  drift ends only when the button is released, cancelled (see below) or reset; a speed under `DriftMinSpeed` does not
  end it.
- *Boost*: the button is released at charge level 1 or more (see below).

While the button is held, the speed moves toward lerp(`DriftHoldSpeed`, `DriftMaxSpeed`, throttle): `DriftHoldSpeed`
(60 m/s) with no throttle, `DriftMaxSpeed` (80 m/s) at full throttle (the pad's A counts as full). Under the target
the ship speeds up at `Acceleration`, over it the ship brakes at `Deceleration`. The afterburner never lights while the
button is held, and it does not raise the drift's speed either.

While drifting, the nose and the path are flown together. The nose is held `DriftAngleDeg` (35 deg) off the path, to
the drift side, so the ship always slides: at 40 m/s that is 33 m/s forward and 23 m/s sideways. The path turns toward
the drift, at a rate the stick sets:

| Stick | Path turn rate |
| --- | --- |
| Fully toward the drift | `DriftArcRateTight` (60 deg/s) |
| Centred | `DriftArcRateNeutral` (35 deg/s) |
| Half way against the drift | `DriftArcRateWide` (15 deg/s) |

Between these points the rate is interpolated. A stick past half against the drift (A / D always) switches the drift
direction: the slide swings through 0 to the other side in `DriftSwitchSeconds` (0.7 s). The drift stays on, and the
charge keeps its level and keeps running. The angle is horizontal only: the stick's pitch works as in normal flight,
and the velocity follows the nose up and down.

The drift charges the release boost by time, with or without throttle: every `DriftSecondsPerLevel` (1 s) of drift
(drifting, with grip) adds one charge level, up to three levels. The charge pauses while the grip is lost. Slip angle
and speed do not change the rate. Releasing the handbrake with at least level 1 reached starts the release boost with
power level / 3 (1/3, 2/3 or 1), whether the throttle is held or not:
`DriftBoostAccel` (360 m/s²) toward `DriftBoostSpeed` (240 m/s) for `DriftBoostSeconds` (0.6 s),
and `OnDriftBoost` carries the level it was granted with (1-3). A release below level 1
grants nothing (speed is not a release condition), and neither does any release while gameplay keeps the handbrake blocked:
as long as a block holds `EFlightInputMask::Handbrake`, every release — the block's or the player's — cancels the
drift and drops its charge, so no boost can follow.

| Param | Value |
| --- | --- |
| `DriftSecondsPerLevel` | 1 s |
| `DriftMinSpeed` | 16 m/s |
| `DriftHoldSpeed` | 60 m/s |
| `DriftMaxSpeed` | 80 m/s |
| `DriftAngleDeg` | 35 deg |
| `DriftArcRateTight` | 60 deg/s |
| `DriftArcRateNeutral` | 35 deg/s |
| `DriftArcRateWide` | 15 deg/s |
| `DriftSwitchSeconds` | 0.7 s |
| `DriftBoostSeconds` | 0.6 s |
| `DriftBoostAccel` | 360 m/s² |
| `DriftBoostSpeed` | 240 m/s |
| `ContactGripLossSeconds` | 0.35 s |
| `CameraRollMax` | 15 deg |
| `CameraRollDeadzone` | 0.1 |
| `CameraRollInterpSpeed` | 3 /s |

Outside the drift mode the grip turns the velocity onto the nose at `AlignGain`. In it the nose and the path are flown
together, so the slide holds; `AlignGain` only forms the slide again after a knock. Grip keeps the speed in every turn: a full-stick thrust turn holds its speed while the
velocity swings onto the nose, and braking is the trigger's job, not the turn's. A backward velocity without
the handbrake is split instead (design 15.5): its backward part brakes to a stop and its sideways part turns onto
the nose keeping its speed — no thrust and no boost accelerate through a backward slip.

`SuspendGrip(Seconds)` (a knockback, a bounce, ice) asks the physics thread for Seconds of lost grip: for that long
the turns that pull the velocity onto the nose stop (`AlignGain` and the backward split's sideways turn), the
drift's path keeps its heading and its charge pauses, while the drift direction and a running boost keep working. When the wait ends,
the slide is formed again. The wait is shared with a
hull impact's own `ContactGripLossSeconds` (0.35 s); whichever asked for longer, lasts longer, and a `ResetTo` ends
the shared wait.

The camera banks with a flat turn now: its roll eases (`CameraRollInterpSpeed`, 3 /s) toward the world yaw rate's
share of `TurnRate` times `CameraRollMax` (15 deg at the full 60 deg/s turn, and a tight drift's 60 deg/s pins it there),
staying level inside `CameraRollDeadzone` (0.1). + is the right side down, like the model's `VisualRollDeg`.
With the free look turned, the picture banks the way the ship does: the roll is scaled by how far the view looks
along the ship's nose (`FlightLookMath::CameraRollShare`), so it is whole looking forward, none looking straight
across, up or down, and reversed looking back, upside down too.
`Telemetry.CameraRollDeg` is the readout (the unscaled roll). The plugin owns the camera component's relative rotation (it sets it every
tick: the roll, otherwise level); a ship that wants a camera pitch or yaw sets it on the spring arm (with the chase
camera on, the arm's own rotation is not used: the camera looks at the ship). `ResetTo` / `TeleportTo` level the camera
at once.

The drift state is on the telemetry too: `bHandbrake` (held, after input blocks), `bDrifting`, `DriftSlide`
(-1 to 1, + = the ship slides to the right, passing 0 during a switch), `DriftCharge`
(0-1, charge seconds / (3 × `DriftSecondsPerLevel`)), `SlipDeg` (the velocity's angle against the nose), `BoostRemaining` / `BoostPower` (the running release
boost) and `CameraRollDeg`. The events are `OnDriftChanged(bool bDrifting)` on every drift start and end and
`OnDriftBoost(int32 Level)` when the release boost fires. `ResetTo` closes a running drift as part of the reset:
an `OnDriftChanged(false)` before `OnReset`, and never a boost.

## Gameplay hooks

### Reading the flight

- `GetTelemetry()` — `FFlightTelemetry`: speed, horizontal and vertical speed, altitude, pitch, roll and heading, body
  rates, landed, throttle, afterburner, free look, max pitch rate, the model tilt and the active input device, the
  handbrake and the drift (held, drifting, the slide side, the charge, the slip, the boost left and its power) and the camera's roll.
- `HeadingDeg` — the nose's world yaw, deg: 0 = world +X, 90 = world +Y, turning right is positive, range [0, 360);
  a nearly vertical nose keeps the last heading.
- `GetFlightForward()` — the control frame's nose in world space (the mesh yawed by `MeshYawOffsetDeg`).
- `GetFlightVelocity()` — the body's linear velocity, cm/s, world.
- `GetUnblockedStick(float& OutTurn, float& OutPitch)` — the player's stick as the flight shapes it (dead zone, curve,
  pitch inversion), from the current `Tick` and before any `BlockInput` mask: + = turn right, + = nose up. It is set
  before `OnBeforeCommand` fires, so a handler reads this frame's stick, the first frame's included. False before the
  first tick, so gameplay can tell "not read yet" from a centred stick.

### Events

- `OnContact` — every hit on the body, as `FFlightContactEvent` (impact speed, point, normal, normal impulse, other
  actor and component). It fires on every physics hit, including every frame while the ship rests against something,
  so gameplay should not treat each event as a new impact. The game decides what counts as damage; the flight only
  reports.
- `OnReset` — after `ResetTo`.
- `OnAfterburnerChanged(bool bLit)` — the afterburner lit or went out.
- `OnDriftChanged(bool bDrifting)` — the drift started or ended.
- `OnDriftBoost(int32 Level)` — the handbrake's release boost fired, `Level` (1-3) the charge level it was granted with.

### The frame, and acting on this frame's stick

`AFlightShipPawn::Tick` runs, in this order:

1. the raw input is read, and the stick is shaped and cached (`GetUnblockedStick`);
2. `OnBeforeCommand(float DeltaSeconds)`;
3. the input blocks are applied and the pilot updates; the steer bias is added to the shaped stick;
4. the speed override and the carried velocities are read into the command, which is handed to the physics thread
   (physics steps asynchronously at its own fixed rate and flies the last command it was given);
5. the camera, the telemetry and the afterburner, drift and reset events.

`OnBeforeCommand` is a native multicast delegate (no Blueprint binding). A handler that sets or clears an input block,
a steer bias, a carried velocity or the speed override there has it fly in this same frame's command, and it reads
this frame's stick with `GetUnblockedStick`. That is the one point where gameplay can act on the current frame's
stick and flight state with no frame of lag and without depending on the tick order of its own component (a
component that sets the levers from its own tick sees the stick of the ship's *previous* Tick, unless it is ordered
after the controller and the ship's input read). The broadcast is a scope like the Tick's own event block, so a
handler may call `ResetTo` or `TeleportTo`: its notifications (the afterburner going out, `OnReset`) are sent when
the hook returns, and the Tick then ends instead of writing this frame's command over the relocation (a reset leaves
the cleared command it made; the next Tick flies on). Handlers after the one that relocated the ship see the
relocated ship.

### Moving and resetting

```cpp
Ship->ResetTo(SpawnTransform);                 // at rest: no velocity, thrust and afterburner off, view centred, model level
Ship->TeleportTo(CheckpointTransform);        // keep the world velocity (warps, level streaming)
Ship->AddVelocityImpulse(FVector(0, 10, 0));   // change the velocity by 10 m/s along +Y, whatever the mass
```

`ResetTo` broadcasts `OnReset`; the other two do not. It also clears the state that would otherwise outlive a
respawn: the last hit's contact window, `Telemetry.bHasImpact` / `LastImpactMs`, the landing detector, the
afterburner (an `OnAfterburnerChanged(false)` fires before `OnReset` when it was lit) and the drift (its readouts go
to 0, and an `OnDriftChanged(false)` fires before `OnReset` when a drift was running, never a boost). Called from inside an
`OnContact`, `OnAfterburnerChanged`, `OnDriftChanged` or `OnDriftBoost` handler, `ResetTo` moves the ship at once, but its
`OnAfterburnerChanged(false)`, `OnDriftChanged(false)` and `OnReset` arrive after the current broadcast has reached every
listener, in that order: no listener sees the reset's events before the one it was being told. `TeleportTo(FTransform)` is the
plugin's own hook, not the engine's `AActor::TeleportTo(FVector, FRotator)` or the Blueprint **Teleport** node: it
keeps the world velocity and snaps the camera to the new pose. The drift keeps running across the warp — its
charge with it, so a later release there still boosts; only the camera roll levels. Neither hook reports a contact
for the move itself: an impact is measured from the velocity the ship has after the jump, never from the trajectory into it.

### Blocking input

Blocks silence inputs for a named reason until that reason is lifted; they apply to player input and to the debug
override alike. Blocking the same reason again replaces its mask.

The pitch has two bits, and they do different things:

- `Pitch` zeroes the stick only. A centred pitch still levels off, so a blocked pitch leaves the ship actively
  flying itself level.
- `AutoLevel` stops the level-off itself: neither the auto-level button nor a centred stick moves the pitch, so the
  nose holds the attitude it has.
- To hold the attitude while the player's stick is silenced, block both: `Pitch | AutoLevel`.

```cpp
const int32 DialogueMask = static_cast<int32>(EFlightInputMask::Throttle) | static_cast<int32>(EFlightInputMask::Afterburner);
Ship->BlockInput(TEXT("Dialogue"), DialogueMask);
Ship->UnblockInput(TEXT("Dialogue"));
```

In Blueprint, call **Block Input** with reason `Dialogue` and the Throttle/Afterburner bits set in the mask, then
**Unblock Input** with the same reason. `GetBlockedInput()` returns the union of every reason's mask.

Unblocking a reason that is not blocked changes nothing and logs
`UnblockInput: no input block for reason '<Reason>'` under `LogFlightControl` at Log verbosity, once per reason per
process (the editor counts as one process, so a later PIE session stays silent; a later unblock of the same reason is
silent too, so a call every frame does not flood the log); an unblock that lifts a block logs nothing. A line like
this usually means a typo in the reason.

### Carried velocities and the speed override

A carried velocity is a velocity the flight law never flies: grip, the speed caps, the thrust and the handbrake leave it
alone. The law flies the **own** velocity instead, the body's velocity minus every carried velocity, and the carried
ones are added back after the step. A ship can hold several at once, one per reason, and they add up:

```cpp
Ship->SetCarryVelocity(TEXT("Wind"), FVector(0, 20, 0), 5.f);  // m/s, world; at most 5 m/s^2 toward it
FVector TargetMs = FVector::ZeroVector;
float RateMs2 = 0.f;
if (Ship->GetCarryTarget(TEXT("Wind"), TargetMs, RateMs2)) {}   // the commanded target and rate
FVector CarryMs = Ship->GetCarryVelocity(TEXT("Wind"));       // the last published value, m/s, world
Ship->ClearCarryVelocity(TEXT("Wind"));
```

Each physics step moves a reason's carried velocity toward its target at up to `RateMs2`. Setting a reason that is
already set changes only its target and rate. Clearing one drops it, and its velocity stays with the ship as its own:
there is no jolt. Setting a reason that is not set gives it a new serial, so a clear followed by a set before the next
physics step starts the new carried velocity from zero, with the old one absorbed into the own velocity.

`GetCarryVelocity` returns what physics last published for the reason, and zero while the reason is not set or physics
has not published its current serial yet. `GetTotalCarryVelocity` adds up the set reasons' published values. Gameplay
that combines several carries reads them together with `GetCarrySnapshot` (a map by reason and the total, copied from
one snapshot), so a value read against another is never half a physics step apart.

`ResetTo` clears every carried velocity and starts a new carry generation: the getters read zero at once, and the
physics thread drops its states on its next step. `TeleportTo` keeps the carried velocities, like it keeps the world
velocity.

The speed override holds the speed the flight law flies, e.g. to bring a ship back down after a hit:

```cpp
Ship->SetSpeedOverride(TEXT("Recovery"), 60.f, 446.f);  // m/s and m/s^2
float SpeedMs = 0.f;
float OverrideRateMs2 = 0.f;
if (Ship->GetSpeedOverride(SpeedMs, OverrideRateMs2)) {}  // the reason set last
Ship->ClearSpeedOverride(TEXT("Recovery"));
```

It follows the FOV override's rules: several reasons can be set at once, the reason set last applies, and setting a
reason again makes it last. While one is set, the command flies the translation law's speed hold: the speed moves
toward the override's speed at its rate, keeping the velocity's direction, and a live drift boost does not scale it.
`ResetTo` and `TeleportTo` keep the speed overrides.

Setting a carry or a speed override with a non-finite value is ignored with a Warning under `LogFlightControl`.
Clearing a carry or a speed override that is not set changes nothing and logs once per reason per process, as
`ClearFOVOverride` does.

### Steer bias

A steer bias adds a fixed share of the stick to the shaped stick, e.g. to help straighten the nose or to hold an
attitude; it follows the speed override's rules:

```cpp
Ship->SetSteerBias(TEXT("Recovery"), 0.4f, 0.f);  // Turn and Pitch, each clamped to [-1, 1]
float Turn = 0.f;
float Pitch = 0.f;
if (Ship->GetSteerBias(Turn, Pitch)) {}            // the reason set last
Ship->ClearSteerBias(TEXT("Recovery"));
```

Each frame the active bias is added after the input shaping, so it follows the shaped stick rather than replacing it,
and the sum is clamped to [-1, 1] in each axis. A non-zero pitch bias turns the level-off off; otherwise a centred pitch
would level the nose and cancel the bias. Input blocks silence the player's input only, never the bias. Several reasons
can be set at once: the reason set last applies, and setting a reason again makes it last. `ResetTo` and `TeleportTo`
keep the biases.

Setting a bias with a non-finite turn or pitch is ignored with a Warning under `LogFlightControl`. Clearing a reason
that is not set changes nothing and logs once per reason per process, as `ClearFOVOverride` does.

### Camera

The ship's `SpringArm` is a `UFlightChaseArmComponent`. By default it is the engine's spring arm: `ArmLength` back
and `CameraHeight` up, its origin lagging at `CameraLagSpeed` and its rotation at `CameraRotationLagSpeed`, the view
along the arm. With `bChaseCamera` it flies the prototype's chase camera instead (`FFlightChaseCamera`):

- The camera's own position follows a boom point `ArmLength` behind and `CameraHeight` above the ship, in the ship's
  level frame (the nose's yaw and pitch, no roll).
- The free look comes last: it turns that whole camera about the ship, the way it turns the spring arm, in the frame
  of the lagged boom the view sees: the view's own heading, and its pitch less the camera's look down at the ship
  (level flying level, pitched with the ship on a climb or dive). From centre a left-right push turns about that
  frame's up and an up-down push about its level right; in the free orbit each push then turns about the view's own
  up and right in that frame. It acts at once, so a fast swing keeps the camera at its distance and the ship in the middle, and the lag and the look below
  only ever follow the ship's own motion; a pitched free look keeps the horizon level while the view trails a turn.
  In the free orbit the camera goes over the top and the view turns upside down with it, never flipping.
- The position lags by 1 - e^(-`CameraLagSpeed` × Dt) per step (0 = no lag), so the camera falls further behind at
  speed: with the defaults at 60 fps, about 14.2 m at rest, 19.7 m at 60 m/s and 23.3 m at 100 m/s (a little less at a
  lower frame rate, a little more at a higher one).
- `CameraPositionDamping` above 0 gives the position inertia: it has its own velocity on a spring and a damper, so it
  starts and stops softly and overshoots a little, the more the lower the value (0.6 overshoots about 16 percent of
  the distance when the ship stops dead). It still settles speed / `CameraLagSpeed` behind, now at any frame rate. 0,
  the default, is the plain lag above.
- With `bCameraFollowInShipFrame`, the spring follows the boom offset relative to the ship: translation no longer
  adds trailing distance, while turns and changes in boom length remain smoothed. It defaults off.
- With `bCameraFramingCurve`, physical speed interpolates boom and horizontal FOV between rest (`ArmLength`,
  `BaseFOV`), `TopSpeed` (`ArmLengthCruise`, `FOVCruise`), afterburner top speed (`ArmLengthBurn`, `FOVBurn`),
  and `CameraFramingGateSpeedMs` (`ArmLengthGate`, `FOVGate`). Beyond the final key it holds; coincident keys
  preserve the value reached from below. Height scales with boom length. The curve defaults off and replaces the
  chase camera's afterburner FOV bonus when enabled; overrides still take priority.
- By default the camera always looks at the ship with the horizon level, so the ship stays centred in turns and drifts;
  the camera roll still banks it in turns, as with the spring arm. The view tilts up by `CameraSpeedTiltDeg` (2°) at
  the afterburner's top speed, easing at `CameraTiltInterpSpeed`. `CameraBaseTiltDeg` adds an upward tilt even at rest;
  their sum is capped at 30°.
- `CameraLookLagSpeed` and `CameraLookMaxOffsetDeg` above 0 let the view trail the ship: while the view turns the ship
  leads the centre by the turn rate / `CameraLookLagSpeed`, never further than `CameraLookMaxOffsetDeg`, and it returns
  to the centre once the turn ends, so a steady flight or a steady slide stays centred. `CameraLookDamping` is its
  damping ratio, as for the position; 0 is a plain lag with no overshoot. With `bCameraLookLeads` the view runs as far
  ahead of the turn instead, so the ship swings to the outside, as if its inertia carried it on. A wide view shows
  little of either: at a 128° FOV, 8° is 7 percent of the way from the centre to the screen's edge.
- `CameraLookAheadSec` above 0 instead rotates the view directly ahead of the ship by the smoothed heading turn rate
  times those seconds, capped by `CameraLookMaxOffsetDeg` and scaled by the inertia-block ease, without the look
  spring. Heading uses velocity at or above 2 m/s when `bCameraLookAheadFromVelocity` is enabled, otherwise the nose.
  `bCameraLookAheadSlowerHeading` instead takes the slower of the nose's and the velocity's turn rates each step (the
  nose alone under 2 m/s, none when they turn opposite ways): a drift's slide building turns only the nose and ending
  turns only the velocity, so with either heading alone the view swings out on the drift's entry or its release.
  In a drift the owner passes the drift's full-slide arc rate in `DriftArcRateDegS` (deg/s, positive to the right);
  the lead then neither drops below the smaller of itself and that arc (so a drift started mid-turn keeps its
  look-ahead while the slide forms) nor rises above the larger. The arc rate bounds the look-ahead only; the drift
  slide is gated on `DriftSide` instead.
  `CameraLookAheadBuildRate` and `CameraLookAheadReleaseRate` smooth how fast the turn rate builds and decays (0 is
  immediate), so the ship shifts smoothly to the outside of a turn and returns straight to centre without bouncing when
  the turn ends. `CameraLookLagSpeed` must still be above 0 (and sets how fast blocking inertia eases the offset to
  centre); `CameraLookDamping` and `bCameraLookLeads` are ignored while look-ahead is enabled. Defaults off. Switching
  it on or off mid-turn moves the view in one step; in straight flight the switch is seamless.
- `CameraDriftSlideLagSec` above 0 shows a drift's slide: while the drift is healthy (its side in `DriftSide` is not
  0: in the drift mode, grip held and slide not broken) and inertia is not blocked, the camera moves along the nose's
  level right by the ship's sideways speed times those seconds, toward the turn's inside, easing in and out at
  `CameraLagSpeed`. The speed is capped at the drift's top speed, the larger of `DriftHoldSpeed` and `DriftMaxSpeed`
  (the drift's own speed lies between them), so a boosted drift or one entered from a faster glide slides no further
  than a drift at that speed. Grip loss and a broken slide stop it on purpose, so a contact's bounce does not show as a
  slide.
  The view keeps its aim, so the ship slides out of the turn across a steady background, as the spring arm's world lag
  shows it, while a plain turn looks the same as without it. It moves only `CameraLocationCm` (the lagged `LocationCm`
  plus the slide along the nose's level right, turned about the ship by the free look), never `LocationCm` or the view.
  Defaults off.
- The camera shakes continuously along the view's right and up: slow sines at `CameraShakeAmplitude` × the speed's
  share of the afterburner's top speed, and fast ones at `CameraBurnShakeAmplitude` × how far the speed is from
  `TopSpeed` to there. Both are 0 by default, so the plugin's own ships do not shake. The offset moves only what the
  camera shows, never `LocationCm`, so the lag stays smooth and the camera stays aimed at the ship.
- Without the curve, the FOV widens with speed: `BaseFOV` plus `AfterburnerFOVBonus` × the speed's
  share of the afterburner's top speed. An override still wins.
- It reads the tuning (`ArmLength`, `CameraHeight`, `CameraLagSpeed`), not the spring arm's own properties:
  `TargetOffset`, `TargetArmLength`, `SocketOffset`, `CameraLagMaxDistance`, the lag substepping, the collision probe
  and `CameraRotationLagSpeed` do nothing while it is on. `ResetTo` and `TeleportTo` snap it to the new pose (at speed, that
  snaps it to the current framing target), and turning it off snaps the spring arm onto the ship.

The plugin's ships keep the spring arm; the game ship turns the chase camera on.

The flight owns the camera's field of view; gameplay can override it by reason, like it blocks input:

```cpp
Ship->SetFOVOverride(TEXT("Aim"), 107.51f);  // ease the view to 107.51 deg while aiming
float FOV = 0.f;
if (Ship->GetFOVOverride(FOV))               // true while an override is active; FOV gets its value
{
	// FOV is the override's value, before the 10-170 clamp the view applies
}
Ship->ClearFOVOverride(TEXT("Aim"));         // back to the flight's own FOV
```

The value is a horizontal field of view in degrees, the unit of `UCameraComponent::FieldOfView`. The view eases
toward it at `FOVInterpSpeed` and clamps it to 10–170; `GetFOVOverride` returns the value before that clamp, so an
override of 200 reports 200 while the view shows 170. The sample's 107.51 is an example (75° vertical at 16:9);
the game aims at 88° horizontal. Several reasons can be set at once: the one set last is the active one (setting a
reason again moves it to the end), and once every reason is cleared the view follows the flight's own FOV again (the speed curve when enabled,
otherwise `BaseFOV` plus the afterburner bonus). `ResetTo`
and `TeleportTo` keep the overrides, like they keep input blocks.

Clearing a reason that is not set changes nothing and logs
`ClearFOVOverride: no FOV override for reason '<Reason>'` under `LogFlightControl` at Log verbosity, once per reason per
process (the editor counts as one process, so a later PIE session stays silent; a later clear of the same reason is
silent too, so a call every frame does not flood the log); clearing an active override logs nothing. A line like this
usually means a typo in the reason.

Gameplay can also take the chase camera's inertia away by reason, e.g. while aiming, where the view's centre is the
crosshair and should not swing past the aim:

```cpp
Ship->BlockCameraInertia(TEXT("Aim"));    // no inertia until every reason is lifted
Ship->IsCameraInertiaBlocked();           // true while any reason blocks it
Ship->UnblockCameraInertia(TEXT("Aim"));  // the inertia comes back
```

While blocked, the position follows with the plain lag whatever `CameraPositionDamping`, and the view's offset from
the ship eases back to the centre: its limit shrinks from `CameraLookMaxOffsetDeg` (with look-ahead, the offset
itself shrinks) by e^(-`CameraLookLagSpeed` × t), about 0.25 s to 5 percent at 12, rather than jumping there, and
grows back the same way once the block ends. Blocking a reason twice still takes one unblock; `ResetTo` and `TeleportTo` keep the blocks. Unblocking a reason that is not
set logs `UnblockCameraInertia: no camera inertia block for reason '<Reason>'` once per reason per process, as for
`ClearFOVOverride`. The spring arm has no inertia of its own, so a block changes nothing without `bChaseCamera`.

Gameplay can hold speed framing by reason while aiming:

```cpp
Ship->HoldCameraFraming(TEXT("Aim"));
Ship->IsCameraFramingHeld();
Ship->ReleaseCameraFraming(TEXT("Aim"));
```

With the curve enabled, the hold freezes the framing speed used for both distance and FOV, and captures the actual
camera offset. The hold follows in the ship's frame in every mode, even while speed changes. Its direction eases back
to the boom line at `CameraLagSpeed` while keeping the captured length. In world-follow mode the camera rises to the
boom's angle while held. Releasing the last reason
returns to the configured follow mode and speed curve. Multiple reasons compose, repeated holds are idempotent, and
reset and teleport keep the reasons. This requires `UFlightChaseArmComponent` and the framing curve. Releasing a reason
that is not held logs `ReleaseCameraFraming: no camera framing hold for reason '<Reason>'` once per reason per process.

Camera shake needs no hook here: the engine's `PlayerCameraManager` adds it on top of the spring-arm view, so
gameplay calls `ClientStartCameraShake` on the player controller directly.

### Next

PR 2 adds physics primitives, a camera modifier stack, a parameter multiplier stack and a debug panel.

## Tests and smoke

The runners are Windows batch files; each one just starts its script under `Scripts/Windows/` with Windows
PowerShell 5.1. There is no bash version.

| Purpose | Command |
| --- | --- |
| Build the editor target | `Plugins\FlightControl\Scripts\build_editor.bat` |
| Run the automation tests | `Plugins\FlightControl\Scripts\run_tests.bat [filter]` |
| Run one editor Python script | `Plugins\FlightControl\Scripts\run_editor_script.bat <script.py> <result json, relative to Saved\> [timeout]` |

The runners look for the engine root (the folder that contains `Engine\`) in this order:

1. The `ueRoot` in `Plugins/FlightControl/Scripts/testing.config.json`, when that file exists and `ueRoot` is not
   empty.
2. The `UE_ROOT` environment variable.
3. The Epic Games Launcher install registered for the engine version in the `.uproject`.
4. `%ProgramFiles%\Epic Games\UE_<version>`.

To use an engine outside the Epic Games Launcher, copy `testing.config.json.example` to `testing.config.json` in the
same folder and set `ueRoot`, escaping the backslashes (`"D:\\Program Files\\Epic Games\\UE_5.7"`); it must be an
absolute path, since a relative value resolves against the folder the `.bat` was started from. The file is personal
and is not tracked by git. `UE_BUILD`, `UE_CMD` and `UE_EDITOR` still override the three executables.

Close this project's editor before building: Live Coding holds a lock on the module DLL. The test runner prints one
line per spec and ends with `RESULT succeeded=N failed=0 notRun=0`.

Every timeout counts as a failure: the runner kills the editor it started and prints
`TIMEOUT: the editor did not exit in time`, even when the script already wrote an `OK` result. After the editor exits,
`run_editor_script` also puts the player's saves back if a backup is still pending (a timeout kill, a crash, or a
failed restore), prints `SAVES RESTORED BY THE RUNNER` and fails the run.

`run_editor_script`'s default timeout is 900 s; pass 1800 the first time, when shaders compile. `run_tests` waits
3600 s by default (`TEST_TIMEOUT` overrides it).
The local MCP plugin used during development (`Plugins/UnrealMcp/`) is not in the repository.

### Writing an editor script

`run_editor_script` starts a fresh editor with `-ExecutePythonScript -unattended -UseFixedTimeStep -FPS=120`, so no
dialog or crash-report prompt can wait for a click and the frame step is a fixed 1/120 s, close to the async
physics step of 0.008333 s (just under 1/120 s), so game time keeps in step with the physics. A slow machine only
stretches wall time; with no frame-rate cap a fast machine can run game time faster than real time, so nothing
should be paced by the wall clock and a run watched on screen looks sped up. That editor quits as soon as the
script's top level returns. A script that defers work (opening a level, PIE, asset creation) must therefore call

```python
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
```

before it returns, write its JSON result (the runner exports the output path as `FLIGHT_RESULT`), and, when
`FLIGHT_QUIT_WHEN_DONE == "1"`, quit the editor itself with `unreal.SystemLibrary.quit_editor()` — in a `finally`,
so a failure reports instead of waiting for the timeout. The runner prints `OK` only when the result's `ok` is
true.

### The PIE smoke

```
Plugins\FlightControl\Scripts\run_editor_script.bat Plugins\FlightControl\Scripts\Editor\Smoke\pie_flight_smoke.py FlightTests\pie_flight_smoke.json 1800
```

It opens `/FlightControl/Maps/L_FlightTest` itself, flies the sample ship through twenty-five timed phases (hover,
turn in place, pitch in place, full thrust, the straight handbrake brake, the drift, the release boost, the
drift settles, the handbrake blocked mid-drift, afterburner, thrust turn, slowing turn, stop, blocked throttle,
impulse, unblocked thrust, the drift into the reset) and checks the measured telemetry and events. The map has no
floor, so the altitude trace has nothing to find and one check only asks that the ship touch nothing — one of the five planet
spheres included. The world delta is recorded on every tick; the `frame_time_kept_physics_in_step` guard requires
both its minimum and maximum to be exactly 1/120 s (within 1e-6), so it fails when the runner's fixed step is
missing or different (a smoke started from an interactive editor, or the flags dropped), and the phase checks fail
alongside it rather than instead of it. The result is `Saved/FlightTests/pie_flight_smoke.json`; all twenty-five
checks must be true.
Before PIE it moves `Saved/SaveGames/EnhancedInputUserSettings.sav` aside and puts it back afterwards, so a run
never touches the player's saved keys.

### Sample content

The sample uses engine content only:

- `SM_FlightSampleHull` — an elongated octahedron: 375 cm long, 250 cm wide, 100 cm high, flat shaded, with the
  longer nose half on +X; one material slot (`BasicShapeMaterial`) and one convex collision element. The design
  vertices are shifted so the volume centroid sits on the pivot, and `BP_FlightSampleShip` uses it unscaled.
- `L_FlightTest` — the engine's Basic template (`/Engine/Maps/Templates/Template_Default`), so it has the template's
  sky and lighting (directional light, sky light, sky atmosphere, volumetric cloud, height fog and sky sphere)
  unchanged. The template's floor is deleted, its PlayerStart is moved 30 m up facing +X, and five white planet
  spheres (`/Engine/BasicShapes/Sphere`, `BasicShapeMaterial`) sit at 150 m to 900 m radii as references.
- `BP_FlightTestGameMode` — the test map's game mode, with the sample ship as its default pawn and the test map's
  debug tools: `AFlightDebugHUD` draws the flight telemetry (speed in km/h, position, rotation, velocity, rates, a
  ten-cell throttle bar, model tilt, free look, ground and device) in the top-left corner, and
  `AFlightTestPlayerController` toggles it with **Tab** or the pad's **View** button and resets the ship to its
  spawn with **Backspace** or the pad's **Menu** button. The throttle line is orange while the afterburner is lit
  and green otherwise; the impact line is red, yellow or green by severity and silver with no impact; the other
  lines are white. Both classes are only for the test map; a game brings its own HUD and player controller.

The sample assets (input, tuning, hull and ship, game mode and test map) are edited directly in the editor. Share
tuning changes as numbers rather than committing the changed assets.

The plugin's `Content/` is stored in Git LFS; after cloning the repository, run `git lfs pull` before opening the
sample.
