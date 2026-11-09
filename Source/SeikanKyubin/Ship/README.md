# Seikan ship

`ASeikanShipPawn` is the game's ship: the FlightControl plugin's ship with the game's transport model, the attach
points gameplay reads and the distance to the solar system's centre. The plugin owns the flight, the camera and the
flight input; this page covers what gameplay adds on top. For the flight itself, see
[the plugin README](../../../Plugins/FlightControl/README.md).

## Getting the ship

Use `ASeikanShipPawn::GetPlayerShip(WorldContextObject)`. It returns player 0's ship, or `nullptr` when there is no
world, no player controller or no Seikan ship as the pawn, so always check it. Do not `Cast` the pawn yourself: this
is the one place to change if the ship is replaced.

```cpp
if (ASeikanShipPawn* Ship = ASeikanShipPawn::GetPlayerShip(this))
{
	const FFlightTelemetry Telemetry = Ship->GetTelemetry();
	const float DistanceToCentreM = Ship->GetDistanceToSystemCentreM();
	// ...
}
```

The ship also carries the score and combo system: `GetScoreComponent()` returns its `USeikanScoreComponent`. See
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
- `GetDistanceToSystemCentreM()` — the distance from the ship to the solar system's centre in metres: the first
  `ASolarSystemActor`, or the world origin in a level without one. Intended for the HUD's RAD readout (#7; whether
  #7's "height" means this is still open).
- The handbrake and the drift: `bHandbrake` is the handbrake held, `bDrifting` says the ship is drifting (its speed
  and slip are past the drift thresholds) and `DriftCharge` is the boost charge a released handbrake grants (0–1; a
  boost needs a charge above 0 and at least `DriftBoostMinCharge`, 0.15, with the throttle held); `SlipDeg` is the
  angle between the
  velocity and the nose; `BoostRemaining` (s) and `BoostPower` (0–1) describe the running release boost;
  `CameraRollDeg` is the camera's roll, + = the camera's right side down, the way `VisualRollDeg` is the model's.

The plugin README's "Reading the flight" section lists the rest of the telemetry.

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
  `Pitch | AutoLevel` to hold the attitude. Take the reason from `Ship/SeikanShipReasons.h`, and add a constant
  there for a new one (e.g. `Dialogue`): C++ callers then get a compile-time check against a typo. Blueprint calls
  type the name by hand, so copy the constant's text exactly. Unblocking a reason that is not blocked logs
  `UnblockInput: no input block for reason '<Reason>'` under `LogFlightControl`, once per reason per process (the
  editor counts as one process, so a later PIE session stays silent), which is how a typo shows up there; an
  unblock that lifts a block is silent.

In Blueprint these are the events and the **Block Input** / **Unblock Input** / **Suspend Grip** nodes. The plugin
README's "Gameplay hooks" section has the details.

## Tuning the ship

The ship's numbers are one data asset: `/Game/Ship/DA_SeikanShipTuning`, a `USeikanShipTuning`. `BP_SeikanShip`'s
`Tuning` points at it, and every ship spawned from the Blueprint flies it. A tuning pass edits the asset, not C++.

**The asset and the C++ defaults.** `USeikanShipTuning`'s class defaults are the game's numbers: the constructor in
`SeikanShipTuning.cpp` assigns the game's own values (the prototype's speed, view, drift and camera numbers, and the
sizes `ModelRadiusM`, `ModelYawDeg` and `CollisionRadiusM`); every other `Control.*` and `Body.*` field follows the
plugin structs' member initialisers. `seikan.Tune` prints a field as `Path = value`, e.g. `Control.TopSpeed = 60`.
These class defaults are what an asset's unedited fields follow, and UE saves only the fields of an asset that
differ from them, so:

- a freshly created asset stores nothing and flies exactly the C++ numbers;
- a field a designer changes is stored in the asset, and the asset keeps that value;
- putting a field back to its default makes it follow C++ again.

Changing a C++ default therefore changes every asset that leaves that field unedited. The test
`SeikanKyubin.Ship.TuningDefaults` in `Tests/SeikanShipTuningDefaults.spec.cpp` pins every class default in one
table; a changed default fails it with the field's path and the old and new values, and a new tunable field fails
it until it has a row. When either change is intended, update that table in the same commit — never to silence a
failure you did not mean.

**The details panel.** The asset's details panel groups the fields, in this order:

- **Size** — `ModelRadiusM`, `ModelYawDeg`, `CollisionRadiusM`.
- **Flight and Camera** — the plugin's `Control.*` values, in the subgroups Speed, Turning, Drift, Visual Tilt and
  Camera.
- **Effects** — the speed effects, in Trail (the wing tip trails, `Trail*`) and Speed Lines (`Dust*`).
- **Body** — the plugin's `Body.*` values, in the subgroups Frame, Input, Camera Probe and Contact.

A field the layout has not learned yet still shows: on the ship, in its group's **Other** subgroup; on the score,
in one final **Other** group. `Body.GroundClearance` is read-only and always equals `CollisionRadiusM`: tune the
collision radius instead. The score asset (`/Game/Score/DA_ScoreTuning`) is laid out in Combo, Speed Income, Near
Miss, Sharp Turn, Drift, Delivery, Energy and Other, and [the score README](../Score/README.md) has its numbers.

In a game world, a ship with an empty `Tuning` (a pure C++ ship) flies the `USeikanShipTuning` class defaults and
warns once in PIE. A plain `UFlightControlTuning` asset, the plugin's own class, is flown for `Body` and `Control`
while the size (and, later, the effects) stay the class defaults; the ship warns once about that too.

The drift values are the prototype's (decision 2 of #3): `DriftMinSpeed` 8, `DriftMaxSpeed` 40, `DriftBoostAccel`
180 and `DriftBoostSpeed` 120. With the ship's 60 m/s top speed the plugin's ×2 defaults would be wrong: the drift
speed cap would sit above it, so entering a drift would speed the ship up. They are ordinary `Control.*` values,
so a PIE edit reaches them like any other, e.g. `seikan.Tune DriftMaxSpeed 45`.

The camera is the plugin's chase camera at the prototype's distances: `bChaseCamera` on, `ArmLength` 14 m behind and
`CameraHeight` 2.5 m above (the team's choice of 2026-11-03, replacing decision 9's spring arm at 5.5 m / 1 m). The
camera lags further behind at speed: about 20.2 m at 60 m/s and 24.1 m at 100 m/s. It has inertia, which the prototype's
does not: `CameraPositionDamping` 0.6 on the position, and a view that runs ahead of turns (`bCameraLookLeads`) at
`CameraLookLagSpeed` 12 with `CameraLookDamping` 0.6, at most `CameraLookMaxOffsetDeg` 8°. Flown, the ship swings to the
outside of a hard turn by about 4 percent of the way to the screen's edge, 6 to 7 in a drift, and it is back on the
centre once the turn ends. `seikan.Tune bCameraLookLeads false` gives the other way, the ship leading into the turn. The
plugin README's Camera section has the details. Try other distances in PIE with `seikan.Tune ArmLength 20`, or the spring arm with `seikan.Tune bChaseCamera false`.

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

**`seikan.Tune`.** In a development build, with the game running (PIE, or a packaged Development build; the command
refuses a world that is not a game world), the console command lists and sets the same values:

1. Open the console (`` ` ``) and type `seikan.Tune`: it lists the first Seikan ship's values. On a plain plugin
   tuning the listing also shows the size rows, which the command cannot set (explained below).
   Its header names the ship and the tuning it flies, e.g.
   `seikan.Tune: <Ship>: flies /Game/Ship/DA_SeikanShipTuning.DA_SeikanShipTuning`; each row is one `Path = value`
   line, e.g. `Control.TopSpeed = 60`, `Control.AfterburnerMultiplier = 1.666667` or
   `Control.bChaseCamera = true`. A ship with no tuning asset says `flies the USeikanShipTuning class defaults`,
   and a plain plugin tuning adds `seikan.Tune: size values from the USeikanShipTuning class defaults` and lists
   its own `Body.GroundClearance` (it authors it).
2. `seikan.Tune TopSpeed 70` writes the value into every distinct tuning asset the Seikan ships fly, once per
   asset, and prints one line per asset:
   `/Game/Ship/DA_SeikanShipTuning.DA_SeikanShipTuning: Control.TopSpeed = 70 (1 ship; marked unsaved, save the asset to keep it)`.
   Two ships on one asset print `(2 ships; ...)` and change together. The name is a full path
   (`Control.TopSpeed`) or a leaf exactly one value has (`TopSpeed`), ignoring case; a bool takes
   `true`/`false`/`1`/`0`. A value outside the property's editor limits (`ClampMin`/`ClampMax`) is refused and the
   limit is named; the limits are checked in the editor only. A Tune is one undo step, like a details-panel edit:
   Ctrl+Z reverts it and the ships re-apply. In a packaged Development build there is no asset to save, so the line
   ends `(1 ship; changed in memory only)`.

   A ship on the class defaults is left alone:
   `seikan.Tune: <Ship> flies the class defaults (no tuning asset); left unchanged`. The size fields exist only on
   a `USeikanShipTuning`, so a plain plugin tuning refuses them:
   `seikan.Tune: ModelRadiusM is only on a USeikanShipTuning asset; <asset> is not one`. `Body.GroundClearance` is
   always refused: on a `USeikanShipTuning`,
   `seikan.Tune: Body.GroundClearance is derived from CollisionRadiusM; set CollisionRadiusM instead`; on a plain
   tuning,
   `seikan.Tune: Body.GroundClearance belongs to a plain tuning; only a USeikanShipTuning derives it from CollisionRadiusM`.
   Setting `Body.Friction` or `Body.Restitution` adds `<Path> takes effect when the ship next spawns (restart PIE)`,
   e.g. `Body.Restitution takes effect when the ship next spawns (restart PIE)`.
3. The output is for reading the result back; there is no constructor line to paste. A value you want in C++ is a
   deliberate default change: edit `SeikanShipTuning.cpp` and update `SeikanShipTuningDefaults.spec.cpp`, per the
   tripwire above.

**Japanese field names and tooltips.** The details panel is localized in the editor only, through three editor
localization targets: `SeikanEditorPropertyNames` (field names), `SeikanEditorToolTips` (tooltips) and
`SeikanEditorText` (the group names and the overridden tooltips in the `SeikanKyubinEditor` module). Their configs
are in `Config/Localization/`, their text is under `Content/Localization/<Target>/` with the Japanese in the `ja`
`.po` files, and they are registered in `Config/DefaultEditor.ini`. They are editor-only: not part of the game's
localization, never staged. C++ stays ASCII; Japanese lives in the `.po` files and the READMEs.

After adding or renaming a field, changing a tooltip or a group name, run
`Tools/Localization/update_editor_text.bat` from the repository root: it gathers the text, imports the `ja` `.po`
files, compiles the localization, exports the `.po` files, and lists every entry that has no Japanese yet. It
never invents Japanese: write the missing entries in the `ja` `.po` files and run it again. An open editor shows
newly compiled text only after a restart. Designers work in the Japanese editor; their guide is below.

**Size and collision.** The visible mesh is `ShipModelMesh` on `BP_SeikanShip` (the ship owner's edit; setting the
`ShipModel` component's own mesh is overwritten on construction). `ModelRadiusM` is its bounding-sphere radius in
metres: the model is scaled until its bounds have it, and `ModelYawDeg` turns its nose onto +X; the attach point
anchors follow its bounds. At runtime, set `ShipModelMesh` and call `ApplyShipTuning()`. `CollisionRadiusM` scales the
physics body so its collision mesh's sphere has that radius; the visible model, the attach points and the camera's
position and scale compensate, so only the collision grows. Because the body is the root, **the actor's scale is
owned by `CollisionRadiusM`**: a scale on the spawn transform or on a ship placed in a level is replaced by the
collision scale. Attach anything a feature owns to an attach point or `GetVisualRoot()`, not to `GetBody()`: the
body's scale is the collision radius, not 1.

To change the collision radius, change `CollisionRadiusM` in the asset (try it with
`seikan.Tune CollisionRadiusM 1.5`), never the collision mesh: `SM_SeikanShipCollision` stays a 1 m sphere and the
body's scale does the rest. In PIE, the console command `show collision` draws the sphere as a wireframe; at the
default 1 m it sits inside the model, so from the chase camera it is hidden until the radius grows past the hull.
With the 1 m sphere inside the model (about 5.1 m long), the nose sinks about 1.5 m into a planet before
`OnContact` fires.

## 日本語の使い方

この節は、C++ を触らないプランナー向けです。船とスコアの数値は、エディタで開けるアセットで変えます。

- 船: `Content/Ship/DA_SeikanShipTuning`
- スコア: `Content/Score/DA_ScoreTuning`

Content Browser の検索でアセット名を入力すると開けます。数値を変えるのはこの2つのアセットだけで、C++ は触りません。

### エディタを日本語にする

メニューの Edit → Editor Preferences を開き、General → Region & Language を選んで、**Editor Language** を「日本語」にします。

同じ画面の **Use Localized Property Names** は初期設定でオンです。オフにしていると項目名が英語のままになるので、オンに戻してください。

### PIE で数値を変える

1. アセットをダブルクリックして開き、詳細（Details）パネルを表示します。
2. PIE を開始し、詳細パネルで数値を変えます。飛行とカメラはその場で変わり、サイズ（見た目の大きさと当たり判定）もその場で変わります。エフェクト（翼端の軌跡とスピードライン）も同じです。
3. **摩擦（Friction）** と **反発（Restitution）** だけは、次に PIE を開始したとき（船が生まれ直すとき）に反映されます。
4. PIE を停止しても変更は残ります。アセットは未保存になります。残したいときは Ctrl+S で保存します。いらないときは、変更が取り消し履歴に残っている間に Ctrl+Z を押すか、保存せずにエディタを閉じます。PIE を停止すると、PIE のオブジェクトが履歴に入っていた場合は取り消し履歴ごと消えることがあります。エディタを開いたまま変更を捨てたいときは、Content Browser でアセットを右クリックして **Advanced → Reload** を選びます。ディスク上のファイルから読み直し、未保存の変更があれば確認のうえ破棄します（PIE 中は使えません）。
5. PIE をしていないエディタの画面では、変更がすぐ見た目に反映されないことがあります。確認は PIE で行ってください。

### 項目の並び

- 船のアセットは、上から **サイズ（Size）→ 飛行とカメラ（Flight and Camera）→ エフェクト（Effects）→ 機体（Body）** の順です。エフェクトは、翼端の軌跡（Trail）とスピードライン（Speed Lines）に分かれます。
- スコアのアセットは、**コンボ（Combo）→ 速度に応じた獲得量（Speed Income）→ ニアミス（Near Miss）→ シャープターン（Sharp Turn）→ ドリフト（Drift）→ 配送（Delivery）→ エネルギー（Energy）** の順です。
- まだ分類されていない項目は「その他（Other）」に入ります。船では各グループの中、スコアでは最後のグループに表示されます。
- 「原点から船底までの距離」の項目は編集できません。衝突半径に連動しています。

単位は項目の説明に書いてあります（m、m/s、度、秒、倍率など）。

### 気をつけること

- アセットは1つのバイナリファイルで、ファイルロックはありません。同じアセットを同時に2人で編集すると競合し、片方の変更を失うおそれがあります。**一度に1人だけ**が編集し、編集を始める前に最新を pull してください。
- 保存しただけでは他の人には届きません。保存したアセットをコミットして共有します。Git の操作がわからないときは、保存してから担当のプログラマーに声をかけてください。

## Attach points

Named places on the ship, one scene component each, read with `GetAttachPoint(ESeikanAttachPoint::...)` (the
component) or `GetAttachPointTransform(...)` (its world transform); in Blueprint, **Get Attach Point** with a
dropdown. Attach your effects to the component, or spawn things at its transform.

- `CargoMuzzle` — on the body, 0.4 m ahead of the model's nose (about 3 m forward of the ship's centre); cargo
  leaves at `GetAttachPointTransform(ESeikanAttachPoint::CargoMuzzle)`. It follows the flight direction, not the
  model's bank, so cargo leaves where the ship is going.
- `WingTipLeft` / `WingTipRight` — on the visual root, at the model's sides, read with
  `GetAttachPoint(ESeikanAttachPoint::WingTipLeft / WingTipRight)`. They follow the model's bank and extra pitch, so
  trails and speed effects leave from the visible wings.

### The table

Every point is a row in `SeikanShipAttachPoints.cpp`:

```cpp
// { Point, Parent, Anchor, Offset (m)[, Mirror] },
{ ESeikanAttachPoint::CargoMuzzle, ESeikanAttachParent::Body, ESeikanAttachAnchor::Nose, FVector(0.4, 0.0, 0.0) },
{ ESeikanAttachPoint::WingTipRight, ESeikanAttachParent::Visual, ESeikanAttachAnchor::Right, FVector(0.0, 0.0, 0.0), ESeikanAttachPoint::WingTipLeft },
```

- **Parent**: `Body` follows the flight direction; `Visual` (the plugin's `VisualRoot`) also follows the model's bank
  and extra pitch.
- **Anchor**: a place on the visible model, from its bounding box: `Origin`, `Nose`, `Tail`, `Right`, `Left`, `Top`,
  `Bottom`. Each lies on the ship's own axis (`Nose` is straight ahead of the centre, `Right` straight to the right),
  so a new model moves the points with it.
- **Offset**: metres from the anchor, X forward, Y right, Z up.
- **Mirror** (optional): a second point the row also makes, with Y negated, so a pair stays symmetric.

**Adding a point**: add its name to `ESeikanAttachPoint` in `SeikanShipAttachPoints.h` (anywhere before `Count`),
then a row to the table. The ship builds the component, named after the point, and finds it by that name; no
Blueprint change. The test `SeikanKyubin.Ship.AttachPoints` fails if a name has no row. **Do not rename a point**
others use: its name is the component's name and the value Blueprint pins store, so add a new point instead.

**Tuning a point** in PIE, without rebuilding (development builds only):

1. Open the console (`` ` ``) and type `seikan.ShowAttachPoints 1`: every point shows its axes (red forward, green
   right, blue up) and its name. Judge positions with the ship at rest: in flight the drawing trails the ship by
   speed / frame rate. A `HighResShot` misses them (they last one frame); `Shot showui` keeps them.
2. `seikan.NudgeAttachPoint CargoMuzzle 0.1 0 0` moves a point by metres (X forward, Y right, Z up) on the ships in
   the level, until play ends or the ship respawns. Nudging a mirrored point moves its pair. Each nudge prints the
   point's row with the ship's total offset, e.g.
   `{ ESeikanAttachPoint::CargoMuzzle, ESeikanAttachParent::Body, ESeikanAttachAnchor::Nose, FVector(0.5, 0.0, 0.0) },`
3. Paste that row over the old one in `SeikanShipAttachPoints.cpp`, update the pinned rows in
   `SeikanShipAttachPoints.spec.cpp` ("pins the game's attach point rows"), and build once.

**Do not edit `BP_SeikanShip`.** It is a binary asset owned by the ship's owner, and parallel edits conflict.
Attach your own components in C++ at runtime instead; a `USeikanShipModuleComponent` joins the ship when it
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

`USeikanShipModuleComponent` is a component that rides on the ship: it brings its own mapping contexts, binds its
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
- Free keys: gamepad LT and X; keyboard E, F and Q; left mouse. Gamepad B is the handbrake
  (`Flight_Handbrake_Pad`), and it also closes the pause menu: do not take it. Do not take gamepad R3 or F2 (the
  debug panel), or Esc, P and Menu (the pause menu) — `AFCSPlayerController` owns them. The plugin README's Input
  section lists what the flight already uses.

```cpp
// ExampleShipModule.h — a module with its own context and one action.
#pragma once

#include "CoreMinimal.h"
#include "Ship/SeikanShipModuleComponent.h"
#include "ExampleShipModule.generated.h"

class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;

UCLASS(Blueprintable)
class SEIKANKYUBIN_API UExampleShipModule : public USeikanShipModuleComponent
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
		[this](const FSeikanShipInputContext& Entry) { return Entry.Context == ModuleContext; }))
	{
		FSeikanShipInputContext& Entry = InputContexts.AddDefaulted_GetRef();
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
Ship->SetFOVOverride(SeikanShipReasons::Aim, 107.51f); // ease the view to 107.51 deg while aiming
Ship->ClearFOVOverride(SeikanShipReasons::Aim);        // back to the flight's own FOV
```

- The value is a horizontal field of view in degrees, the unit of `UCameraComponent::FieldOfView`; the view eases
  toward it at `FOVInterpSpeed`. Several reasons may be active: the one set last wins, and clearing every reason
  returns to the flight's base FOV plus the afterburner bonus.
- Aiming uses **107.51**: the prototype's 75° vertical FOV at 16:9, in UE horizontal degrees.
- The reason comes from `Ship/SeikanShipReasons.h` (`SeikanShipReasons::Aim`), like an input block's: in C++ a
  literal defeats the compile-time typo check, and a Blueprint call must copy the same text. Clearing a reason that
  is not set logs `ClearFOVOverride: no FOV override for reason '<Reason>'` under `LogFlightControl`, once per reason
  per process (the editor counts as one process, so a later PIE session stays silent); clearing an active reason is
  silent.

Camera shake needs no ship hook: call `ClientStartCameraShake` on the player controller. The player camera manager
adds that one-off shake on top of the view. The chase camera also shakes continuously, from
`Control.CameraShakeAmplitude` (0.03 m here) and `Control.CameraBurnShakeAmplitude` (0.05 m): a slow shake that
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

`USeikanSpeedFxComponent` (the ship's `SpeedFx`) flies two effects: a white ribbon on each wing tip and the lines
that stream past the camera. `FSeikanSpeedFx` (`SeikanSpeedFx.h`) holds the rules and `USeikanShipTuning` the
numbers; the component measures the ship and the camera each frame and hands the result to Niagara. Only a locally
controlled ship shows them: on any other ship the trails lay no new points and the lines' strength fades out. It
builds its Niagara components at `BeginPlay` — the ribbons on `WingTipLeft`/`WingTipRight`, the lines on the ship's
camera — so `BP_SeikanShip` needs no resave.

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

**Speed lines.** Thin white lines that stream past the camera. Their strength is the camera speed's share of the
way from `DustMinSpeedMs` (40 m/s) to the afterburner's top speed, eased at `DustFollowRate` (6 /s): they spawn at
that share of `DustMaxPerSecond` (2000 /s) and live `DustLifetimeS` (0.6 s). The flow is the camera's own motion,
capped at `DustMaxFlowMs` (180 m/s) to set a line's direction and length; the lines stay in the world where they were
born, so the camera passes them at its own speed. A line lies along the flow, is as long as the flow covers in
`DustStreakS` (0.045 s) and shows at `DustAlpha` (0.5) opacity, in a colour from the prototype's blue-white at
`DustWhiteness` 0 to white at 1 (the default). `M_SpeedDust` draws it one pixel thin at any distance, inside a sprite
`DustLineWidthM` (0.15 m) wide, and draws after TSR: TSR has no motion for a translucent sprite, so it smears and dims
thin fast lines. It also keeps the middle of the screen clear around the ship: no line inside 35 percent of the way from
the centre to the screen's edge, all of it from 70 percent out. A line keeps the length it was born with, so one out
during a speed change keeps its old length until its life ends (under 0.6 s).
They start in a box from `DustNearM` (4 m) to `DustFarM` (55 m) ahead of the camera, as wide and high as the view at
60 percent of `DustFarM`. Because the flow is the camera's, the lines lie sideways in a drift. Their strength comes
from the camera's motion alone, with no afterburner or drift flag: straight cruise at the top speed (60 m/s) shows a
third of their strength, the afterburner's 100 m/s all of it, and any camera motion past 40 m/s shows the lines too.
A camera that moves more than `TrailJumpResetM` in one step lights no line in a burst either —
the same rule that drops the ribbons — and a camera that stops leaves the last lines lying their old way while they
fade.

The tuning values above are `USeikanShipTuning` properties, one each, so they tune in PIE by name, e.g.
`seikan.Tune DustMinSpeedMs 55` or `seikan.Tune TrailMinSpeedMs 35`; paste the printed line back into
`SeikanShipTuning.cpp` (see above). The assets are in `Content/FX/Speed/`: `NS_ShipTrail` and `NS_SpeedDust` use
stock Niagara modules only, and `M_ShipTrail` and `M_SpeedDust` hold the fades. The start box is placed by
`NS_SpeedDust`'s `ShapeLocation`: its `Offset Mode`, its local offset space (bound to `User.BoxCenter`) and its
rotation following the camera are load-bearing, so leave its module settings alone — resetting them silently
misplaces every line, and the recipe rebuilds them. A new Niagara user parameter an asset
uses needs its name in `SeikanSpeedFxParams` (`SeikanSpeedFxComponent.h`) and its name and type in the matching list
of `SeikanKyubin.Ship.SpeedFxComponent`'s spec — `TrailParams` for `NS_ShipTrail`, `DustParams` for `NS_SpeedDust`,
the shared parameters in both. The spec checks each system's listed names, and a name an asset lacks silently does
nothing.

## Going back to the old ship

The game mode spawns `BP_SeikanShip`. To fly the old ship again, set `BP_FCSGameMode`'s **Default Pawn Class**
(`/Game/Flight/BP_FCSGameMode`) back to `BP_Ship` (`/Game/Flight/BP_Ship`), then move the pawn pin in
`SeikanShipAssets.spec.cpp`'s "spawns BP_SeikanShip from the game mode, by Blueprint and by the C++ default" spec
to the same class, and change `FCSGameMode.cpp`'s `DefaultPawnClass` when the native default moves too. The two PIE
specs, `Tests/SeikanShipModulePIE.spec.cpp` and `Tests/SeikanShipPauseMenuPIE.spec.cpp`, expect the plugin ship in
`L_SolarSystem` (they cast the pawn to `ASeikanShipPawn`, and the pause menu one also expects the plugin ship's
menu), so they fail while the old ship is the default pawn: skip them for that run.

In `L_SolarSystem` the old ship spawns with gravity on (#3 removed #22's gravity switch); press G to turn it off.

### The old systems on the new ship

`BP_SeikanShip` answers the ships' shared `IFlightShipQuery` with "no prototype control modes", and the game's UI
hides what only the old ship's systems use:

- The pause menu shows the title, the language, the graphics quality and resume rows only. The control mode, key
  overlay, invert Y and mouse sensitivity rows, the key table with its header, and the reset button stay hidden, and
  it opens focused on the active language's button, leading down through graphics to resume.
- The key overlay (the top-right key list with the respawn bar) is hidden; it shows again on the old ship.
- The F2 prototype debug panel still opens, but its ship rows read the old ship's `Gamepad*` tuning, so they show
  the code defaults, and its speed line reads 0 (its `NativeTick` reads the old ship only).
- The delivery director, its HUD and the warp streak readout drive the old ship only; they are not in
  `L_SolarSystem`.
