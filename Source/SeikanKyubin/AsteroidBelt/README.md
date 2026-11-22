# Asteroid belt

`ASKKBAsteroidBelt` fills a ring, a box or a sphere with breakable rocks (`ASKKBAsteroid`) and turns the belt about
its centre. The layout is the pure function in `AsteroidBeltLayout.h` (`GenerateBeltLayout`); the actor only gathers
the world's bodies and hands them to it, then spawns one rock per placed point. Place one in a level from the Place
Actors panel by searching All Classes for Asteroid Belt, and point `StellarSystem` at the level's system actor.

## The numbers live on the actor

Every number is a property of the belt actor (category `Asteroid Belt|...`), not a Data Asset, so a level designer
tunes the placement in the Details panel: the shape and its radii, `Count`, `Seed`, `Sizes` (radius and weight per
rock), the dense arcs, `ClearanceCm`, `MaxPlacementTries`, the look list, the spin range and the orbit period.

`Count` is capped at 2000 in the editor. Placement has a total budget of 100,000 phase probes, dense-rock checks and
candidate attempts, including for direct callers. When that budget is exhausted, the remaining rocks are counted as
skipped. Each check may inspect the existing rocks and obstacles.

A rock that finds no free point is left out, and impossible inputs are repaired (see `GenerateBeltLayout`); both are
reported as one warning under `LogSKKBAsteroidBelt`, never as an error, so a level always opens.

## Frames per shape

- **Ring and Sphere.** The frame is centred on `StellarSystem`'s star: `StarId`, or the system's only star when
  `StarId` is None; an unknown id falls back to the system actor's location. The frame's rotation is the system
  actor's rotation, never the star's own spin. Without a system the belt's own location and rotation are the frame.
  `OrbitPeriodS` is one turn about the centre's vertical axis (local +X reaches +Y after a quarter period); 0 stops
  the turn but the belt still follows a moving centre.
- **Box.** The belt's own location and rotation, and nothing else: `StellarSystem`, `StarId` and `OrbitPeriodS` are
  ignored and the box never turns.

## What it keeps clear of

Planets and stars (their body radii) and every `APlayerStart` (grown by `PlayerStartClearanceCm`), plus the path of
every moving body. A turning belt or a moving centre also excludes the start's swept distance band. A ring or a sphere
keeps rocks out of the distances a moving body sweeps (`StellarBodyPaths::GatherSweptRadii`); a turning belt also sweeps every still body at its
distance, so those distances are excluded too. A box does not turn, so it covers each moving body's path with an
obstacle sphere at every sampled point instead.

`StellarBodyPaths` samples a body's whole orbit at **64 phases**; a body's true path between two samples can come
closer than the samples show. For the ring and the sphere that is the layout's own accuracy (the swept interval
covers every sampled phase); for the box each sample's sphere is grown by the larger of its two adjacent sample
chords to conservatively cover the path between samples. Layout adds `ClearanceCm` once to that radius.

## Movement and the breaker

The belt moves and spins this frame's rocks in `TG_PrePhysics`; the ship's breaker sweeps in `TG_PostPhysics`, so the
sweep sees this frame's rock poses. Accepted approximation: a rock of the default belt moves at most 1.79 m/s
(171 m x 2 pi / 600 s), i.e. about 9 cm in a 20 FPS frame, and the sweep does not correct for that relative motion.

## Breaking and restoring

Every rock carries a `USKKBBreakableComponent` and the `NearMissTarget` tag, so the score treats it as a near-miss
target until it breaks. A broken rock is hidden and stops spinning until it is restored, but it is **never destroyed
or untagged while the level plays**: `Break` hides it, `RestoreAll` shows it again, and only the belt's `EndPlay`
destroys a rock. The score records a break before listeners run, so a custom breakable may also remove its owner
without paying a held near miss.

The mesh is scaled so its bounds sphere equals the collider's radius (`SKKBAsteroidMeshTransform`). The score measures
the breakable's collider, the same geometry the breaker hits.

The belt binds the player ship's `OnReset` (`ASKKBShipPawn::GetPlayerShip`) and restores every rock when that ship
resets through `ResetTo`. `skkb.ScoreReset` resets the first SKKB ship; the belt listens to the player's ship — in
PIE they are the same ship. `skkb.AsteroidBelt.Restore` (game worlds only) restores every belt in the world by hand.

## The breakable component on other actors

C++: add a `USKKBBreakableComponent` and point its `Collider` at the primitive that a break should hide, either by
property name or with the component picker:

```cpp
USKKBBreakableComponent* Breakable = NewObject<USKKBBreakableComponent>(this, TEXT("Breakable"));
Breakable->Collider.ComponentProperty = GET_MEMBER_NAME_CHECKED(AMyActor, HullCollider);
Breakable->RegisterComponent();
```

Blueprints: Add Component > SKKB Breakable, then pick the collider in the `Collider` slot. An empty reference falls
back to the owner's primitive with the largest bounds sphere.

The collider gets the `SKKBBreakable` collision profile: object type `Breakable` (`ECC_GameTraceChannel2`),
QueryOnly, every response Ignore, and no overlap events. The ship's breaker finds breakables with an object-type
sweep on that channel, so a breakable needs no Block or Overlap response — add none.

**Use a dedicated collider.** `ConfigureCollider` makes the chosen primitive query-only, so an actor whose root
simulates physics must keep a separate collider (as `ASKKBAsteroid` does with its sphere); otherwise the chosen root
stops simulating.

## Break burst

By default `FadeSeconds` is 0: the owner hides immediately and the burst carries the break. Set a positive value to
shrink it over that duration. `BurstColor` sets the colour of all three emitters; `InheritVelocityScale` controls the
share of the breaker's velocity they inherit. `ChunkSizeScale` sets chunk size as a fraction of the collider radius,
and `ChunkCountRange` is the inclusive range of chunk counts.

`NS_SKKBBreakBurst` has Shards and Chunks mesh emitters and a Dust sprite emitter. `M_SKKBBreakShard` colours the
mesh particles and its `ShardGlow` controls their emissive glow; `M_SKKBBreakDust` renders the dust sprites. C++ sets
all eight user parameters on each spawned system. Sizes are computed in C++ because the asset's Monolith dynamic
inputs accept literals only. The asset may be edited by hand, but these parameter names and types must stay intact:

| Parameter | C++ value |
| --- | --- |
| `User.RockColor` | `BurstColor` |
| `User.RockRadius` | Collider bounds radius in cm |
| `User.InheritVelocity` | Breaker velocity multiplied by `InheritVelocityScale` |
| `User.ShardSize` | 0.15 times the collider radius |
| `User.DustSizeStart` | 0.5 times the collider radius |
| `User.ShardCount` | Random integer from 8 through 12 |
| `User.ChunkSize` | Collider radius multiplied by `ChunkSizeScale` |
| `User.ChunkCount` | Random integer in `ChunkCountRange` |

## Home belt

`AsteroidBelt_Home` in `L_SolarSystem` is a Ring with `StellarSystem` set to `StellarSystem_Home` and `StarId` set to
`star-0`. Its inner and outer radii are 17000 and 18400 cm, half height is 1500 cm, Count is 300, and Seed is 12345.
Sizes are 50, 150 and 250 cm with weight 1 each; DenseArcCount is 3, DenseArcRocks 7, DenseArcSpacingCm 520,
ClearanceCm 0, MaxPlacementTries 600, PlayerStartClearanceCm 1000 and OrbitPeriodS 600. Preview and range drawing are
enabled. The three looks have no material override:

| Mesh in `/Game/Asteroids/` | BurstColor (linear RGB) |
| --- | --- |
| `SM_SKKBAsteroidSmall` | 0.3072, 0.2360, 0.1942 |
| `SM_SKKBAsteroidMedium` | 0.2285, 0.1787, 0.1563 |
| `SM_SKKBAsteroidLarge` | 0.1122, 0.1146, 0.1366 |

To place it by hand, open `L_SolarSystem`, search All Classes for Asteroid Belt, place one actor, label it
`AsteroidBelt_Home`, set the Home system reference and the values above, then save the level. To restore it after a
binary map merge, run `Tools/AsteroidBelt/place_belt.py` on the map version that will be kept, using the command in
the script header. It updates or creates the labelled belt and writes its result under `Saved/AsteroidBelt/`; verify
the expected 300 placed and 0 skipped before committing the saved map.

## Editor preview

`RefreshPreview` (the Details panel button, also run from `OnConstruction`) draws one instanced static mesh per look
using `SKKBAsteroidMeshTransform` — the same transform the asteroid builds — plus the shape's range lines. An empty
look list or a missing mesh uses the engine sphere in both preview and play. The preview components are editor-only
and hidden in game, and are stripped from a cooked build.
