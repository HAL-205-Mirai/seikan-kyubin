# Planet materials

This file describes the materials, the Material Functions (MF) and the related shader files in `Content/Stellar/Planet/`, so that a reader does not need to open the binary assets.

- Update rule: update this file in the same commit that creates or changes an MF, a material or a `.ush` file.
- If this file and the assets do not agree, the assets are correct. Fix this file immediately.
- The editor does not recognize `.md`: this file does not show in the Content Browser, and the cook does not package it.

## 1. Structure

```
Shaders/
├─ PlanetNoise.ush      simplex noise, fBM, domain warp, Voronoi
├─ PlanetSurface.ush    height ramp, craters, gas bands, storm, polar cap, magma, city lights, panels, neon seams, bevel,
│                       sparkle, AO, normal, anti-aliased step, clouds, stylize, Voronoi cells, marble, subsurface, thin film,
│                       soap bubble, nebula (includes PlanetNoise.ush)
├─ PlanetRecipe.ush     Stylized PBR recipes (Earthlike, Lava, Crystal, Desert, Jelly) (includes PlanetSurface.ush)
├─ PlanetAtmosphere.ush Ray march of the atmosphere
├─ PlanetOverlay.ush    Orbit lines with pulses, and the hexagon shield (includes PlanetSurface.ush)
└─ PlanetRing.ush       Ring surface, and the ring shadow on the planet
Content/Stellar/Planet/
├─ Functions/           MFs: each MF is one Custom node that calls one function in a .ush file
├─ M_Planet_Terrain     Master material of the surface (From Material Expression: Default Lit or Clear Coat, Opaque,
│                       world-space normal)
├─ MI_Planet_KawaiiTerra
├─ MI_Planet_FrostCrystal, MI_Planet_StrawberryMilk
├─ MI_Planet_Ice, MI_Planet_Jelly
├─ MI_Planet_SunsetTerra
├─ MI_Planet_MagmaCore
├─ MI_Planet_AceOpsNight
├─ MI_Planet_MochiMoon
│  └─ MI_Planet_Mercury, MI_Planet_Venus, MI_Planet_Mars (parent is MI_Planet_MochiMoon)
├─ M_Planet_Machine     Master material of the machine planets: M_Planet_Terrain with plates instead of the terrain height
├─ MI_Planet_MachineStar, MI_Planet_AegisFortress
├─ M_Planet_Recipe      Master material of the stylized PBR recipes: MF_PlanetRecipe writes the whole surface
├─ MI_Planet_PBREarthlike, MI_Planet_PBRDesert, MI_Planet_PBRLava, MI_Planet_PBRCrystal, MI_Planet_PBRJelly
├─ M_Planet_Nebula      Master material of Nebula Glass: an opaque clear coat shell with a galaxy emitted inside it
├─ MI_Planet_NebulaGlass
├─ M_Planet_Bubble      Master material of Soap Bubble (Unlit, Translucent): lighting and opacity computed in the shader
├─ MI_Planet_SoapBubble
├─ M_Planet_GasGiant    Master material of the gas giant surface (same settings as M_Planet_Terrain)
├─ MI_Planet_GasGiant
│  └─ MI_Planet_Jupiter, MI_Planet_Saturn, MI_Planet_Uranus, MI_Planet_Neptune, MI_Planet_CandyGasGiant,
│     MI_Planet_CandyCircuit, MI_Planet_GachaCapsule (parent is MI_Planet_GasGiant)
├─ M_PlanetRing         Master material of the ring (Unlit, Translucent, no depth test)
├─ MI_PlanetRing_Saturn, MI_PlanetRing_Uranus, MI_PlanetRing_Neptune, MI_PlanetRing_CandyGasGiant, MI_PlanetRing_CandyCircuit
├─ M_PlanetOrbit        Master material of one orbit line (Unlit, Additive, Two Sided, no depth test)
├─ MI_PlanetOrbit_AceOpsNight_0/_1, MI_PlanetOrbit_MachineStar_0/_1, MI_PlanetOrbit_AegisFortress_0/_1,
│  MI_PlanetOrbit_CandyCircuit_0/_1, MI_PlanetOrbit_StrawberryMilk_0, MI_PlanetOrbit_GachaCapsule_0,
│  MI_PlanetOrbit_SoapBubble_0 (one MI per line)
├─ M_PlanetShield       Master material of the hexagon shield (Unlit, Additive, Two Sided)
├─ MI_PlanetShield_AegisFortress
├─ M_PlanetAtmosphere   Master material of the atmosphere shell (Unlit, Additive, no depth test)
├─ MI_PlanetAtmosphere_KawaiiTerra
├─ MI_PlanetAtmosphere_MochiMoon
├─ MI_PlanetAtmosphere_Venus, MI_PlanetAtmosphere_Mars
├─ MI_PlanetAtmosphere_Jupiter, MI_PlanetAtmosphere_Saturn
├─ MI_PlanetAtmosphere_Uranus, MI_PlanetAtmosphere_Neptune
├─ MI_PlanetAtmosphere_SunsetTerra, MI_PlanetAtmosphere_CandyGasGiant
├─ MI_PlanetAtmosphere_MagmaCore, MI_PlanetAtmosphere_AceOpsNight
├─ MI_PlanetAtmosphere_MachineStar, MI_PlanetAtmosphere_AegisFortress
├─ MI_PlanetAtmosphere_CandyCircuit
├─ MI_PlanetAtmosphere_FrostCrystal, MI_PlanetAtmosphere_StrawberryMilk, MI_PlanetAtmosphere_GachaCapsule
├─ MI_PlanetAtmosphere_Ice, MI_PlanetAtmosphere_Jelly
├─ MI_PlanetAtmosphere_NebulaGlass
└─ MI_PlanetAtmosphere_SoapBubble
```

- How a planet gets its look: every planet in a stellar system spawns `BP_Planet`, and the `VisualId` of its entry in `DA_StellarSystem_*` (`Planets[n].VisualId`) selects one visual in `DA_PlanetVisuals`. That visual names the surface MI and the atmosphere, ring, orbit line and shield MIs. A new look needs MIs and a visual entry, not a Blueprint. `Planets[n].VisualId` None uses the `VisualId` of the planet class.
- The logic is in the `.ush` files (text files that you can diff and review). The MFs are only the material graph interface.
- A Custom node uses `Include File Paths` to include `/Project/PlanetNoise.ush` or `/Project/PlanetSurface.ush`. At startup, the engine maps the project `Shaders/` folder to `/Project`.
- After you change a `.ush` file, if the material does not recompile automatically, click Apply in the Material Editor, or run the console command `recompileshaders changed`.

## 2. Data flow (`M_Planet_Terrain`)

```
MF_PlanetCoords ─ UnitPosition ─→ × NoiseScale + Seed ─→ P
                                   P ─→ MF_DomainWarp(P, Time × FlowSpeed) ─→ × Warp ─→ + P
                                                                             └→ MF_FBM3D(·, Detail) ─→ × 0.8 + 0.5 ─→ saturate = Terrain
Terrain ─→ [static switch Marble] MF_PlanetMarble(·, MarbleFrequency) = Terrain
Terrain ─→ [static switch Craters] + MF_PlanetCraters(UnitPosition, Seed, CraterScale, CraterDensity) × CraterStrength = Height
Height ─→ [static switch Cells] + MF_PlanetCells(UnitPosition, PoleAxis, Seed, CellScale, …).HeightOffset = Height
Height ─→ MF_PlanetHeightRamp ─→ Color, Roughness, ReliefHeight
           └→ MF_PlanetPolarCap(Latitude, Terrain) ─→ Color, Roughness, ReliefMask, Ice
              └→ [static switch Cells] MF_PlanetCellColor(Color, Roughness, Ice, Crack, Dot, CellColor) ─→ Color, Roughness
              └→ [static switch Magma] MF_PlanetMagma(Color, ReliefHeight, Height, Terrain, P, Warp, Ice) ─→ Color, ReliefHeight, Emissive
                 └→ [static switch Clouds] MF_PlanetClouds(UnitPosition, PoleAxis, MF_SunDir.Direction, Billow = Warp.R of MF_DomainWarp)
                    ─→ Color → Base Color
                       Roughness → Roughness
                       ReliefMask
                       Cloud
[static switch CityLights] MF_PlanetCityLights(UnitPosition, P, Land, Ice, Cloud, VertexNormalWS, MF_SunDir.Direction) ─→ Emissive
ReliefHeight, Bump × ReliefMask ─→ MF_HeightToNormal ─→ Normal
ReliefHeight, ReliefMask, HeightAO ─→ MF_HeightAO ─→ Ambient Occlusion
Base Color, AO, Normal, MF_SunDir ─→ MF_NPR_Stylized
   + Magma Emissive × (1 − 0.8 × Cloud) + City Emissive
   + [static switch Subsurface] MF_PlanetSubsurface(Normal, CameraVectorWS, MF_SunDir)
   + [static switch ThinFilm] MF_PlanetThinFilm(Normal, CameraVectorWS, MF_SunDir, Height) ─→ Emissive Color
[static switch Coat] Default Lit / Clear Coat ─→ Shading Model; CoatAmount ─→ Clear Coat; CoatRoughness ─→ Clear Coat Roughness
```

- `Marble` sits after the noise (`saturate`) and before the craters; the `Terrain` input of `MF_PlanetPolarCap` also gets the marbled value.
- `Cells` has three switch nodes with one name: the height (after the craters; the ramp, magma and thin film read it), the colour and the roughness (after the polar cap, before magma and clouds). `Crack` and `Dot` come from the same `MF_PlanetCells` call as the height offset.

- When `Clouds` is off, the output of `MF_PlanetPolarCap` is used directly, and the cloud calculation is not compiled into the shader. `Cloud` is then 0.
- When `Magma` or `CityLights` is off, its MF is not compiled into the shader, and its emissive is 0. Both are off in the material; the existing MIs keep 1003 pixel shader instructions.
- `P` is the unwarped sample position (`UnitPosition × NoiseScale + Seed`).
- When `Craters` is off, `Terrain` is used directly as `Height`, and the crater calculation is not compiled into the shader.
- The `Terrain` input of `MF_PlanetPolarCap` uses the `Terrain` without craters.

- The height source (Terrain) is specific to this family. The ramp, cap, normal and AO after it are shared by all families.
- `MF_FBM3D` and `MF_DomainWarp` are the noise entry points for the terrain.
- Replacing the noise with a Volume Texture was tested and rejected: at 128³ with 16 texels per cell, the texel grid lines and aliasing are visible near the planet (2026-11-12).

## 3. Material Functions

All MFs are in the `Planet` category of the Material Function library. An empty default value means the input must be connected.

### MF_PlanetCoords

- Purpose: gives the spherical coordinates of a pixel on the planet surface.
- Used by: `M_Planet_Terrain`.

| Output | Type | Description |
|---|---|---|
| `UnitPosition` | V3 | Direction from the sphere center to the pixel in mesh space, length 1. Follows the planet spin |
| `PoleAxis` | V3 | Spin axis in mesh space, length 1 |
| `Latitude` | S | `dot(UnitPosition, PoleAxis)`: south pole -1, equator 0, north pole 1 |

- Behavior:
  - `UnitPosition = normalize(World Position transformed to Local)`.
  - `PoleAxis` reads Custom Primitive Data slots 0–2 (vector parameter `PoleAxis`, uses slots 0–3).
  - If the squared length is less than 0.5, +Z is used. Reason: a primitive with no Custom Primitive Data set reads 0, not the parameter default (for example, the Material Editor preview).
- Limits: the mesh must be a sphere centered on its pivot. No inputs.

### MF_FBM3D

- Purpose: samples fractal simplex noise at a 3D position.
- `.ush`: `PlanetFbm3D` (`PlanetNoise.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Position` | V3 |  | Sample position; 1 unit is one noise cell |
| `Octaves` | S | 3 | Number of octaves calculated at all distances, 1 to 6 |
| `CloseOctaves` | S | 0 | Maximum number of octaves added on top of `Octaves` when the camera is near. 0 = none added |

| Output | Type | Description |
|---|---|---|
| `Noise` | S | About -1 to 1 |

- Behavior: each octave has half the amplitude of the previous one (starting at 0.5). The position is `p × 2.03 + 11.7`.
- Added octaves (the four-parameter version of `PlanetFbm3D`):
  - The feature width of octave n is about `1 ÷ 2.03ⁿ` noise cells. It is added only when this width is more than 3 pixels (`PlanetFbmMinFeaturePixels`); a finer octave is smaller than a pixel and only flickers.
  - `PlanetPixelSize` (`ddx`/`ddy`) measures the pixel size. Usable octaves = `1 − log(pixel size × 3) ÷ log(2.03)`, clamped between `Octaves` and `Octaves + CloseOctaves`.
  - The count is fractional: the last octave is weighted by the fractional part, so detail fades in when the camera moves and does not jump.
  - The total maximum is 10 (`PlanetFbmMaxOctaves`).
  - Octaves are added not only near the surface: the larger the body is on screen, the more octaves are usable. When the body fills about one third of the screen height, some added octaves are already present.
  - Do not call `PlanetPixelSize` inside a branch or a loop. Functions that sample inside a branch (`PlanetGasNoise`, `StarSurfacePatternMask`) get the value from the caller, which measures it before the branch.
- The two-parameter version `PlanetFbm3D(p, Octaves)` adds no octaves. The clouds use this version.
- Cost: one simplex per octave. Near the surface, up to `Octaves + CloseOctaves`.
- The `Include File Paths` of the Custom node is `/Project/PlanetNoise.ush`. Monolith cannot set this field inside a material function, and cannot update a Custom node inside a function: use `build_function_graph` to add the node, connect it and delete the old node, then set `include_file_paths` with editor Python (2026-11-13).
- Prototype equivalent: `planetFbm` in `src/shaders/planet.ts`.

### MF_DomainWarp

- Purpose: gives three values that offset the sample position.
- `.ush`: `PlanetDomainWarp`, `PlanetSimplex3DWithGradient` (`PlanetNoise.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Position` | V3 |  | Sample position |
| `FlowOffset` | S | 0 | `Time × FlowSpeed`; 0 is still |

| Output | Type | Description |
|---|---|---|
| `Warp` | V3 | Each channel about -1 to 1. Multiply by the warp strength, then add to the position |

- Behavior: the three values are the X, Y and Z slopes of one simplex noise, divided by `PlanetSimplexGradientSpread` (4.44) so that they have the same spread as the noise value.
  - The slopes come directly from the noise formula and need no extra samples.
  - Difference from three independent noises: positions are pushed toward the high or low areas of the noise, so the pattern gets converging and swirl shapes.
  - The R channel of `Warp` is also used as `Billow` by `MF_PlanetClouds`.
- Cost: one simplex.
- Prototype equivalent: the `warp` at the start of `planetHeight`. The prototype uses three independent noises; this version uses the slopes to reduce cost.

### MF_PlanetCraters

- Purpose: gives the crater height offset: a bowl-shaped dip with a raised rim. It is added to the terrain height before `MF_PlanetHeightRamp`, so the color, normal and AO follow automatically.
- `.ush`: `PlanetCraterHeight` (`PlanetSurface.ush`), `PlanetHashCell` (`PlanetNoise.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `UnitPosition` | V3 |  | From `MF_PlanetCoords` |
| `Seed` | S | 0 | Moves the crater grid |
| `Scale` | S | 4 | Cells per planet radius. Larger value = smaller and more craters |
| `Density` | S | 0.5 | Fraction of cells that have a crater, 0 to 1 |

| Output | Type | Description |
|---|---|---|
| `HeightOffset` | S | About -0.18 at the crater floor, about 0.09 at the rim, 0 outside. Overlapping craters add together |

- Behavior:
  - 3D grid, one crater per crater cell: the center is at a random position in the cell, the radius is 0.15 to 0.33 cells.
  - Distance `d` in units of the crater radius: `d < 1` is the bowl (`d² - 1`); the rim is at `d = 1`, with a width out to `d = 0.5` and `1.5`.
  - A crater reaches at most 1.5 × 0.33 = 0.5 cells, so each pixel checks only the nearest 2×2×2 = 8 cells. If you change `PlanetCraterRadiusRange`, keep this limit, or craters are cut at the cell borders.
  - When a cell is smaller than 4 pixels (0.25 cells per pixel), the craters are fully faded out; the fade starts at 0.08 cells per pixel. After the fade, the loop does not run.
  - The hash is integer math (PCG3D), once per cell, and gives the same result on all GPUs.
- Limits: pixel shader only. The sphere cuts through only part of the 3D grid, so the number of craters on screen is less than the `Density` fraction, and their sizes vary.
- Cost: 8 cells, one hash per cell; no simplex.
- Prototype equivalent: "Craters" in `planetHeight`. The prototype checks 27 cells, uses two `sin` hashes per cell, a crater radius of 0.25 to 0.55 cells, and `exp` for the rim. This version uses 8 cells to reduce cost, so craters are smaller at the same `Scale`.

### MF_PlanetGasSurface

- Purpose: the gas giant surface pattern: latitude bands bent by noise, and one storm that rolls the bands into a spiral and turns continuously. `MF_PlanetHeightRamp` (`SeaLevel` 0) changes `Height` into color.
- `.ush`: `PlanetGasSurface`, `PlanetGasBandHeight`, `PlanetGasNoise` (`PlanetSurface.ush`); `PlanetHashCell`, `PlanetFbm3D`, `PlanetDomainWarp` (`PlanetNoise.ush`).
- Used by: `M_Planet_GasGiant`. The noise is calculated in this MF, not through `MF_FBM3D` and `MF_DomainWarp`: the storm must sample again at the warped position.
- All inputs must be connected; there are no defaults. The Custom node code only fills three structs with the inputs, then calls `PlanetGasSurface`.

| Input | Type | Description |
|---|---|---|
| `UnitPosition`, `PoleAxis` | V3 | From `MF_PlanetCoords` |
| `Time` | S | Seconds; drives the noise flow and the storm spin |
| `Seed` | S | Moves the noise, and changes the height of each band |
| `NoiseScale`, `Warp`, `Detail`, `CloseDetail`, `FlowSpeed` | S | Same as the parameters with the same names in `M_Planet_Terrain` |
| `BandStretch` | S | How much the noise is stretched east–west |
| `BandFrequency` | S | Number of bands per hemisphere |
| `BandPhase` | S | Shift of the bands along the latitude, in bands. 0.5 with a `BandFrequency` of 0.5 runs one band from pole to pole |
| `BandTurbulence` | S | How far the band edges move when the noise is 1, in band widths |
| `BandVariation` | S | 0: bands alternate between 0 and 1. 1: each band has a random height |
| `BandSoftness` | S | Half the blend range between two bands, in band widths. 0 = hard edge, 0.5 = smooth wave |
| `BandStreaks` | S | How much the noise changes the height inside a band (fine streaks in the band) |
| `BandPolarTurbulence` | S | Extra turbulence at the poles, as a multiple of `BandTurbulence` |
| `StormAmount` | S | 0 = no storm: no warp, no tint |
| `StormLatitudeDeg`, `StormLongitudeDeg` | S | Storm center; longitude 0 is a fixed direction on the mesh |
| `StormSize` | V2 | Ellipse radii (planet radii): east, north |
| `StormTwist` | S | Rotation at the storm center (radians). 0 = no spiral; the sign sets the direction |
| `StormInfluence` | S | The warp goes to 0 at this multiple of the ellipse radius; minimum 1 |
| `StormEdgeSoftness` | S | Width of the tint edge (ellipse radii). 0 = hard edge |
| `StormRimDarkness` | S | Height subtracted for a dark ring inside the edge |
| `StormSpinDegPerSec` | S | Spin speed of the storm center; 0 = still |

| Output | Type | Description |
|---|---|---|
| `Height` | S | 0 to 1 |
| `StormTint` | S | Blend amount of the storm color, 0 to 1 |
| `Noise` | S | Band noise, 0 to 1 (for the `Terrain` input of `MF_PlanetPolarCap`) |

- Behavior (bands):
  - Before the noise is sampled, the part of the position perpendicular to the pole axis is divided by `BandStretch`, so the turbulence is long streaks that flow along the latitude.
  - `Band = Latitude × BandFrequency + BandPhase + Noise × BandTurbulence × (1 + BandPolarTurbulence × Latitude²)`; band centers are at integer values.
  - With `BandPhase` 0, the equator is a band center, so the two hemispheres are mirror images. A non-zero `BandPhase` makes them different (for example, a different color at each pole).
  - Height of each band = `lerp(parity of the band index, hash, Variation)`. With `Variation` 0.5, the bands still alternate light and dark, and each band has a different color.
  - Each pixel blends only the two nearest bands. The blend range is never less than one pixel, so hard edges are anti-aliased. At long distance, when the bands are smaller than a pixel, the result is the average of two bands.
  - `Latitude` is the position along the pole axis (the sine of the latitude), so the bands are evenly spaced along the pole axis and are wider on the surface near the poles.
  - Finally, `Noise × BandStreaks` is added.
- Behavior (storm):
  - The storm is not a color laid over the bands. It rotates the band and noise sample positions around the storm center: the angle is `StormTwist` at the center and goes to 0 outward by `(1 − distance ÷ StormInfluence)²`. So straight bands roll into a spiral, and nearby bands also bend.
  - The position is measured on the tangent plane at the storm center (east and north, divided by `StormSize`), and the rotation follows the ellipse. No `atan` is used, so there is no meridian seam. Only the hemisphere that contains the center is affected.
  - Spin animation: if the angle increases directly with time, the spiral tightens without limit into thin lines. So the pattern is calculated twice, half a period apart. Each goes from loose to tight within 2 radians (`PlanetGasStormWindUpRadians`), then restarts; while one restarts, the screen shows the other.
  - Only pixels inside the warp range (`StormInfluence` times the ellipse) are calculated twice; outside the range, once. There is no `ddx`/`ddy` in the branch (the band pixel width is measured before the branch), so the compiler can keep the branch.
  - Tint: `StormTint` = inside the ellipse (edge width `StormEdgeSoftness`) × `StormAmount`. Light bands are tinted only 70%, so the spiral stays visible inside the storm. `StormRimDarkness` is subtracted from the height inside the edge, which gives a dark ring.
- Limits: pixel shader only. One storm only. If `StormTwist` is too large, the spiral streaks become smaller than a pixel.
- Cost: outside the storm range, 4 simplex (warp 1, noise 3); inside, 8. When the camera is near, each noise adds up to `CloseDetail` more (see `MF_FBM3D`).
- The added octaves use the pixel size along the pole axis (not stretched). Inside the storm range, the pixel size is multiplied by `1 + |rotation angle|`, the same as for the bands.
- Prototype equivalent: "Gas-giant bands" in `planetHeight` (`sin` stripes) and recipe 2 in `planetRecipe.ts` (hash color per band, one single-color elliptical storm). The bands are merged into one formula; the storm now warps the sample position. Differential rotation and `bandTwist` are not ported.

### MF_PlanetRingShadow

- Purpose: the ring shadow on the planet surface.
- `.ush`: `PlanetRingShadowOnPlanet` (`PlanetRing.ush`).
- Used by: `M_Planet_GasGiant`.

| Input | Type | Description |
|---|---|---|
| `UnitPosition`, `PoleAxis` | V3 | From `MF_PlanetCoords`. The ring is in the plane perpendicular to `PoleAxis` |
| `SunDirection` | V3 | World space, from `MF_SunDir`; the MF changes it to mesh space |
| `InnerRadius`, `OuterRadius` | S | Inner and outer ring radius (planet radii). If `OuterRadius` is not more than `InnerRadius` = no ring, output 0 |

| Output | Type | Description |
|---|---|---|
| `Shadow` | S | 1 in the shadow, 0 outside; the edge is 0.04 planet radii wide |

- Behavior: a ray goes from the surface point toward the sun, and the MF calculates where it crosses the equatorial plane. If that position is between the two radii, the point is in shadow. It is one ray–plane intersection, with no shadow map.
- Limits: the shadow does not show the ring gaps or the transparency; the shadow has the same depth for the full ring.
- Prototype equivalent: `planetRingShadow`.

### MF_AAStep

- Purpose: an anti-aliased step.
- `.ush`: `PlanetAAStep` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Value` | S |  | The value to cut. It must change per pixel |
| `Edge` | S | 0.5 | Cut position |

| Output | Type | Description |
|---|---|---|
| `Mask` | S | 0 below `Edge`, 1 above; the transition is about one pixel wide |

- Behavior: `smoothstep(Edge - w, Edge + w, Value)`, `w = |ddx(Value)| + |ddy(Value)| + 0.001`.
- Limits: pixel shader only.
- Note: `MF_PlanetHeightRamp` calls `PlanetAAStep` directly in the `.ush` file, not through this MF. This MF is for the material graph.

### MF_PlanetHeightRamp

- Purpose: from one height value, gives the sea and land color, roughness, land mask and relief height.
- `.ush`: `PlanetHeightRamp` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Height` | S |  | Surface height 0 to 1 |
| `SeaLevel` | S | 0.5 | Below this height is sea. 0 = no sea: `Land` is always 1, and `ReliefHeight` has no lower limit (a crater floor can go below 0) |
| `Terrace` | S | 0 | 0: smooth land color transition. 1: three flat color steps |
| `TerraceCuts` | V2 | (0.42, 0.6) | Land height (0 to 1 above the sea) of the two step borders |
| `ShallowBandWidth` | S | 0.12 | Height range below the sea surface for the deep-to-shallow color transition |
| `DeepColor`, `ShallowColor` | V3 |  | Deep sea, shallow sea |
| `LowColor`, `MidColor`, `HighColor` | V3 |  | The three land color steps |
| `OceanRoughness` | S | 0.12 |  |
| `LandRoughness` | S | 0.7 |  |

| Output | Type | Description |
|---|---|---|
| `Color` | V3 |  |
| `Roughness` | S |  |
| `Land` | S | Sea 0, land 1, anti-aliased |
| `ReliefHeight` | S | Height for the normal and AO |

- Behavior:
  - `LandHeight = saturate((Height - SeaLevel) / (1 - SeaLevel))`.
  - `Terrace = 0`: `Low → Mid` uses `smoothstep(0, 0.5)`, `Mid → High` uses `smoothstep(0.5, 1)`.
  - `Terrace = 1`: `PlanetAAStep` cuts at the two `TerraceCuts` positions.
  - `ReliefHeight`: with `Terrace = 0`, `max(Height, SeaLevel)` (the sea surface is flat); with `Terrace = 1`, two soft steps (±0.04 each) plus `Height × 0.3`.
- Prototype equivalent: "Ocean and land height ramps" in `PLANET_ALBEDO`.

### MF_PlanetPolarCap

- Purpose: covers the two poles with ice caps; the terrain breaks up the edge.
- `.ush`: `PlanetPolarCap` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Color` | V3 |  | Color below the cap |
| `Roughness` | S |  | Roughness below the cap |
| `Latitude` | S |  | From `MF_PlanetCoords` |
| `Terrain` | S | 0.5 | Noise from 0 to 1; 0.5 = straight edge |
| `Amount` | S | 0.18 | Cap size along the pole axis. 0 = no cap |
| `CapColor` | V3 | (0.9, 0.95, 1) |  |
| `CapRoughness` | S | 0.35 |  |
| `EdgeNoise` | S | 0.3 | How much `Terrain` moves the edge |

| Output | Type | Description |
|---|---|---|
| `Color` | V3 |  |
| `Roughness` | S |  |
| `ReliefMask` | S | 1 outside the cap, 0.3 on the cap |
| `Ice` | S | 0 outside the cap, 1 on the cap |

- Behavior: `Ice = smoothstep(1 - Amount, 1.04 - Amount, |Latitude| + (Terrain - 0.5) × EdgeNoise)`.
- Prototype equivalent: "Polar ice caps" in `PLANET_ALBEDO`. In the prototype, `CapRoughness` and `EdgeNoise` are fixed values; here they are inputs.

### MF_PlanetMagma

- Purpose: glowing magma in the low areas and in ridged cracks, with a slow pulse. The magma is flat.
- `.ush`: `PlanetApplyMagma` (`PlanetSurface.ush`).

| Input | Type | Description |
|---|---|---|
| `Color` | V3 | Surface colour before the magma |
| `ReliefHeight` | S | From `MF_PlanetHeightRamp` |
| `Height` | S | Surface height, 0 to 1 |
| `Terrain` | S | Terrain noise, 0 to 1; shifts the pulse phase |
| `NoisePosition` | V3 | Unwarped sample position `P` |
| `Warp` | V3 | From `MF_DomainWarp` |
| `Ice` | S | From `MF_PlanetPolarCap`; no magma under ice |
| `Time` | S |  |
| `GlowColor` | V3 |  |
| `Intensity` | S |  |
| `Level` | S | Height below which the surface is magma |
| `Cracks` | S | Strength of the cracks; 0 = none |
| `Pulse` | S | 0 = steady glow, 1 = full pulse |

| Output | Type | Description |
|---|---|---|
| `Color` | V3 | `lerp(Color, GlowColor × 0.25, Glow)` |
| `ReliefHeight` | S | `max(ReliefHeight, Level)` |
| `Emissive` | V3 | `GlowColor × Intensity × Glow × lerp(1, Pulse, Pulse input)` |

- Behavior:
  - `Low = 1 − smoothstep(Level − 0.04, Level + 0.04, Height)`.
  - `Crack = (1 − |simplex(P × 2.5 + Warp × 1.5 + Time × 0.02)|)¹² × Cracks`: 1 simplex per pixel.
  - `Glow = saturate(Low + Crack) × (1 − Ice)`.
  - `Pulse = 0.75 + 0.25 × sin(Time × 2 + (Terrain − 0.5) × 12)`.
- Prototype equivalent: "Magma" in `planet.ts`. The prototype takes the pulse phase from a second noise sample; here `Terrain` gives it, with no extra sample.

### MF_PlanetCityLights

- Purpose: city lights on land, on the night side only.
- `.ush`: `PlanetCityLights`, `PlanetNightSide` (`PlanetSurface.ush`).

| Input | Type | Description |
|---|---|---|
| `UnitPosition` | V3 | From `MF_PlanetCoords` |
| `NoisePosition` | V3 | Unwarped sample position `P` |
| `Density` | S | Share of the land with cities, 0 to 1 |
| `Land` | S | From `MF_PlanetHeightRamp` |
| `Ice` | S | From `MF_PlanetPolarCap` |
| `Cloud` | S | From `MF_PlanetClouds`; 0 without clouds |
| `Normal` | V3 | World normal (`VertexNormalWS` in `M_Planet_Terrain`) |
| `SunDirection` | V3 | From `MF_SunDir` |
| `Color` | V3 |  |
| `Intensity` | S |  |

| Output | Type | Description |
|---|---|---|
| `Emissive` | V3 | `Color × Intensity × Lights × Land × (1 − Ice) × (1 − Cloud) × NightSide` |

- Behavior:
  - Regions: `smoothstep(1 − Density, 1.3 − Density, simplex(P × 2 + 40) × 0.5 + 0.5)`: 1 simplex per pixel.
  - Lights: round dots (radius 0.18 to 0.3 cells) on a 3D grid of 22 cells per planet radius; a cell hash lights half of them.
  - When a grid cell is smaller than about 4 pixels, the dots fade into their mean coverage (0.09), so far planets do not flicker.
  - `NightSide = smoothstep(0.15, −0.25, dot(Normal, SunDirection))`.
- Prototype equivalent: "City lights" in `planet.ts`. The prototype uses the bumped normal for the night side; here the vertex normal is used, so the lights do not follow the relief.

### MF_PlanetPanels

- Purpose: machine plates. A 3D lattice cut by the sphere: each lattice cell is a raised plate with a grooved border. `Height` replaces the terrain height.
- `.ush`: `PlanetPanels` (`PlanetSurface.ush`).

| Input | Type | Description |
|---|---|---|
| `UnitPosition` | V3 | From `MF_PlanetCoords` |
| `Seed` | S | Moves the lattice (`× 0.37`) |
| `Terrain` | S | Height, 0 to 1; adds `(Terrain − 0.5) × 0.1` to each plate |
| `Scale` | S | Lattice cells per planet radius |
| `SeamWidth` | S | Groove width, in planet radii |

| Output | Type | Description |
|---|---|---|
| `Height` | S | `(0.5 + 0.35 × Hash) × (1 − Groove) + (Terrain − 0.5) × 0.1` |
| `Groove` | S | 1 in the groove |
| `Line` | S | A line of half the groove width at its centre (for the neon) |
| `Hash` | S | Random value of the plate, 0 to 1 |

- Behavior:
  - Seam distance: the distance to each lattice plane, divided by how fast that axis changes along the surface, so it is a surface distance in planet radii.
  - 35 % of the cells split into eight smaller plates (half the lattice spacing).
  - A groove or line thinner than a pixel is drawn one pixel wide with its strength reduced to the same coverage (`PlanetThinLine`), so it does not flicker.
  - The plate hash uses `PlanetHashCell`.
- Prototype equivalent: "Machine panels" in `planet.ts`.

### MF_PlanetPanelSurface

- Purpose: per-plate tone and roughness, darker grooves (the cavity is baked into the colour), metallic plates.
- `.ush`: `PlanetPanelSurface` (`PlanetSurface.ush`).
- Inputs: `Color`, `Roughness`, `Land` (from `MF_PlanetHeightRamp`), `Groove`, `Hash` (from `MF_PlanetPanels`), `PanelMetallic`.
- Outputs:
  - `Color = Color × (1 − (0.15 × Hash + 0.75 × Groove))`.
  - `Roughness = saturate(Roughness + (Hash − 0.5) × 0.3 + 0.3 × Groove)`.
  - `Metallic = PanelMetallic × Land`.

### MF_PlanetNeonSeams

- Purpose: neon in the panel seams, lit only where a narrow wave sweeps over the surface.
- `.ush`: `PlanetNeonSeams` (`PlanetSurface.ush`).
- Inputs: `UnitPosition`, `Line` (from `MF_PlanetPanels`), `Ice`, `Time`, `Speed`, `Color`, `Intensity`.
- Output: `Emissive = Color × Intensity × saturate(Line × Wave⁶) × (1 − Ice)`, with `Wave = 0.5 + 0.5 × sin(dot(UnitPosition, (9, 7, 5)) − Time × Speed)`.
- Prototype equivalent: "Neon" in `planet.ts`, seams only (`neonContours` is not ported). The prototype has a second colour for high areas; both machine looks use one colour, so there is one.

### MF_PlanetBevel

- Purpose: toy look. A light strip on the upper edge of each terrace cut, like the chamfer highlight of a moulded plastic part.
- `.ush`: `PlanetApplyBevel`, `PlanetBevelStrip` (`PlanetSurface.ush`).
- Inputs: `Color` (from `MF_PlanetHeightRamp`), `Height` (the height that `MF_PlanetHeightRamp` cuts), `Terrace`, `TerraceCuts`, `Bevel` (strength).
- Output: `Color = lerp(Color, 1, Bevel × 0.35 × saturate(Strips))`. Each strip covers 0.03 of the height above its cut; its edges are about one pixel soft. With `Terrace` 0 there are no strips.
- Used by: `M_Planet_GasGiant`. The prototype also raises the land above the sea and adds a strip on the coast; no ported look has a sea with bevel, so that part is not ported.

### MF_PlanetSparkle

- Purpose: glitter flakes that flash with the view angle, on the lit side only.
- `.ush`: `PlanetSparkle` (`PlanetSurface.ush`).
- Inputs: `UnitPosition`, `ViewDirection` (`CameraVectorWS`), `Normal` (`VertexNormalWS`), `SunDirection` (from `MF_SunDir`), `Time`, `Amount`.
- Output: `Emissive` (white) `= Amount × 3 × Flake × Flash × saturate(dot(Normal, SunDirection) × 2 + 0.3)`.
- Behavior:
  - A 3D grid of 40 cells per planet radius; one cell in five has a round flake. The cell hash (`PlanetHashCell`) gives each flake a random flash direction and phase.
  - `Flash = max(0, sin(dot(ViewDirection, random direction) × 20 + Time × 1.5 + phase))¹²`.
  - The flakes fade out when a grid cell is smaller than about 2 to 4 pixels: smaller flakes only flicker.
- Prototype equivalent: "Sparkle" in `planet.ts`.

### MF_PlanetRecipe

- Purpose: stylized PBR recipes. A recipe writes the whole surface (albedo, height, roughness, emissive) from the unit position; there is no height ramp, polar cap or cloud MF after it.
- `.ush`: `PlanetRecipe` (`PlanetRecipe.ush`), which calls `PlanetRecipeEarthlike`, `PlanetRecipeLava`, `PlanetRecipeCrystal`, `PlanetRecipeDesert` or `PlanetRecipeJelly`.
- Inputs: `Kind`, `UnitPosition`, `PoleAxis`, `Latitude`, `Seed`, `Time`, `ColorA`, `ColorB`, `ColorC` (linear).
- Outputs: `Albedo` (linear), `Height` (0 to 1), `Roughness`, `Emissive` (linear, independent of the light), `FacetNormal` (mesh space), `FacetWeight` (0 = use the height normal, 1 = use `FacetNormal`).
- `Kind` is the prototype canvas type: 1 Earthlike, 4 Lava, 8 Crystal, 9 Desert, 12 Jelly. Any other value runs Earthlike.
- Selection: `[branch]` on `Kind`. `Kind` is a material parameter, the same for every pixel of a draw, so the branch is uniform: each pixel runs one recipe, and `fwidth` inside a recipe stays valid.
  - Why a branch and not one static switch per recipe: a switch per recipe gives one shader permutation per recipe and one more switch for each new recipe. The branch keeps one permutation; the cost is a larger shader (the instruction count includes every recipe) and registers sized for the largest recipe.
- Shared behavior:
  - The noise is two octaves of value noise (`PlanetRecipeFbm`, scale ×2.03 for the second octave); the cell values come from `PlanetHashCell`. 8 hash cells per octave.
  - The colours are blended in display space (sRGB), and the result is converted to linear, as in the prototype canvas.
  - Every tone edge uses `PlanetAAStep` (about one pixel soft).
  - Emissive is scaled by 0.65 (`PlanetRecipeEmissiveScale`, the prototype `EMISSIVE_SCALE`).
- Earthlike (A = sea, B = land, C = ice and clouds):
  - Land at noise 0.52, a sandy shore (#f5e0a8) between 0.49 and 0.52, deep sea (A × 0.72) below 0.42, polar caps above latitude 0.88.
  - Clouds: a second noise that turns around the pole axis at 0.25 rad/s; edge at 0.6, never sharper than 0.03.
  - Height: sea 0.3, land 0.55 and higher, clouds raised to about 0.75. Roughness: sea 0.12, land 0.8, clouds 0.95.
  - 4 value noises per pixel.
- Desert (A and B = sand, C = dune crests):
  - Two-tone sand; sine dunes across one fixed axis (18 per radius, bent by noise).
  - The dunes fade out between 16 and 7 pixels per dune. The normal comes from screen-space derivatives (`MF_HeightToNormal`), and narrower dunes showed the 2×2 pixel blocks of the derivatives.
  - Roughness 0.9. 4 value noises per pixel.
- Lava (A and B = rock, C unused):
  - Two-tone rock (noise edge 0.55) on Voronoi cells (×3 per radius). The cell borders (F2 − F1 below 0.08) are black in albedo and glow orange (#ff3a10), yellow (#ffbf40) in the centre of the crack (below 0.032).
  - The glow pulses per cell: `0.8 + 0.2 × sin(1.5 t + 2π × hash)`. Emissive = glow × 4 × 0.65.
  - Height: the cracks are low, the plates are raised by the rock noise. Roughness 0.85.
- Crystal (A to B = facet tones, C = a fifth of the facets):
  - One flat facet per Voronoi cell (×3.5 per radius): `FacetNormal` = cell direction plus a hash jitter, `FacetWeight` 1. The material uses this normal instead of the height normal.
  - Edges (F2 − F1 below 0.03) are grooved (height −0.6) and glow cyan (#80f0ff, × 1.2 × 0.65).
  - One facet in twenty flashes: `sin(2.4 t + 40 × hash)⁸ × 2`. Roughness 0.08.
- Jelly (A to B = flow tones, C = bubbles):
  - Low-frequency noise that moves along the pole axis (0.05 per second); half-strength tone step at 0.55.
  - Round bubbles (radius 0.16 cells, Voronoi ×4 per radius) in half of the cells, 70 % C, raised by 0.2. Roughness 0.25.
- Prototype equivalent: `planetRecipe.ts` kinds 1 (Earthlike), 4 (Lava), 8 (Crystal), 9 (Desert) and 12 (Jelly). The fuzz mask is not ported, and the prototype's Desert crater is left out.

### MF_HeightToNormal

- Purpose: tilts the world-space normal from a height value, with no normal map.
- `.ush`: `PlanetHeightToNormal` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Height` | S |  | Relief height 0 to 1. With `Bump = 1`, the full range is 5% of the planet radius |
| `Bump` | S | 1 | Relief strength. Multiply by the relief mask before you connect it |

| Output | Type | Description |
|---|---|---|
| `Normal` | V3 | World space |

- Behavior: calculates the surface gradient (Mikkelsen) with `ddx`/`ddy`, with no extra height samples. The MF reads the camera-relative World Position, `VertexNormalWS` and `ObjectRadius`. The tilt length is limited to 1.5.
- Limits:
  - Pixel shader only.
  - `Tangent Space Normal` on the material must be off.
  - Calculated per 2×2 pixel quad, so it can look blocky near the surface.
- Prototype equivalent: `PLANET_NORMAL`.

### MF_HeightAO

- Purpose: gives ambient occlusion from the relief height: low areas are darker.
- `.ush`: `PlanetHeightAO` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `ReliefHeight` | S |  | From `MF_PlanetHeightRamp` |
| `ReliefMask` | S | 1 | 0 where there is no relief |
| `Strength` | S | 0.75 | 0 = off |

| Output | Type | Description |
|---|---|---|
| `AmbientOcclusion` | S | 1 = no occlusion |

- Behavior: `lerp(1, saturate(0.3 + ReliefHeight × 1.3), Strength × ReliefMask)`.
- Limits: material Ambient Occlusion affects only indirect light (Sky Light, Lumen), not the directional light.

### MF_SunDir

- Purpose: gives the sun direction and illuminance for the planet. All MFs that need the light direction get it here, so a change of source needs a change to this MF only.

| Output | Type | Description |
|---|---|---|
| `Direction` | V3 | World space, from the planet to the sun, length 1 |
| `Illuminance` | V3 | Light color × intensity |

- Behavior:
  - Reads Custom Primitive Data (`APlanet::ApplySunLight` writes it to the planet surface and the atmosphere shell; both use the same slots):

    | Slot | Parameter | Content |
    |---|---|---|
    | 4–6 | `SunDirection` | Sun direction, world space |
    | 8–10 | `SunIlluminance` | Sum of `Light.Color × Light.Intensity` of all stars in the system |

  - If the squared length of `SunDirection` is less than 0.5 (Material Editor preview, a planet not in a system, a system with no stars), the level directional light is used: `SkyAtmosphereLightDirection` and `SkyAtmosphereLightIlluminanceOnGround`.
- Limits:
  - The material handles one sun only. When a system has more than one star, the direction is the sum of the star directions weighted by brightness (`StarLightMath::CombinedSunLight`).
  - The direction is calculated at the planet center and is the same for the full planet.
  - The illuminance does not include the Point Light distance falloff (see section 5). On the innermost orbit, the difference is less than 1%; on the outermost orbit, the part the material calculates itself is up to 23% brighter than the actual Point Light.
  - The fallback reads one light only: the brightest directional light with `Atmosphere Sun Light` on (the default).

### MF_PlanetClouds

- Purpose: adds a layer of drifting clouds above the surface, and a soft shadow on the ground below the clouds.
- `.ush`: `PlanetApplyClouds`, `PlanetCloudCoverage` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Color` | V3 |  | Color below the clouds |
| `Roughness` | S |  |  |
| `ReliefMask` | S | 1 |  |
| `UnitPosition` | V3 |  | From `MF_PlanetCoords` |
| `PoleAxis` | V3 |  | From `MF_PlanetCoords`; the clouds drift around this axis |
| `SunDirection` | V3 |  | World space, from `MF_SunDir` |
| `Seed` | S | 0 |  |
| `Octaves` | S | 3 | Maximum 4; the shadow always uses 1 |
| `Cover` | S | 0.4 | 0 = no clouds, 1 = full cover |
| `Softness` | S | 0.08 | Width of the cloud edge; small value = hard cartoon edge |
| `Scale` | S | 2.5 | Larger value = smaller clouds |
| `SpeedDegPerSec` | S | 3 | Drift speed relative to the ground |
| `CloudColor` | V3 | (1, 1, 1) |  |
| `Shadow` | S | 0.5 | Cloud shadow depth; 0 = no cloud shadow calculated |
| `ShadowOffset` | S | 0.06 | Distance between the shadow and the cloud (planet radii) |
| `Billow` | S | 0 | About -1 to 1; distorts the cloud shape. `M_Planet_Terrain` connects `Warp.R` of `MF_DomainWarp`, so no extra noise sample is needed. 0 = no distortion |

| Output | Type | Description |
|---|---|---|
| `Color` | V3 |  |
| `Roughness` | S | 1 below the clouds |
| `ReliefMask` | S | The input mask; 0 below the clouds |
| `Cloud` | S | Cloud coverage 0 to 1 |

- Behavior:
  - Cloud position = `UnitPosition` rotated around `PoleAxis` by `Time × SpeedDegPerSec`, then multiplied by `Scale`.
  - Coverage = `smoothstep(1 - Cover, 1 - Cover + Softness, fBM)`; the fBM sample position is offset by `Billow × 0.5`.
  - `Billow` comes from the terrain warp and is fixed to the ground. The clouds drift over it, so the cloud shape changes over time. When `FlowSpeed` is not 0, it also follows the terrain flow.
  - Cloud shadow = coverage sampled again at `UnitPosition + SunDirection × ShadowOffset` (1 octave only, so the shape is coarser than the cloud); only on the lit side; `Color × (1 - Shadow × 0.75 × shadow × (1 - Cloud))`.
  - The MF changes `SunDirection` from world space to mesh space.
- Cost: with `Octaves = 3`, 3 simplex; the shadow adds 1.
- Prototype equivalent: `planetClouds` and the cloud part of `PLANET_ALBEDO`. The prototype always drifts around the Y axis; here it drifts around `PoleAxis`. `ShadowOffset` is a fixed value in the prototype. The prototype billow is an independent noise that changes over time, and its cloud shadow uses 2 octaves.

### MF_NPR_Stylized

- Purpose: stylized lighting that Default Lit does not have: a tint on the dark side (shade) and a rim light.
- `.ush`: `PlanetStylizeEmissive` (`PlanetSurface.ush`).

| Input | Type | Default | Description |
|---|---|---|---|
| `Albedo` | V3 |  | Base Color of the surface; the shade is multiplied by it |
| `AmbientOcclusion` | S | 1 | Makes the shade darker in low areas |
| `Normal` | V3 |  | World-space shading normal |
| `SunDirection` | V3 |  | From `MF_SunDir` |
| `SunIlluminance` | V3 | (3, 3, 3) | From `MF_SunDir`; only the brightness is used |
| `ShadeColor` | V3 |  | Tint of the dark side |
| `ShadeStrength` | S | 0.4 | 0 = off |
| `RimColor` | V3 |  |  |
| `RimIntensity` | S | 0.5 | 0 = off |
| `RimWidth` | S | 0.25 | How far the rim extends inward from the silhouette, 0 to 1 |
| `RimSoftness` | S | 0.1 | Width of the inner rim edge |
| `RimLightSide` | S | 0.6 | 1 = lit side only, -1 = dark side only, 0 = full ring |

| Output | Type | Description |
|---|---|---|
| `Emissive` | V3 | Connect to Emissive Color |

- Behavior:
  - `Shade = Albedo × ShadeColor × ShadeStrength × AO × (1 - saturate(N·L))`.
  - `Rim = RimColor × RimIntensity × smoothstep(1 - RimWidth, 1 - RimWidth + RimSoftness, 1 - N·V)`, then biased toward the lit or dark side by `RimLightSide`.
  - The result is multiplied by `light brightness ÷ 3`. 3 lux is the prototype light intensity; when the light gets brighter or darker, the shade and rim stay in proportion to the lit side.
- Limits: the output is Emissive, so cast shadows do not affect it; shadows from other planets do not darken the shade and rim.
- Prototype equivalent: `STYLIZED_POST_LIGHTS` in `src/shaders/stylized.ts`. Toon, terminator, gradient and outline are not ported.

### MF_PlanetMarble

- Purpose: folds the height into soft stripes, like stirred paint or milk.
- `.ush`: `PlanetMarble` (`PlanetSurface.ush`).
- Inputs: `Height`, `Frequency`. Output: `Height = 0.5 + 0.5 × sin(Height × Frequency × π)`.
- Used by: `M_Planet_Terrain` (static switch `Marble`).
- Prototype equivalent: "Marble" in `planetHeight` (`planet.ts`). The prototype blends it with `uMarble`; here the switch is on or off.

### MF_PlanetSubsurface

- Purpose: light scattered under the surface (milk, wax, gummy candy).
- `.ush`: `PlanetSubsurfaceEmissive` (`PlanetSurface.ush`).
- Inputs: `Normal`, `ViewDirection` (`CameraVectorWS`), `SunDirection`, `SunIlluminance` (from `MF_SunDir`), `Color`, `Opacity`. Output: `Emissive`.
- Behavior:
  - Back scatter on the whole sphere: `saturate(N·H × Opacity + 1 − Opacity) ÷ 2π`, with H the half vector of the sun and the view.
  - In-scatter where the sun is behind the planet: `saturate(L·(−V))¹² × lerp(3, 0.1, Opacity)`; it blends the back scatter toward 1.
  - Result: `SunIlluminance × Color × lerp(BackScatter, 1, InScatter)`. Opacity 0 scatters most; Opacity only shapes the terms. `Color` black = off.
- Why Emissive and not the Subsurface shading model: the GBuffer keeps one shading model per pixel, and the clear coat already uses it. The emissive term can sit on the clear coat.
- Limits: shadows do not affect it. The in-scatter is a view-sun angle term, not a thickness through the planet.
- Prototype equivalent: the subsurface term of the prototype slab.

### MF_PlanetThinFilm

- Purpose: interference colours of a thin film (frost, soap, oil).
- `.ush`: `PlanetThinFilmEmissive` (`PlanetSurface.ush`).
- Inputs: `Normal`, `ViewDirection`, `SunDirection`, `SunIlluminance`, `Height`, `MaxThicknessNm`, `Ior`, `Amount`. Output: `Emissive = Amount × PlanetThinFilmEmissive(...)`.
- Behavior:
  - Film thickness = `lerp(100 nm, MaxThicknessNm, Height)`; the film colour per channel is the two-beam Airy term at 650, 532 and 450 nm.
  - The film shows on the rim (`(1 − N·V)³`, lit side) with weight 2 (`PlanetThinFilmRimWeight`), and in the sun highlight (`N·H` to the power 16, `PlanetThinFilmHighlightPower`).
  - The result is multiplied by `light brightness ÷ 3`, the same as `MF_NPR_Stylized`.
- Why Emissive: a real thin film needs a coloured F0 that changes with the view angle; the legacy shading models have no thin film input.
- Limits: no environment reflection. The effect is subtle: on `MI_Planet_FrostCrystal` under a 3 lux sun it is a lilac tint on the rim and in the highlight.

### MF_PlanetBubble

- Purpose: the whole surface of a soap bubble for an Unlit Translucent material: emissive and opacity.
- `.ush`: `PlanetBubbleSurface` (`PlanetSurface.ush`); the Custom node returns a float4 (rgb emissive, a opacity) and two component masks split it.
- Inputs: `Normal` (world), `ViewDirection` (`CameraVectorWS`), `SunDirection`, `SunIlluminance` (from `MF_SunDir`), `Height` (0..1), `Time`, `LowColor`, `MidColor`, `HighColor`, `Roughness`, `RainbowIntensity`, `ThinFilmAmount`, `ThinFilmMaxNm`, `ThinFilmIor`, `MinOpacity`, `FresnelPower`, `ExtraEmissive`. Outputs: `Emissive`, `Opacity`.
- Used by: `M_Planet_Bubble`.
- Behavior:
  - Film colour: `Height` blends `LowColor` → `MidColor` → `HighColor` (smoothstep 0–0.5 and 0.5–1).
  - Diffuse: `Albedo × SunIlluminance × N·L ÷ π`, the brightness of Default Lit.
  - Highlight: GGX with `Roughness` (at least 0.05, `PlanetBubbleMinRoughness`: a smaller highlight is under one pixel and flickers), Schlick Fresnel from 0.04.
  - Thin film: `ThinFilmAmount × PlanetThinFilmEmissive` (see `MF_PlanetThinFilm`), thickness from `Height`.
  - Rainbow: `0.5 + 0.5 × cos(2π × (phase + (0, 0.33, 0.67)))`, phase `= Height × 2.5 + Fresnel × 1.5 + Time × 0.05`, times `RainbowIntensity × (0.05 + 0.95 × Fresnel)`. Not scaled by the light.
  - Opacity: `max(lerp(MinOpacity, 1, (1 − N·V)^FresnelPower), saturate(max channel of highlight + film + rainbow + ExtraEmissive))`, so the highlight and the rim stay visible in the clear middle. The diffuse does not raise the opacity.
  - Emissive: diffuse + highlight + film + rainbow + `ExtraEmissive`.
- Limits: only the light of `MF_SunDir`; no shadow from other objects; no environment reflection.
- Prototype equivalent: `PLANET_EMISSIVE` (bubble branch) and `PLANET_ALPHA` (`planet.ts`).

### MF_PlanetNebula

- Purpose: a glowing spiral galaxy inside the planet (Nebula Glass).
- `.ush`: `PlanetNebulaEmissive` (`PlanetSurface.ush`).
- Inputs: `UnitPosition`, `PoleAxis` (from `MF_PlanetCoords`), `ViewRay` (unit direction from the camera to the surface, mesh space), `Time`, `ColorA`, `ColorB`, `Intensity`. Output: `Emissive`.
- Used by: `M_Planet_Nebula`.
- Behavior:
  - The galaxy lies in the plane normal to `PoleAxis`; mesh space follows the spin, so the galaxy turns with the planet.
  - 12 samples along the chord from the surface point to the far side of the unit sphere. Each sample: two arms `0.5 + 0.5 × sin(2θ − 7r)`, cubed; fade towards the radius 1; thickness `exp(−|height| × (4.5 − 2r))`; one simplex for the flow (drift `Time × 0.08` along the pole). A white core `exp(−6 × distance) × 2.5`. The tint goes from `ColorA` to `ColorB` with the flow and the radius. Each sample is 4 % dimmer than the one before.
  - The result is not scaled by the light: the galaxy shines on the night side too.
- Limits: the shell stays opaque, so nothing behind the planet shows through; the galaxy is emitted on the front surface. Seen close to edge-on, a ray in the vertical plane through the centre keeps one arm angle, so a bright or dark column shows through the centre (the prototype does the same).
- Cost: 12 simplex per pixel.
- Prototype equivalent: the `uNebula` block in `PLANET_ALBEDO` (`planet.ts`).

### MF_PlanetCells

- Purpose: Voronoi cells on the sphere: cracks on the cell borders (ice) and one dot, star or heart per cell (jelly).
- `.ush`: `PlanetCells` (`PlanetSurface.ush`), on `PlanetVoronoi` (`PlanetNoise.ush`).
- Inputs: `UnitPosition`, `PoleAxis`, `Seed`, `Scale` (cells per radius), `Cracks` (0..1), `CrackWidth` (cells), `Dots` (0..1), `DotSize` (dot radius, cells), `Shape` (0 round, 1 star, 2 heart).
- Outputs: `HeightOffset` (add to the terrain height), `Crack` and `Dot` (0..1 masks, anti-aliased with `fwidth`).
- Behavior:
  - `PlanetVoronoi`: one random feature point per unit cell (PCG3D hash); the 27 cells around the position give F1, F2, the nearest point and a 0..1 value per cell.
  - Cell position = `UnitPosition × Scale + Seed × 0.53`. Border = F2 − F1.
  - Crack: `Border` below `CrackWidth`. Groove: `−0.35 × Cracks` at the border, back to 0 at `2 × CrackWidth`.
  - Dot: radius `DotSize × 0.7..1.15` per cell; a fifth of the cells have none. Dome: `+0.3 × Dots × sqrt(1 − (F1 / radius)²)`.
  - Star and heart: signed distance in the tangent plane at the cell centre, top towards `PoleAxis`. A cell whose centre is more than 0.22–0.28 cells from the surface stays empty, so no motif is cut.
  - The relief (`HeightOffset`) fades out where a cell is between 0.08 and 0.25 cells per pixel (the crater constants), so far planets do not flicker. The colour masks do not fade.
- Cost: 27 hashes per pixel. Instructions: see the MIs.
- Prototype equivalent: `planetVoronoi`, `planetDot`, `planetStar`, `planetHeart` (`planet.ts`). The star and heart SDFs are by Inigo Quilez (MIT licence). The prototype's cell facets and glow are not ported: Lava and Crystal become stars (stage 4).

### MF_PlanetCellColor

- Purpose: paints the cracks and dots of `MF_PlanetCells` with `CellColor`.
- `.ush`: `PlanetCellColor` (`PlanetSurface.ush`).
- Inputs: `Color`, `Roughness`, `Ice` (from `MF_PlanetPolarCap`), `Crack`, `Dot`, `CellColor`. Outputs: `Color`, `Roughness`.
- Behavior: `Color = lerp(lerp(Color, CellColor, Dot), CellColor, Crack × (1 − 0.7 × Ice))`: the polar ice hides most of a crack. A dot is 0.3 rougher.

## 4. Materials

### M_Planet_Terrain

- Settings: Surface, Opaque, shading model From Material Expression, `Tangent Space Normal` off.
  - The static switch `Coat` selects a Default Lit or a Clear Coat `ShadingModel` node; the switch feeds the Shading Model pin. `Coat` off compiles as Default Lit, so the MIs without the coat are unchanged.
  - The Clear Coat and Clear Coat Roughness pins show only with this shading model. Monolith and editor Python cannot connect these two pins (Monolith has no name for them; `unreal.MaterialProperty` has no `MP_CUSTOM_DATA0`): connect them by hand in the Material Editor.
  - The project uses the legacy shading models (Substrate is off): one shading model per pixel. The clear coat and subsurface cannot both be shading models on one pixel, and there is no thin film input, so `Subsurface` and `ThinFilm` are emissive terms.
- Static switch: `Craters` (default off).
- Static switch: `Clouds` (default on). The graph has three switch nodes with this name (Color, Roughness, ReliefMask). They are the same parameter; the `duplicate_parameter_name` warning from Monolith `validate_material` is expected.
- Outputs: Base Color, Roughness, Normal, Ambient Occlusion, Emissive Color.
- Custom Primitive Data (`APlanet::ApplySurfacePoleAxis` writes it to `PrimaryMesh`):

| Slot | Content |
|---|---|
| 0–2 | Pole axis: normalized `SpinAxis`, mesh space |
| 3 | Reserved (a vector parameter uses four slots) |
| 4–6, 8–10 | Sun direction and illuminance, see `MF_SunDir` |

- Parameters (the value in parentheses is the Kawaii Terra value, and also the material default):

| Group | Parameters |
|---|---|
| 01 Noise | `Seed` (0), `NoiseScale` (1.2), `Warp` (0.25), `Detail` (3), `CloseDetail` (4), `FlowSpeed` (0) |
| 02 Terrain | `SeaLevel` (0.52), `Terrace` (1), `TerraceCutLow` (0.42), `TerraceCutHigh` (0.6), `ShallowBandWidth` (0.12), `Bump` (1), `HeightAO` (0.75) |
| 03 Colors | `DeepColor` (#4a5cff), `ShallowColor` (#6fe3ff), `LowColor` (#8fe08a), `MidColor` (#f7e08a), `HighColor` (#ff9ec7) |
| 04 Surface | `OceanRoughness` (0.12), `LandRoughness` (0.7) |
| 05 Polar Cap | `PolarCapAmount` (0.18), `PolarCapColor` (#f4f8ff), `PolarCapRoughness` (0.35), `PolarCapEdgeNoise` (0.3) |
| 06 Clouds | `Clouds` (switch, on), `CloudCover` (0.4), `CloudSoftness` (0.08), `CloudScale` (2.5), `CloudSpeedDegPerSec` (3), `CloudColor` (#ffffff), `CloudShadow` (0.5), `CloudShadowOffset` (0.06) |
| 07 Stylize | `ShadeColor` (#7b5cff), `ShadeStrength` (0.4), `RimColor` (#9fe8ff), `RimIntensity` (0.5), `RimWidth` (0.25), `RimSoftness` (0.1), `RimLightSide` (0.6) |
| 08 Craters | `Craters` (switch, off), `CraterStrength` (1), `CraterScale` (4), `CraterDensity` (0.5) |
| 09 Magma | `Magma` (switch, off), `GlowColor` (#ff5a1f), `GlowIntensity` (3), `GlowLevel` (0.3), `GlowCracks` (1), `GlowPulse` (0.6) |
| 10 City Lights | `CityLights` (switch, off), `CityColor` (#ffb35a), `CityIntensity` (4), `CityDensity` (0.45) |
| 11 Finish | `Coat` (switch, off), `CoatAmount` (1), `CoatRoughness` (0.1), `Subsurface` (switch, off), `SubsurfaceColor` (#000000), `SubsurfaceOpacity` (0.5), `ThinFilm` (switch, off), `ThinFilmAmount` (0.8), `ThinFilmMaxNm` (500), `ThinFilmIOR` (1.3) |
| 12 Marble | `Marble` (switch, off), `MarbleFrequency` (6) |
| 13 Cells | `Cells` (switch, off), `CellScale` (3), `CellCracks` (0), `CellCrackWidth` (0.05), `CellDots` (0), `CellDotSize` (0.3), `CellShape` (0), `CellColor` (#ffffff) |

- The `09 Magma` defaults are the Magma Core values, and the `10 City Lights` defaults are the Ace Ops Night values: Kawaii Terra uses neither.

- `FlowSpeed` is 0: the terrain is a fixed pattern, and only the clouds move. The prototype Kawaii Terra uses 0.03 (slow terrain flow); this is intentionally different. Increase this value only in MIs with a liquid or gas look.
- The color hex values are sRGB. The material stores linear values.
- `CloseDetail`: maximum number of octaves the terrain adds on top of `Detail` when the camera is near, 0 to 4 (see `MF_FBM3D`). 0 = the same pattern at all distances. It gives detail to coastlines and step borders at close range. The smooth gradient of `Terrace` 0 changes less, because the added octaves have a small amplitude.
- The clouds use the terrain `Seed` and `Detail`, not `CloseDetail`: the cloud shadow uses only 1 octave, and with too much cloud detail the two do not match.
- Cost: with `Detail = 3`, 8 simplex per pixel (warp 1, terrain 3, clouds 3, cloud shadow 1). With `Clouds` off, 4. Near the surface, the terrain adds up to `CloseDetail` more. Pixel shader instructions: 1003 (`Clouds` on, `Craters` off; 988 before `CloseDetail` was added). `Clouds` off and `Craters` on (that is, `MI_Planet_MochiMoon`) was 708 before `CloseDetail` was added; not measured again after. The `11 Finish` and `12 Marble` switches are off by default, so the default permutation is still 1003.
  - When one planet fills a 2560×1440 screen (RTX 3080), each simplex costs about 0.09 ms; BasePass is about 1.0 to 1.3 ms.

### M_Planet_Machine

- A copy of `M_Planet_Terrain` (all its groups, switches and defaults) with three changes:
  - `MF_PlanetPanels` takes the height after the `Craters` switch and replaces it: its `Height` goes to `MF_PlanetHeightRamp` and `MF_PlanetMagma`.
  - `MF_PlanetPanelSurface` sits between `MF_PlanetHeightRamp` and `MF_PlanetPolarCap`. Metallic = its `Metallic × (1 − Ice) × (1 − Cloud)`.
  - Static switch `NeonSeams` (off) adds `MF_PlanetNeonSeams` to the emissive.
- New parameter groups (the defaults are the Machine Star values):

| Group | Parameters |
|---|---|
| 11 Panels | `PanelScale` (6), `PanelSeam` (0.006), `PanelMetallic` (0.85) |
| 12 Neon | `NeonSeams` (switch, off), `NeonColor` (#5fd8ff), `NeonIntensity` (3), `NeonSpeed` (1.5) |

- A separate master, not a `Panels` switch in `M_Planet_Terrain`: the plates replace the height and add a Metallic output, and `M_Planet_Terrain` stays unchanged for its MIs. The cost: a fix to the shared part of the graph must be made in both masters.
- Pixel shader instructions: 1073 with the defaults (`Clouds` on).

### M_Planet_Recipe

- Purpose: the stylized PBR recipes of the prototype. Made as a copy of `M_Planet_Terrain`, then rebuilt.
- Settings: Surface, Opaque, shading model From Material Expression, `Tangent Space Normal` off. The static switch `Coat` selects Default Lit or Clear Coat, as in `M_Planet_Terrain`.
  - The Clear Coat and Clear Coat Roughness pins must be connected by hand (`CoatAmount` → Clear Coat, `CoatRoughness` → Clear Coat Roughness); Monolith, editor Python and ue-mcp `connect_to_property` cannot connect them. Until then, a coated MI uses the default pin values.
- Data flow:

```
MF_PlanetCoords, RecipeKind, Seed, Time, ColorA..C ─→ MF_PlanetRecipe ─→ Albedo, Height, Roughness, Emissive, FacetNormal, FacetWeight
Albedo ─→ Base Color; Roughness ─→ Roughness
Height, Bump ─→ MF_HeightToNormal ─┐
FacetNormal ─→ Transform (Local → World) ─┴→ Lerp (Alpha = FacetWeight) ─→ Normalize ─→ Normal
Height, ReliefMask 1, HeightAO ─→ MF_HeightAO ─→ Ambient Occlusion
Albedo, AO, Normal, MF_SunDir ─→ MF_NPR_Stylized ─┐
Recipe Emissive ──────────────────────────────────┼→ Add ─→ Emissive Color
[static switch Subsurface] MF_PlanetSubsurface ───┘
```

- Parameters (the defaults are the PBR Earthlike values):

| Group | Parameters |
|---|---|
| 01 Recipe | `RecipeKind` (1), `Seed` (4) |
| 02 Colors | `ColorA` (#3a7bd5), `ColorB` (#6cc66c), `ColorC` (#f4f8ff) |
| 03 Relief | `Bump` (1.2), `HeightAO` (0.75) |
| 04 Stylize | `ShadeColor` (#ffffff), `ShadeStrength` (0), `RimColor` (#9fd8ff), `RimIntensity` (0.6), `RimWidth` (0.22), `RimSoftness` (0.06), `RimLightSide` (0.5) |
| 05 Finish | `Coat` (switch, off), `CoatAmount` (1), `CoatRoughness` (0.1), `Subsurface` (switch, off), `SubsurfaceColor` (#000000), `SubsurfaceOpacity` (0.5) |

- `RecipeKind` takes the kind numbers of `MF_PlanetRecipe`. A new recipe adds a function in `PlanetRecipe.ush` and one branch; the material does not change.
- No ring shadow: no recipe look has a ring.
- Pixel shader instructions: 1571 (default; every recipe is in the shader, a pixel runs one), 1589 with `Coat` and `Subsurface` on. Before the branch: 674 (Earthlike), 646 (Desert).

### MI_Planet_PBREarthlike, MI_Planet_PBRDesert, MI_Planet_PBRLava, MI_Planet_PBRCrystal, MI_Planet_PBRJelly

| MI | Visual | Overrides |
|---|---|---|
| `MI_Planet_PBREarthlike` | `visual-18` | None: all values are the material defaults |
| `MI_Planet_PBRDesert` | `visual-17` | `RecipeKind` 9, `Seed` 8, `ColorA` #f0a860, `ColorB` #e08848, `ColorC` #c06838, `RimColor` #ffc080, `RimWidth` 0.3 |
| `MI_Planet_PBRLava` | `visual-24` | `RecipeKind` 4, `Seed` 7, `ColorA` #3a2a30, `ColorB` #2a2438, `ColorC` #3a2a30, `RimColor` #ff7a40 |
| `MI_Planet_PBRCrystal` | `visual-25` | `RecipeKind` 8, `Seed` 6, `ColorA` #a070f0, `ColorB` #50d8f0, `ColorC` #f0e0ff, `RimColor` #d0c0ff, `Coat` on (1, 0.03), `Subsurface` on (#3a2a80, 0.6) |
| `MI_Planet_PBRJelly` | `visual-26` | `RecipeKind` 12, `Seed` 15, `ColorA` #ff8fc8, `ColorB` #ffc0e0, `ColorC` #fff0f8, `RimColor` #ffe0f0, `Coat` on (1, 0.03), `Subsurface` on (#ff4f9a, 0.2) |

- Parent: `M_Planet_Recipe`. No atmosphere (the prototype `atmoIntensity` is 0).
- Prototype: `PBR Earthlike`, `PBR Desert`, `PBR Lava`, `PBR Crystal`, `PBR Jelly` (Stylized PBR v2.1, `galleryPresets.ts`). Fuzz is not ported.

### M_Planet_Nebula

- Purpose: Nebula Glass, the prototype look with a galaxy inside a glossy marble. A separate master: the shell has no terrain, so the terrain noise of `M_Planet_Terrain` would be computed for nothing.
- Settings: Surface, Opaque, shading model Clear Coat (fixed, no `Coat` switch).
  - `CoatAmount` and `CoatRoughness` must be connected by hand to Clear Coat and Clear Coat Roughness; Monolith and editor Python cannot connect these pins. Until then the pins use their defaults (1 and 0.1), so the sun highlight is wider than the prototype's 0.02. Monolith `validate_material` reports both parameters as unused until they are connected.
- Data flow:

```
BaseColor ─→ Base Color; Roughness ─→ Roughness
CameraVectorWS ─→ Transform (World → Local) ─→ × −1 ─→ Normalize = ViewRay
BaseColor, AO 1, VertexNormalWS, MF_SunDir ─→ MF_NPR_Stylized ─────────────────────┐
MF_PlanetCoords, ViewRay, Time, NebulaColorA/B, NebulaIntensity ─→ MF_PlanetNebula ─┴→ Add ─→ Emissive Color
```

- No Normal and no Ambient Occlusion output: the shell has no relief.
- Parameters (the defaults are the Nebula Glass values):

| Group | Parameters |
|---|---|
| 01 Shell | `BaseColor` (#0d0826), `Roughness` (0.04), `CoatAmount` (1), `CoatRoughness` (0.02) |
| 02 Nebula | `NebulaColorA` (#ff59d9), `NebulaColorB` (#59d9ff), `NebulaIntensity` (1.6) |
| 03 Stylize | `ShadeColor` (#ffffff), `ShadeStrength` (0), `RimColor` (#ccb3ff), `RimIntensity` (0.9), `RimWidth` (0.3), `RimSoftness` (0.06), `RimLightSide` (0) |

- Pixel shader instructions: 458.

### MI_Planet_NebulaGlass

- Parent: `M_Planet_Nebula`. No overrides. `visual-27` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_NebulaGlass`.
- Prototype: `Nebula Glass` (`galleryPresets.ts`). The tilt (50°) and the spin (10°/s) belong to the stellar system entry, not the material.

### M_Planet_Bubble

- Purpose: Soap Bubble: a clear film with rainbow colours on the rim; planets and stars behind it show through.
- Settings: Surface, Translucent, Unlit, one-sided. A separate master because the blend mode belongs to the material.
  - Unlit: all the lighting is in `MF_PlanetBubble`, so the same highlight drives the colour and the opacity.
  - Translucent: no depth write; sorted with other translucent objects per object, by distance; no shadow cast.
  - No translucent velocity output: a bubble moving on its orbit may ghost under TSR (not checked in game).
- Data flow:

```
MF_PlanetCoords ─ UnitPosition × NoiseScale + Seed = P
P, Time × FlowSpeed ─→ MF_DomainWarp ─→ × Warp + P ─→ MF_FBM3D(·, Detail, CloseOctaves 0) ─→ × 0.8 + 0.5 ─→ saturate = Height
Height, Bump ─→ MF_HeightToNormal ─→ Normal
LowColor, AO 1, Normal, MF_SunDir ─→ MF_NPR_Stylized ─→ ExtraEmissive
Normal, CameraVectorWS, MF_SunDir, Height, Time, parameters, ExtraEmissive ─→ MF_PlanetBubble ─→ Emissive Color, Opacity
```

- Parameters (the defaults are the Soap Bubble values):

| Group | Parameters |
|---|---|
| 01 Noise | `Seed` (0), `NoiseScale` (0.9), `Warp` (1.2), `Detail` (3), `FlowSpeed` (0.15), `Bump` (0.15) |
| 02 Colors | `LowColor` (#ffffff), `MidColor` (#eef6ff), `HighColor` (#fff0fa), `Roughness` (0.03) |
| 03 Film | `RainbowIntensity` (0.7), `ThinFilmAmount` (1), `ThinFilmMaxNm` (900), `ThinFilmIOR` (1.33) |
| 04 Bubble | `MinOpacity` (0.04), `FresnelPower` (3) |
| 05 Stylize | `ShadeColor` (#ffffff), `ShadeStrength` (0), `RimColor` (#ffffff), `RimIntensity` (0.5), `RimWidth` (0.15), `RimSoftness` (0.1), `RimLightSide` (0) |

- Pixel shader instructions: 619. 4 simplex per pixel (warp 1, terrain 3).
- Not ported: the prototype clear coat (0.5, 0.02); a Translucent material has no clear coat.

### MI_Planet_SoapBubble

- Parent: `M_Planet_Bubble`. No overrides. `visual-28` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_SoapBubble` and one orbit line (`MI_PlanetOrbit_SoapBubble_0`, #ffd6f0, intensity 0.8, radius 1.6, inclination 25°).
- Prototype: `Soap Bubble` (`tuning.ts`).

### MI_Planet_KawaiiTerra

- Parent: `M_Planet_Terrain`. No overrides now: all values are the parent defaults.

### MI_Planet_MochiMoon

- Parent: `M_Planet_Terrain`. Purpose: the base look of the rocky planets (Mercury, Venus, Mars); each planet has a child MI with this MI as its parent.
- `visual-2` in `DA_PlanetVisuals`.
- Overrides (all other values are the parent defaults):

| Group | Override |
|---|---|
| 01 Noise | `NoiseScale` 1.5, `Warp` 0.2 |
| 02 Terrain | `SeaLevel` 0, `Terrace` 0, `Bump` 1.2 |
| 03 Colors | `LowColor` #c9b8d8, `MidColor` #e8dcef, `HighColor` #fff6fb |
| 04 Surface | `LandRoughness` 0.85 |
| 05 Polar Cap | `PolarCapAmount` 0 |
| 06 Clouds | `Clouds` off |
| 07 Stylize | `ShadeColor` #9b7bff, `RimColor` #ffffff, `RimIntensity` 0.6, `RimWidth` 0.3, `RimLightSide` 0 |
| 08 Craters | `Craters` on, `CraterScale` 3, `CraterDensity` 0.75 |

- `CraterScale` and `CraterDensity` are different from the prototype (4, 0.55): here the craters are smaller relative to the cell, so fewer cells and a higher fraction are used.
- The prototype outline (inverted hull, 2 px, #5a3a6b) is not ported. The silhouette clarity comes from the rim (`RimIntensity` and `RimWidth` are higher than the prototype's 0.3 and 0.2; `RimLightSide` 0 puts the rim on the dark side too) and the atmosphere `Intensity`.

### MI_Planet_Mercury, MI_Planet_Venus, MI_Planet_Mars

- Parent: `MI_Planet_MochiMoon`. Parameters not listed come from it: a change to `MI_Planet_MochiMoon` changes all three planets.
- The values are initial values, for tuning later in the MIs. The prototype has no matching preset.

| MI | Visual | Override |
|---|---|---|
| `MI_Planet_Mercury` | `visual-3` | `LowColor` #8f8a9c, `MidColor` #c4bfd0, `HighColor` #f0ecf5, `CraterScale` 4, `CraterDensity` 0.9 |
| `MI_Planet_Venus` | `visual-4` | `LowColor` #d9a05a, `MidColor` #f2cf8a, `HighColor` #fff0c8, `Clouds` on, `CloudCover` 0.6, `CloudSoftness` 0.3, `CloudColor` #ffe2a0, `CloudSpeedDegPerSec` 2, `Craters` off |
| `MI_Planet_Mars` | `visual-5` | `LowColor` #b8553a, `MidColor` #e08a5c, `HighColor` #ffc9a8, `PolarCapAmount` 0.1, `CraterDensity` 0.4 |

- The Venus static switch combination (`Clouds` on, `Craters` off) is the same as the `M_Planet_Terrain` default, so it shares the shader permutation with Kawaii Terra (988 instructions). No new permutation is added.
- Mercury and Mars share the permutation with `MI_Planet_MochiMoon` (708 instructions).
- Mercury has no atmosphere: `Atmosphere.Material` in `DA_PlanetVisuals` is empty.

### M_Planet_GasGiant

- Purpose: the surface of the gas giants (Jupiter, Saturn). It is a copy of `M_Planet_Terrain` with the sea, clouds and craters removed; the height source is the bands.
- Settings, outputs and Custom Primitive Data are the same as `M_Planet_Terrain`, including the shading model From Material Expression and the `Coat` switch. Static switches: `Bevel` and `Sparkle` (both off; group `09 Toy`); `Coat` and `Subsurface` (both off; group `10 Finish`). No `ThinFilm` switch: no gas giant look uses it.
- Data flow:

```
MF_PlanetCoords ─ UnitPosition, PoleAxis ─→ MF_PlanetGasSurface(Time, parameters of 01 Noise, 02 Bands, 06 Storm) ─→ Height, StormTint, Noise
Height ─→ MF_PlanetHeightRamp(SeaLevel = 0) ─→ Color, Roughness, ReliefHeight
   └→ [static switch Bevel] MF_PlanetBevel(Color, Height, Terrace, TerraceCuts, BevelStrength)
      └→ MF_PlanetPolarCap(Terrain = Noise) ─→ Color ─→ lerp(·, StormColor, StormTint)
         ─→ × (1 − MF_PlanetRingShadow × RingShadow) ─→ Base Color
ReliefHeight ─→ MF_HeightToNormal, MF_HeightAO; Base Color ─→ MF_NPR_Stylized
   + [static switch Sparkle] MF_PlanetSparkle(UnitPosition, CameraVectorWS, VertexNormalWS, MF_SunDir.Direction, SparkleStrength)
   + [static switch Subsurface] MF_PlanetSubsurface(Normal, CameraVectorWS, MF_SunDir) ─→ Emissive Color
[static switch Coat] Default Lit / Clear Coat ─→ Shading Model; CoatAmount ─→ Clear Coat; CoatRoughness ─→ Clear Coat Roughness
```

- Parameters (the value in parentheses is the default, and also the value in `MI_Planet_GasGiant`):

| Group | Parameters |
|---|---|
| 01 Noise | `Seed` (0), `NoiseScale` (1.5), `Warp` (1), `Detail` (3), `CloseDetail` (4), `FlowSpeed` (0.02) |
| 02 Bands | `BandFrequency` (6), `BandPhase` (0), `BandTurbulence` (0.6), `BandVariation` (0.5), `BandSoftness` (0.3), `BandStretch` (3), `BandStreaks` (0.25), `BandPolarTurbulence` (1), `Terrace` (0), `TerraceCutLow` (0.42), `TerraceCutHigh` (0.6), `Bump` (0.3), `HeightAO` (0.3) |
| 03 Colors | `LowColor` (#b8704a), `MidColor` (#e8c9a0), `HighColor` (#fff3e0) |
| 04 Surface | `Roughness` (0.45) |
| 05 Polar Cap | `PolarCapAmount` (0, off), `PolarCapColor`, `PolarCapRoughness`, `PolarCapEdgeNoise`: used to tint the poles |
| 06 Storm | `StormAmount` (0, off), `StormLatitudeDeg` (-22), `StormLongitudeDeg` (0), `StormSizeEast` (0.25), `StormSizeNorth` (0.12), `StormColor` (#d9564a), `StormTwist` (7), `StormInfluence` (2), `StormEdgeSoftness` (0.3), `StormRimDarkness` (0.5), `StormSpinDegPerSec` (10) |
| 07 Stylize | `ShadeColor` (#7a6fb8), `ShadeStrength` (0.4), `RimColor` (#ffe6f0), `RimIntensity` (0.6), `RimWidth` (0.3), `RimSoftness` (0.1), `RimLightSide` (0) |

| 08 Ring | `RingShadow` (0, off): depth of the ring shadow on the planet. No MI overrides it; set it above 0 in an MI to bring the shadow back. The ring radii are not in the MI: `APlanet` writes them to Custom Primitive Data slots 12 (inner) and 13 (outer); they are 0 when there is no ring |
| 09 Toy | `Bevel` (switch, off), `BevelStrength` (1), `Sparkle` (switch, off), `SparkleStrength` (0.7) |
| 10 Finish | `Coat` (switch, off), `CoatAmount`, `CoatRoughness`, `Subsurface` (switch, off), `SubsurfaceColor`, `SubsurfaceOpacity` (see `M_Planet_Terrain`) |

- `FlowSpeed` 0.02: the band turbulence changes slowly. The prototype differential rotation (fast at the equator, slow at the poles) is not ported: the rotation angle increases with time without limit, and the pattern stretches into thin lines.
- With `Terrace` 1, `MF_PlanetHeightRamp` cuts the color into three flat steps (the method of the prototype `Pastel Ring Giant`).
- Cost: outside the storm range, 4 simplex; inside, 8 (see `MF_PlanetGasSurface`). Near the surface, each noise adds up to `CloseDetail` more. Pixel shader instructions: 1129 (1127 before `BandPhase`; 1109 before `CloseDetail` was added). This number counts both sides of the branch; it is not the number each pixel actually runs. GPU time not measured.
- `StormSpinDegPerSec` 10: one cycle (2 radians) takes about 11.5 seconds.
- The prototype clear coat is ported (`Coat`). Fuzz and anisotropy are not ported: on one pixel, the clear coat excludes the Cloth shading model (the legacy fuzz), and anisotropy needs a tangent input this material does not have.

### MI_Planet_GasGiant

- Parent: `M_Planet_GasGiant`. No overrides. Purpose: shared parent of all gas giants.

### MI_Planet_Jupiter

- Parent: `MI_Planet_GasGiant`. `visual-6` in `DA_PlanetVisuals`.
- Overrides: `BandFrequency` 7, `BandSoftness` 0.2, `StormAmount` 1, `StormLatitudeDeg` -22 (same as the default).
- The values are initial values, for tuning later in the MI.

### MI_Planet_Saturn

- Parent: `MI_Planet_GasGiant`. `visual-7` in `DA_PlanetVisuals`.
- Overrides: `BandFrequency` 9, `BandTurbulence` 0.3, `BandSoftness` 0.5, `BandStreaks` 0.15, `LowColor` #c9a86a, `MidColor` #ecd9a8, `HighColor` #fff6dc. No storm.
- The values are initial values, for tuning later in the MI.

### MI_Planet_Uranus

- Parent: `MI_Planet_GasGiant`. `visual-8` in `DA_PlanetVisuals`.
- Look: smooth, low contrast. Few bands with fully blended edges and three similar colors, so the result is a hazy gradient; `PolarCap` adds a light haze at the poles. No storm.
- Overrides:

| Group | Override |
|---|---|
| 01 Noise | `FlowSpeed` 0.005 |
| 02 Bands | `BandFrequency` 3, `BandTurbulence` 0.1, `BandVariation` 0.3, `BandSoftness` 0.5, `BandStreaks` 0.03 |
| 03 Colors | `LowColor` #8fd6d9, `MidColor` #a9e4e2, `HighColor` #c8f1ec |
| 05 Polar Cap | `PolarCapAmount` 0.3, `PolarCapColor` #dff7f2, `PolarCapEdgeNoise` 0.05 |
| 07 Stylize | `ShadeColor` #5f7fb8, `RimColor` #e6fffb |

### MI_Planet_Neptune

- Parent: `MI_Planet_GasGiant`. `visual-9` in `DA_PlanetVisuals`.
- Look: higher-contrast stripes, with stronger turbulence and flow than the other gas giants. The storm uses a dark `StormColor` and becomes the Great Dark Spot.
- Overrides:

| Group | Override |
|---|---|
| 01 Noise | `FlowSpeed` 0.06 |
| 02 Bands | `BandFrequency` 8, `BandTurbulence` 1.0, `BandSoftness` 0.2, `BandStreaks` 0.4 |
| 03 Colors | `LowColor` #1f3fae, `MidColor` #3f74e0, `HighColor` #9fd0ff |
| 06 Storm | `StormAmount` 1, `StormLatitudeDeg` -20, `StormSizeEast` 0.22, `StormSizeNorth` 0.14, `StormColor` #0d1b5e, `StormTwist` 8, `StormSpinDegPerSec` 20 |
| 07 Stylize | `ShadeColor` #3a2f9a, `RimColor` #bfe0ff |
| 08 Ring | `RingShadow` 0 (same as the default) |

- The values of both MIs are initial values, for tuning later in the MIs.

### MI_Planet_SunsetTerra

- Parent: `M_Planet_Terrain`. `visual-10` in `DA_PlanetVisuals`.
- Overrides: `NoiseScale` 1.3, `Warp` 0.3, `Detail` 4, `SeaLevel` 0.5, `Terrace` 0, `DeepColor` #16367a, `ShallowColor` #2f7fb8, `LowColor` #4f7a3a, `MidColor` #a8925a, `HighColor` #ece6dc, `OceanRoughness` 0.15, `LandRoughness` 0.8, `PolarCapAmount` 0.15, `CloudCover` 0.45, `CloudSoftness` 0.12, `CloudShadow` 0.8, `ShadeColor` #3a4aff, `ShadeStrength` 0.15, `RimIntensity` 0.
- `MI_PlanetAtmosphere_SunsetTerra`: `Color` #5fb0ff, `Intensity` 1.4, `Thickness` 0.1, `SunsetColor` #ff6a2a, `Sunset` 1.6.
- Prototype: `Sunset Terra` (`tuning.ts`). `FlowSpeed` stays 0 (the prototype has 0.03), the same rule as Kawaii Terra. `Detail` 4 also gives the clouds 4 octaves: 10 simplex per pixel.

### MI_Planet_MagmaCore

- Parent: `M_Planet_Terrain`. `visual-12` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_MagmaCore`.
- Overrides: `Clouds` off, `Magma` on, `NoiseScale` 1.4, `Warp` 0.6, `Detail` 2, `SeaLevel` 0, `Terrace` 0, `Bump` 1.2, `LowColor` #1a1016, `MidColor` #3a2228, `HighColor` #5e4040, `LandRoughness` 0.9, `PolarCapAmount` 0, `ShadeColor` #ff4a6a, `ShadeStrength` 0.15, `RimColor` #ff9a5a, `RimIntensity` 0.4, `RimWidth` 0.2, `RimSoftness` 0.1, `RimLightSide` -0.5. The `09 Magma` values are the material defaults.
- `MI_PlanetAtmosphere_MagmaCore`: `Color` #ff6a3a, `Intensity` 0.7.
- Prototype: `Magma Core` (`tuning.ts`). `FlowSpeed` stays 0 (the prototype has 0.03): the cracks move with `Time` without it.
- Cost: 821 pixel shader instructions; 4 simplex per pixel at `Detail` 2 (warp 1, terrain 2, cracks 1).

### MI_Planet_AceOpsNight

- Parent: `M_Planet_Terrain`. `visual-13` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_AceOpsNight`.
- Overrides: `CityLights` on, `NoiseScale` 1.4, `Warp` 0.35, `Detail` 2, `SeaLevel` 0.48, `Terrace` 0, `DeepColor` #0b1a33, `ShallowColor` #1d3a66, `LowColor` #2a3d4a, `MidColor` #4a5a5a, `HighColor` #8a9aa0, `OceanRoughness` 0.15, `LandRoughness` 0.8, `PolarCapAmount` 0.12, `PolarCapColor` #cfe0ea, `CloudCover` 0.35, `CloudSoftness` 0.2, `CloudColor` #e8eef5, `ShadeColor` #3a4aff, `ShadeStrength` 0.1, `RimColor` #7fd8ff, `RimIntensity` 0.6, `RimWidth` 0.2, `RimSoftness` 0.1, `RimLightSide` 0.7. The `10 City Lights` values are the material defaults.
- `MI_PlanetAtmosphere_AceOpsNight`: `Color` #4fb6ff, `Intensity` 1.5, `Thickness` 0.08.
- Prototype: `Ace Ops Night` (`tuning.ts`). The axial tilt (23.4°) and the spin belong to the planet actor, not to the visual. The two orbit lines: `MI_PlanetOrbit_AceOpsNight_0/_1`.
- Cost: 1176 pixel shader instructions; 7 simplex per pixel at `Detail` 2 (warp 1, terrain 2, clouds 2, cloud shadow 1, city regions 1).

### MI_Planet_MachineStar

- Parent: `M_Planet_Machine`. `visual-14` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_MachineStar`.
- Overrides: `Clouds` off, `CityLights` on, `NeonSeams` on, `NoiseScale` 1.4, `Warp` 0.3, `Detail` 2, `SeaLevel` 0, `Terrace` 0, `Bump` 1.2, `LowColor` #5a6170, `MidColor` #8a919e, `HighColor` #c9ced8, `LandRoughness` 0.4, `PolarCapAmount` 0, `CityColor` #9fe8ff, `CityIntensity` 2, `CityDensity` 0.5, `ShadeColor` #4a5aff, `ShadeStrength` 0.2, `RimColor` #9fe8ff, `RimIntensity` 0.6, `RimWidth` 0.2, `RimSoftness` 0.1, `RimLightSide` -0.6. The `11 Panels` and `12 Neon` values are the material defaults.
- `MI_PlanetAtmosphere_MachineStar`: `Color` #5fd8ff, `Intensity` 0.3.
- Prototype: `Machine Star` (`tuning.ts`). Clear coat is not ported. The orbit lines: `MI_PlanetOrbit_MachineStar_0/_1`.
- Cost: 924 pixel shader instructions.

### MI_Planet_AegisFortress

- Parent: `M_Planet_Machine`. `visual-15` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_AegisFortress`.
- Overrides: `Clouds` off, `CityLights` on, `NoiseScale` 1.4, `Warp` 0.3, `Detail` 2, `SeaLevel` 0, `Terrace` 0, `LowColor` #4a5266, `MidColor` #7a8396, `HighColor` #b8c0d0, `LandRoughness` 0.4, `PolarCapAmount` 0, `PanelScale` 10, `PanelSeam` 0.005, `PanelMetallic` 0.8, `CityIntensity` 3, `CityDensity` 0.5, `ShadeColor` #4a5aff, `ShadeStrength` 0.2, `RimColor` #9fe8ff, `RimIntensity` 0.4, `RimWidth` 0.2, `RimSoftness` 0.1, `RimLightSide` -0.6. `CityColor` is the material default (#ffb35a).
- `MI_PlanetAtmosphere_AegisFortress`: `Color` #5fd8ff, `Intensity` 0.3.
- Prototype: `Aegis Fortress` (`tuning.ts`). The shield: `MI_PlanetShield_AegisFortress`; the orbit lines: `MI_PlanetOrbit_AegisFortress_0/_1`.
- Cost: 908 pixel shader instructions.

### MI_Planet_CandyGasGiant

- Parent: `MI_Planet_GasGiant`. `visual-11` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_CandyGasGiant` and `MI_PlanetRing_CandyGasGiant` (`InnerRadius` 1.45, `OuterRadius` 2.5, `Thickness` 0.01).
- Overrides: `NoiseScale` 2.1, `Warp` 1, `Detail` 2, `FlowSpeed` 0.03, `BandFrequency` 7, `BandTurbulence` 0.8, `BandVariation` 0, `BandSoftness` 0.5, `BandStretch` 1, `BandStreaks` 0, `BandPolarTurbulence` 0, `Bump` 0, `HeightAO` 0.75, `Roughness` 0.55, `LowColor` #ffd1e8, `MidColor` #c9a8ff, `HighColor` #fff3c4, `ShadeColor` #9b7bff, `ShadeStrength` 0.45, `RimColor` #ffd6f0, `RimIntensity` 0.4, `RimWidth` 0.2, `RimSoftness` 0.1, `RimLightSide` 0.5.
- Mapping from the prototype `Candy Gas Giant` (`tuning.ts`):
  - The prototype bands are `sin` stripes: `BandVariation` 0 (alternate) and `BandSoftness` 0.5 (smooth wave) give the same shape.
  - The prototype samples the band noise at `NoiseScale × 1.5` without stretch: `NoiseScale` 2.1, `BandStretch` 1.
  - The prototype ring shadow on the planet (0.7 × ring opacity 0.85) is off: `RingShadow` stays at the default 0.
  - Fuzz and differential rotation are not ported.
- `MI_PlanetAtmosphere_CandyGasGiant`: `Color` #ffb8e6, `Intensity` 0.8, `Thickness` 0.1.
- `MI_PlanetRing_CandyGasGiant`: `InnerColor` #ffe9f4, `OuterColor` #b9a4ff, `Opacity` 0.85, `PlanetShadow` 0.7.

### MI_Planet_CandyCircuit

- Parent: `MI_Planet_GasGiant`. `visual-16` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_CandyCircuit` and `MI_PlanetRing_CandyCircuit` (`InnerRadius` 1.35, `OuterRadius` 2.1, `Thickness` 0.01).
- Overrides: `Bevel` on, `Sparkle` on, `NoiseScale` 2.1, `Warp` 0.35, `Detail` 2, `FlowSpeed` 0.03, `BandFrequency` 4, `BandTurbulence` 0.25, `BandVariation` 0, `BandSoftness` 0.5, `BandStretch` 1, `BandStreaks` 0, `BandPolarTurbulence` 0, `Terrace` 1, `Bump` 0.8, `HeightAO` 0.75, `Roughness` 0.3, `LowColor` #ff8fc0, `MidColor` #fff3d0, `HighColor` #6fd8f0, `ShadeColor` #a070d0, `ShadeStrength` 0.12, `RimColor` #ffe0f4, `RimIntensity` 0.6, `RimWidth` 0.22, `RimSoftness` 0.06, `RimLightSide` 0.5. `BevelStrength` 1 and `SparkleStrength` 0.7 are the material defaults.
- `MI_PlanetAtmosphere_CandyCircuit`: `Color` #ffd0ec, `Intensity` 0.6.
- `MI_PlanetRing_CandyCircuit`: `InnerColor` #fff3d0, `OuterColor` #ff9ed0, `Opacity` 0.85, `PlanetShadow` 0.7.
- Prototype: `Candy Circuit` (Toy Squadron v4.0, `galleryPresets.ts`). The same band mapping as `MI_Planet_CandyGasGiant`. Not ported: the toon diffuse (`toonness` 0.5), clear coat, the band speed (differential rotation). The orbit lines: `MI_PlanetOrbit_CandyCircuit_0/_1`.
- Cost: 1200 pixel shader instructions (`M_Planet_GasGiant` without the switches: 1127). Measured before `10 Finish` and `BandPhase` were added.

### MI_Planet_FrostCrystal

- Parent: `M_Planet_Terrain`. `visual-19` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_FrostCrystal`.
- Overrides: `Coat` on, `ThinFilm` on, `NoiseScale` 1.4, `Warp` 0.35, `Detail` 2, `SeaLevel` 0.45, `OceanRoughness` 0.05, `LandRoughness` 0.25, `PolarCapAmount` 0.3, `CloudCover` 0.2, `CoatAmount` 0.6, `CoatRoughness` 0.05, `ThinFilmAmount` 0.8, `ThinFilmMaxNm` 500, `DeepColor` #2a3c8f, `ShallowColor` #6fb8ff, `LowColor` #8fc4ff, `MidColor` #c8e4ff, `HighColor` #ffffff, `PolarCapColor` #ffffff, `CloudColor` #e8f0ff, `ShadeColor` #6b5cff, `ShadeStrength` 0.35, `RimColor` #d6a8ff, `RimIntensity` 0.8, `RimWidth` 0.3, `RimSoftness` 0.2, `RimLightSide` 0.
- Prototype: `Frost Crystal` (`galleryPresets.ts`). The thin film is an emissive approximation (see `MF_PlanetThinFilm`); its effect is weak.
- Cost: 1029 pixel shader instructions.

### MI_Planet_StrawberryMilk

- Parent: `M_Planet_Terrain`. `visual-20` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_StrawberryMilk` and one orbit line (`MI_PlanetOrbit_StrawberryMilk_0`).
- Overrides: `Clouds` off, `Marble` on, `Coat` on, `Subsurface` on, `Warp` 1, `Detail` 2, `FlowSpeed` 0.12, `SeaLevel` 0, `Terrace` 0, `Bump` 0.3, `LandRoughness` 0.3, `PolarCapAmount` 0, `MarbleFrequency` 3, `CoatAmount` 1, `CoatRoughness` 0.05, `SubsurfaceColor` #5a1a2a, `SubsurfaceOpacity` 0.4, `LowColor` #ff8fb8, `MidColor` #fff0f5, `HighColor` #ff5c93, `ShadeColor` #b45cff, `ShadeStrength` 0.35, `RimColor` #ffffff, `RimIntensity` 0.5, `RimWidth` 0.25, `RimLightSide` 0.
- `FlowSpeed` 0.12: the marble stripes flow slowly, like stirred milk.
- Prototype: `Strawberry Milk` (`galleryPresets.ts`).
- Cost: 688 pixel shader instructions.

### MI_Planet_GachaCapsule

- Parent: `MI_Planet_GasGiant`. `visual-21` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_GachaCapsule` and one orbit line (`MI_PlanetOrbit_GachaCapsule_0`). No ring.
- Overrides: `Bevel` on, `Sparkle` on, `Coat` on, `Subsurface` on, `NoiseScale` 2.1, `Warp` 0.35, `Detail` 2, `FlowSpeed` 0.03, `BandFrequency` 0.5, `BandPhase` 0.5, `BandTurbulence` 0, `BandVariation` 0, `BandSoftness` 0.5, `BandStretch` 1, `BandStreaks` 0, `BandPolarTurbulence` 0, `Terrace` 1, `Bump` 1, `HeightAO` 0.75, `Roughness` 0.22, `BevelStrength` 1, `SparkleStrength` 0.5, `CoatAmount` 1, `CoatRoughness` 0.1, `SubsurfaceColor` #7a1a2a, `SubsurfaceOpacity` 0.5, `LowColor` #fff6ee, `MidColor` #ffd23f, `HighColor` #ff4f6a, `ShadeColor` #b070c8, `ShadeStrength` 0.12, `RimColor` #ffe8ee, `RimIntensity` 0.6, `RimWidth` 0.22, `RimSoftness` 0.06, `RimLightSide` 0.5.
- Band mapping: `BandFrequency` 0.5 with `BandPhase` 0.5 makes one smooth band from pole to pole, so the `Terrace` cuts give a red top, a yellow seam and a cream bottom, like a capsule toy. Without `BandPhase`, `BandFrequency` 0.5 gives two halves that are the same.
- Prototype: `Gacha Capsule` (`galleryPresets.ts`). Not ported: the toon diffuse.
- Cost: 1222 pixel shader instructions.

### MI_Planet_Ice

- Parent: `M_Planet_Terrain`. `visual-22` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_Ice`.
- Overrides: `Clouds` off, `Cells` on, `Coat` on, `Subsurface` on, `NoiseScale` 1.5, `Warp` 0.35, `Detail` 2, `SeaLevel` 0, `Terrace` 1, `LandRoughness` 0.18, `PolarCapAmount` 0.4, `CellScale` 4, `CellCracks` 1, `CellCrackWidth` 0.05, `CellColor` #6a90c8, `CoatAmount` 0.6, `CoatRoughness` 0.05, `SubsurfaceColor` #3a6ea8, `SubsurfaceOpacity` 0.4, `LowColor` #cfe8ff, `MidColor` #a8d0f0, `HighColor` #a8d0f0, `ShadeColor` #7fa0e0, `ShadeStrength` 0.3, `RimColor` #cff4ff, `RimIntensity` 0.6, `RimWidth` 0.22, `RimSoftness` 0.06, `RimLightSide` 0.5.
- Prototype: `Ice` (Stylized PBR v2.0, `galleryPresets.ts`). `ShadeStrength` 0.3 stands in for the prototype toon value 0.3; the toon diffuse is not ported.
- Cost: 822 pixel shader instructions.

### MI_Planet_Jelly

- Parent: `M_Planet_Terrain`. `visual-23` in `DA_PlanetVisuals`, with `MI_PlanetAtmosphere_Jelly`.
- Overrides: `Clouds` off, `Cells` on, `Coat` on, `Subsurface` on, `NoiseScale` 2, `Warp` 0.6, `Detail` 2, `FlowSpeed` 0.1, `Bump` 0.5, `SeaLevel` 0, `Terrace` 0, `LandRoughness` 0.25, `PolarCapAmount` 0, `CellScale` 2.6, `CellDots` 1, `CellDotSize` 0.36, `CellShape` 2 (hearts), `CellColor` #fff0f8, `CoatAmount` 1, `CoatRoughness` 0.03, `SubsurfaceColor` #ff4f9a, `SubsurfaceOpacity` 0.2, `LowColor` #ff8fc8, `MidColor` #ffc0e0, `HighColor` #ffc0e0, `ShadeColor` #c070b0, `ShadeStrength` 0.3, `RimColor` #ffe0f0, `RimIntensity` 0.6, `RimWidth` 0.22, `RimSoftness` 0.06, `RimLightSide` 0.5.
- `FlowSpeed` 0.1: the jelly body flows; the hearts stay fixed to the surface.
- Prototype: `Jelly` (Stylized PBR v2.0, `galleryPresets.ts`). The toon diffuse is not ported.
- Cost: 822 pixel shader instructions.

### MI_PlanetAtmosphere_Jupiter, MI_PlanetAtmosphere_Saturn, MI_PlanetAtmosphere_Uranus, MI_PlanetAtmosphere_Neptune

- Parent: `M_PlanetAtmosphere`.
- Jupiter: `Color` #ffd9b0, `Intensity` 0.8.
- Saturn: `Color` #f2e2bc, `Intensity` 0.8.
- Uranus: `Color` #a8ece8, `Intensity` 1.0, `Thickness` 0.13, `Density` 0.1, `SunsetColor` #d0f0ff, `Sunset` 0.3. `Thickness` 0.13 needs `ShellExtent` 1.39; it is 1.4 now.
- Neptune: `Color` #4f8cff, `Intensity` 1.0, `SunsetColor` #9a8cff.

### M_PlanetRing

- Purpose: the planet ring. `APlanet::ApplyRing` creates it when `Visuals[n].Ring.Material` in `DA_PlanetVisuals` is set. It is independent of `Glow` and `Atmosphere`.
- Settings: Surface, Unlit, Translucent, `Disable Depth Test` on, not Two Sided.
- `.ush`: `PlanetRingVolume` (`PlanetRing.ush`). No separate MF; the light comes from `MF_SunDir`.
- Mesh: the engine `/Engine/BasicShapes/Cylinder`, flattened into a thin cylinder. It is only the ray march volume; the material cuts it into a ring by radius, so no ring mesh is needed. The cylinder center (where the planet is) is transparent, but the shader still runs there.
- Component settings (set in C++):
  - Size: cylinder radius = planet radius × `Ring.OuterRadius`; height = planet radius × `Ring.Thickness`.
  - Direction: the cylinder axis is aligned to `SpinAxis`, so the ring is in the equatorial plane. The ring does not follow the spin.
  - `SetReverseCulling(true)`: only the back faces are drawn. When the camera is inside the ring, the front faces are behind the camera, but the back faces are still on screen.
  - `TranslucentSortPriority` 1: the ring and the atmosphere shell have the same center, so the engine cannot sort them by distance; the ring draws after the atmosphere and covers the atmosphere light.
  - No collision, casts no shadow.
- Fields in `DA_PlanetVisuals`:

| Field | Default | Description |
|---|---|---|
| `Ring.Material` | Empty | Empty = no ring |
| `Ring.InnerRadius` | 1.35 | Inner radius ÷ planet radius |
| `Ring.OuterRadius` | 2.15 | Outer radius ÷ planet radius. If it is not more than `InnerRadius`, no ring is created |
| `Ring.Thickness` | 0.06 | Thickness (bottom surface to top surface) ÷ planet radius |

- Custom Primitive Data (`APlanet::ApplyScaleAndCollision` and `ApplySunLight` write it to the ring):

| Slot | Content |
|---|---|
| 0 | Planet radius (world units). If it is less than 1 (Material Editor preview), the default ring is used: 1.35 to 2.15, thickness 0.3 |
| 4–6, 8–10 | Sun direction and illuminance, see `MF_SunDir` |
| 12, 13 | Inner and outer ring radius (planet radii). The same values are also written to slots 12 and 13 of the planet surface, for `MF_PlanetRingShadow` |
| 14 | Ring thickness (planet radii) |

- Parameters (the value in parentheses is the default, and also the value in `MI_PlanetRing_Saturn`):

| Group | Parameter | Description |
|---|---|---|
| 01 Look | `InnerColor` (#f2e2bc), `OuterColor` (#cdb48a) | Color from inside to outside |
| | `Opacity` (0.8) | Opacity at the densest position, for a path straight through the thickness; a slanted view is more opaque |
| | `OpacityLimit` (0.75) | Multiplies the final opacity, after the ray march and the distance fog. At any view angle, at least 1 − `OpacityLimit` of the background shows through. No MI overrides it: change it here to tune all rings |
| | `Seed` (0) | Moves the density stripes |
| | `GapPosition` (0.62), `GapWidth` (0.025) | Position and half-width of one gap, as a fraction of the ring width |
| | `PlanetShadow` (0.7) | Light removed by the planet shadow |
| 02 Ringlets | `RingletCount` (0) | Number of ringlets. 0 = one continuous ring (the density stripes above); 1 or more = many ringlets with empty space between them |
| | `RingletWidth` (0.25) | Ringlet width as a fraction of one cell (ring width ÷ `RingletCount`) |
| | `RingletVariation` (0.6) | How much the position, width and brightness of each ringlet vary randomly by `Seed`. 0 = evenly spaced and identical |
| 03 Arcs | `ArcCount` (0) | Number of arcs on the outermost ringlet. 0 = the ringlet is complete |
| | `ArcLengthDeg` (8), `ArcGapDeg` (4) | Length of each arc, and the gap between two arcs (angle around the planet). The arcs are next to each other, grouped on one side of the circle |
| | `ArcFaintness` (0.3) | Opacity of the outermost ringlet outside the arcs, as a fraction of the arcs |
| | `ArcSpeedDegPerSec` (0) | Speed of the arcs around the planet |

- Behavior (ringlets and arcs, `PlanetRingletOpacity`):
  - The ring width is split into `RingletCount` cells, one ringlet per cell. Position, width and brightness come from one integer hash per cell (`PlanetHashCell`).
  - Ringlet mode has no density stripes and no inner/outer edge fade; set `GapWidth` to 0.
  - Sample filtering: each sample covers a distance along the radius (the larger of the radius change this step crosses along the view ray, and one pixel size). When a ringlet is narrower than this distance, the output is the covered fraction, not a random on or off. When this distance reaches one cell, the output is the average ringlet coverage. So at long distance and low view angles, the ringlets fade into an even ring and do not flicker.
  - The arcs affect only the outermost ringlet, and `RingletVariation` does not change the brightness of that ringlet. The angle is measured with `atan2` on two directions perpendicular to the ring axis; the start is an arbitrary but fixed direction. The transition at each arc end is 1.5° wide (`PlanetRingArcEdgeDeg`).
  - The arcs are not filtered by angle: an arc shorter than one pixel flickers.

- Behavior:
  - Ray march (`PlanetRingVolume`):
    - `PlanetRingRaySpan` calculates the part of the view ray inside the slab (between the two surfaces) and inside the outer radius.
    - This part is split into 16 steps. Each step gets the color and density at its position from `PlanetRingMaterial`, accumulated from near to far.
    - `Opacity` is the opacity for a path straight through the full thickness. Each step takes a share equal to its length as a fraction of the thickness. So from directly above, the result is the same as with no thickness; at lower view angles, the path is longer and the ring is more opaque.
    - Each pixel offsets the sample positions with `InterleavedGradientNoise`, and TAA averages them; without it, the long paths seen from the side show sample stripes.
  - Occlusion: the material has no depth test. Sampling stops at the `SceneDepth` distance (depth of opaque objects), so planets, ships and other opaque objects correctly occlude the ring.
  - The position across the ring width, `Across` (inner edge 0, outer edge 1), sets the color, the density (sum of two `sin`) and the gap.
  - Lighting: `albedo × illuminance ÷ π × (0.6 + 0.4 × |N·L|)`. Both sides are lit; the contrast is low.
  - Planet shadow: a ray goes from the sample position toward the sun, and the shader measures its closest distance to the planet center; if it is less than the planet radius, the sample is in shadow.
- Limits:
  - No self-shadow inside the ring.
  - No depth sorting between the ring and other translucent objects (effects).
  - The ring shadow on the planet (`MF_PlanetRingShadow`) ignores the thickness.
  - Shadows from other planets do not affect it.
- Cost: 380 pixel shader instructions (the loop counted once; actually 16 calls to `PlanetRingMaterial`); no noise texture. Ringlets and arcs are dynamic parameters, not static switches: there is one shader permutation only, and a branch skips them when `RingletCount` is 0.
- Prototype equivalent: `RING_FRAGMENT`. `GapPosition`, `GapWidth` and `PlanetShadow` are fixed values in the prototype; the fixed ambient light the prototype adds is not ported. The thickness and the ray march are not in the prototype.

### MI_PlanetRing_Saturn

- Parent: `M_PlanetRing`. No overrides. `visual-7` in `DA_PlanetVisuals`: `InnerRadius` 1.35, `OuterRadius` 2.15, `Thickness` 0.06.

### MI_PlanetRing_Uranus

- Parent: `M_PlanetRing`. `visual-8` in `DA_PlanetVisuals`: `InnerRadius` 1.6, `OuterRadius` 2.0, `Thickness` 0.01.
- Overrides: `InnerColor` #9fb4b8, `OuterColor` #c8dcde, `Opacity` 0.6, `GapWidth` 0, `RingletCount` 13, `RingletWidth` 0.25, `RingletVariation` 0.6.

### MI_PlanetRing_Neptune

- Parent: `M_PlanetRing`. `visual-9` in `DA_PlanetVisuals`: `InnerRadius` 1.7, `OuterRadius` 2.5, `Thickness` 0.01.
- Overrides: `InnerColor` #5a6f9a, `OuterColor` #8fa8d0, `Opacity` 0.25, `GapWidth` 0, `RingletCount` 5, `RingletWidth` 0.2, `RingletVariation` 0.6, `ArcCount` 4, `ArcLengthDeg` 8, `ArcGapDeg` 4, `ArcFaintness` 0.3, `ArcSpeedDegPerSec` 2.
- The ring is dim on purpose; at normal exposure the arcs are only a little brighter than the rest. To make the arcs clear, decrease `ArcFaintness`.

### M_PlanetOrbit

- Purpose: one orbit line, a thin glowing circle around the planet with pulses that run along it. `APlanet::ApplyOrbitLines` creates one component per `Visuals[n].OrbitLines[i]` in `DA_PlanetVisuals` that has a `Material`. The lines do not spin with the planet.
- Settings: Surface, Unlit, Additive, Two Sided, `Disable Depth Test` on.
- `.ush`: `PlanetOrbitLine` (`PlanetOverlay.ush`). One Custom node in the material; no MF.
- Mesh: the engine `/Engine/BasicShapes/Cylinder`, flattened into a thin carrier (radius = line radius × 1.15, half height = 0.02 planet radii). The carrier is only the area where the shader runs; the line itself is drawn by the shader, so it has no mesh facets.
- Component settings (set in C++, `APlanet::ApplyOrbitLineShapes`):
  - Direction: the carrier axis starts on `SpinAxis` (the equator plane), turns by `YawDeg` around `SpinAxis`, then tilts by `InclinationDeg`.
  - No collision, casts no shadow.
- Fields in `DA_PlanetVisuals` (`Visuals[n].OrbitLines[i]`):

| Field | Default | Description |
|---|---|---|
| `Material` | Empty | Empty = no line. One MI per line: the MI holds the colour and the pulses |
| `Radius` | 1.6 | Line radius ÷ planet radius |
| `InclinationDeg` | 0 | Tilt of the line plane away from the equator |
| `YawDeg` | 0 | Turn of the tilted plane around the spin axis |

- Custom Primitive Data:

| Slot | Parameter | Content |
|---|---|---|
| 0 | `BodyRadius` | Planet radius (world units). If it is less than 1 (Material Editor preview), a default line at 0.5 × object radius is drawn |
| 1 | `LineRadius` | `Radius` from the DA |
| 2 | — | Carrier half height (planet radii); written by C++, not read by the material |

- Parameters (the value in parentheses is the default, from the prototype `tuning.ts`):

| Group | Parameter | Description |
|---|---|---|
| 01 Look | `Color` (#7fd8ff) | Line colour |
| | `Intensity` (1) | Brightness multiplier |
| | `Pulses` (2) | Pulses per turn |
| | `PulseLength` (0.35) | Fraction of the gap between two pulses that one pulse covers |
| | `SpeedDegPerSec` (45) | Pulse speed around the planet. Negative = the other direction; the bright head always leads |
| | `Phase` (0) | Shift of the pulses, in fractions of the gap between two pulses |

- Behavior:
  - Only back faces draw (`TwoSidedSign`; front faces return 0). Back faces stay on screen when the camera is inside the carrier, so this has the same effect as the ring's reverse culling, without a C++ change.
  - Closest approach: the line is a thin tube around a circle. For each pixel, the shader finds the view ray's closest approach to the circle from three start points: where the ray crosses the line plane, and where it crosses the cylinder of the line radius (two points). Each start point is refined to the closest approach to the circle's tangent line, and the distance to the circle is then measured exactly. So the line keeps its width when it is seen edge-on.
  - Width: half width 0.0067 planet radii (the prototype tube). The drawn width is never less than 1.5 pixels (`PlanetOrbitMinPixels`); when the line is drawn wider than its true width, its brightness is divided by the same factor, so a far line fades instead of breaking up.
  - Brightness: `Color × Intensity × (0.15 + 3 × Pulse²) × coverage`. `Pulse = smoothstep(1 − PulseLength, 1, frac((Turn − Time × Speed) × Pulses + Phase))`, where `Turn` is the angle around the line (0 to 1, measured from the carrier's local X axis) and `Speed = SpeedDegPerSec ÷ 360`.
  - Occlusion: the material has no depth test. The closest approach is accepted only between the camera and the `SceneDepth` distance, so planets and ships hide the part of the line behind them.
- Limits:
  - Default `TranslucentSortPriority` (0). Against the atmosphere shell (same centre), the draw order is not fixed; with additive blending this changes the result only where the atmosphere covers the line.
  - The 0.15 base glow between pulses is a fixed value (the prototype `uBase`).
- Cost: 340 pixel shader instructions on the back faces; the front faces return at once.
- Prototype equivalent: `ORBIT_FRAGMENT` on a torus mesh. The prototype gives each line its layout (tilt factor 1, −0.75, 0.4; yaw 0°, 60°, 120°; phase 0, 0.33, 0.66), and makes line `i` run at `(−1)^i × (1 − 0.2 i)` times the speed. In UE these values are baked into the DA fields and the MI of each line.

### MI_PlanetOrbit_*

One MI per line; parent `M_PlanetOrbit`. Line `_0` and `_1` of each look follow the prototype layout above.

| MI | `Color` | `Intensity` | `Pulses` | `PulseLength` | `SpeedDegPerSec` | `Phase` | DA `Radius` / `InclinationDeg` / `YawDeg` |
|---|---|---|---|---|---|---|---|
| `MI_PlanetOrbit_AceOpsNight_0` | #7fd8ff | 0.8 | 1 | 0.35 | 45 | 0 | 1.6 / 25 / 0 (`visual-13`) |
| `MI_PlanetOrbit_AceOpsNight_1` | #ffb35a | 0.8 | 1 | 0.35 | −36 | 0.33 | 1.95 / −18.75 / 60 |
| `MI_PlanetOrbit_MachineStar_0` | #5fd8ff | 1 | 4 | 0.2 | 90 | 0 | 1.5 / 25 / 0 (`visual-14`) |
| `MI_PlanetOrbit_MachineStar_1` | #ffb35a | 1 | 4 | 0.2 | −72 | 0.33 | 1.85 / −18.75 / 60 |
| `MI_PlanetOrbit_AegisFortress_0` | #ffb35a | 1 | 2 | 0.35 | 45 | 0 | 1.7 / 25 / 0 (`visual-15`) |
| `MI_PlanetOrbit_AegisFortress_1` | #5fd8ff | 1 | 2 | 0.35 | −36 | 0.33 | 2.05 / −18.75 / 60 |
| `MI_PlanetOrbit_CandyCircuit_0` | #6ff0ff | 1 | 5 | 0.5 | 70 | 0 | 2.3 / 8 / 0 (`visual-16`) |
| `MI_PlanetOrbit_CandyCircuit_1` | #ffe066 | 1 | 5 | 0.5 | −56 | 0.33 | 2.5 / −6 / 60 |
| `MI_PlanetOrbit_StrawberryMilk_0` | #ffffff | 0.8 | 2 | 0.35 | 45 | 0 | 1.6 / 25 / 0 (`visual-20`) |
| `MI_PlanetOrbit_GachaCapsule_0` | #ffe066 | 1 | 4 | 0.35 | 45 | 0 | 1.4 / 20 / 0 (`visual-21`) |
| `MI_PlanetOrbit_SoapBubble_0` | #ffd6f0 | 0.8 | 2 | 0.35 | 45 | 0 | 1.6 / 25 / 0 (`visual-28`) |

### M_PlanetShield

- Purpose: the hexagon energy shield, a glowing shell of hexagons around the planet. `APlanet::ApplyShield` creates it when `Visuals[n].Shield.Material` in `DA_PlanetVisuals` is set. It does not spin with the planet.
- Settings: Surface, Unlit, Additive, Two Sided, depth test on (the planet hides the far side of the shell).
- `.ush`: `PlanetShieldGlow` (`PlanetOverlay.ush`). One Custom node in the material; no MF.
- Mesh: the planet's own mesh, scaled by `Shield.Radius` (`FitCentered`). No collision, casts no shadow.
- Fields in `DA_PlanetVisuals`:

| Field | Default | Description |
|---|---|---|
| `Shield.Material` | Empty | Empty = no shield |
| `Shield.Radius` | 1.35 | Shell radius ÷ planet radius |

- Custom Primitive Data: slots 0–2 = `PoleAxis` (the spin axis, in the component's local space). If its squared length is less than 0.5 (Material Editor preview), +Z is used.
- Parameters (the value in parentheses is the default):

| Group | Parameter | Description |
|---|---|---|
| 01 Look | `Color` (#5fd8ff) | Shield colour |
| | `Intensity` (1) | Brightness multiplier |
| | `HexCount` (24) | Hexagons around the equator. Rounded to an integer, so the grid wraps without a seam |
| | `HitRate` (0.5) | Impacts per second. 0 = no impacts |

- Behavior:
  - Hexagon grid: on the latitude-longitude grid around `PoleAxis` (rows with alternate offset). The hexagons fade out above 0.8 of the latitude (`|dot(Direction, PoleAxis)|` from 0.8 to 0.97), where this grid squeezes.
  - Border width 0.05 grid units. The anti-aliasing width comes from the direction change per pixel, not from `fwidth` of the grid (the `atan2` seam would show as a line); towards the poles it grows with 1 ÷ cos(latitude). When the border is narrower than a pixel, its brightness is divided by the same factor (`PlanetThinLine`).
  - Glow: `Fresnel × 0.5 + Border × Polar × (0.12 + 0.6 × Fresnel) × (0.6 + 0.4 × Shimmer) + Flash × (0.4 + 1.2 × Border)`, then × `Color × Intensity`. `Fresnel = (1 − |N·V|)^2.5`, with N = the direction from the shell centre (the shell is a sphere).
  - Shimmer: each hexagon has a random phase (`PlanetHashCell` of the cell index; the index wraps with the grid, so the hexagon on the seam has one phase); speed 1.5 rad/s.
  - Impacts: every 1 ÷ `HitRate` seconds, a random direction is chosen (`PlanetHashCell` of the impact number); a ring of lit hexagons grows from it to 1.4 rad and fades out.
  - Both faces draw and add: the far side of the shell shows through the near side, as in the prototype.
- Limits: the mesh must be a sphere centred on its pivot (the planet mesh). The impact is not linked to gameplay.
- Cost: 274 pixel shader instructions.
- Prototype equivalent: `SHIELD_FRAGMENT`. The `sin`-based hashes are replaced by `PlanetHashCell`; the border anti-aliasing is new.

### MI_PlanetShield_AegisFortress

- Parent: `M_PlanetShield`. `visual-15` in `DA_PlanetVisuals`: `Shield.Radius` 1.35.
- Overrides: `Color` #5fd8ff, `Intensity` 1.2, `HexCount` 24, `HitRate` 0.6.

### M_PlanetAtmosphere

- Purpose: the atmosphere shell drawn outside the planet. `APlanet::ApplyAtmosphere` creates the shell: it shows only when `Visuals[n].Atmosphere.Material` in `DA_PlanetVisuals` is set, and its size is `ShellExtent` times the planet. It is independent of the old `Glow` shell.
- Settings: Surface, Unlit, Additive, `Disable Depth Test` on.
- `.ush`: `PlanetAtmosphereScattering` (`PlanetAtmosphere.ush`). No separate MF; the light comes from `MF_SunDir`.
- Shell component settings (set in C++, not in the material):
  - Reverse culling: only the back faces of the shell are drawn, so the atmosphere stays visible after the camera enters the shell.
  - Because the back faces are behind the planet, the material has no depth test, and the shader handles occlusion itself (see "Behavior").
- Custom Primitive Data (`APlanet::ApplyScaleAndCollision` writes it to the shell):

| Slot | Content |
|---|---|
| 0 | Planet radius (world units). If it reads less than 1 (for example, the Material Editor preview), `ObjectRadius × 0.714` is used, that is, the shell is assumed to be 1.4 times the planet |
| 4–6, 8–10 | Sun direction and illuminance, see `MF_SunDir` |

- Parameters (the value in parentheses is the Kawaii Terra value, and also the material default):

| Group | Parameter | Description |
|---|---|---|
| 01 Look | `Color` (#7fd8ff) | Scattering color on the day side |
| | `Intensity` (1.2) | Brightness when the optical depth is saturated, relative to a 3 lux light |
| | `Thickness` (0.12) | Visible atmosphere thickness above the surface (planet radii). `ShellExtent` must be more than `1 + 3 × Thickness` |
| | `Density` (0.06) | How fast the haze saturates: larger value = brighter haze seen face-on |
| | `ScaleHeightRatio` (0.35) | Height over which the density decreases ÷ `Thickness`: smaller value = atmosphere closer to the surface |
| 02 Sunset | `SunsetColor` (#ff8a5a) | Color of the terminator and the backlit halo |
| | `Sunset` (1) | 0 = terminator band and halo off |
| | `TwilightWidth` (0.2) | Width of the terminator band |
| | `ForwardScatterPower` (6) | How concentrated the backlit halo is |
| | `ForwardScatterStrength` (0.5) | Strength of the backlit halo |

- Behavior:
  - All lengths are in planet radii, and all positions use the sphere center as the origin (`ObjectPosition`). The ray starts at the camera, with direction `-CameraVector`.
  - Ray range: from where the ray enters the shell, to the nearest of these three: where it exits the shell, where it hits the planet body (analytic unit sphere, no aliased edge), or the scene depth (opaque objects such as ships).
  - Up to 24 steps along the ray. Step length is `max(height × 0.5, 0.8 × scale height)`, shorter near the surface. A per-pixel noise offsets the start, which changes the banding into fine noise.
  - Each step: density `exp(-height ÷ scale height)`; lighting `smoothstep(-0.25, 0.15, N·L)`; near the terminator the color changes from `Color` to `SunsetColor`.
  - Backlight: `SunsetColor × optical depth × pow(saturate(ray·L), ForwardScatterPower)`.
  - Brightness = `(1 - exp(-optical depth × Density)) × Intensity × light brightness ÷ 3`.
- Limits:
  - Spheres only; the planet must be centered on its pivot.
  - Shadows from other planets do not affect it.
  - No sorting between translucent objects and the atmosphere.
- Cost: 248 pixel shader instructions (the loop counted once); only rays that graze the planet edge use all 24 steps.
- Prototype equivalent: `ATMOSPHERE_FRAGMENT`. The prototype supports any shape with an SDF and up to 64 steps; this version supports spheres only and uses an analytic intersection. `TwilightWidth`, `ScaleHeightRatio`, `Density` and `ForwardScatter*` are fixed values in the prototype.

### MI_PlanetAtmosphere_KawaiiTerra

- Parent: `M_PlanetAtmosphere`. No overrides now.

### MI_PlanetAtmosphere_MochiMoon

- Parent: `M_PlanetAtmosphere`. Overrides: `Color` #ffd6f0, `Intensity` 0.6, `Sunset` 0.5.

### MI_PlanetAtmosphere_Venus, MI_PlanetAtmosphere_Mars

- Parent: `M_PlanetAtmosphere`.
- Venus: `Color` #ffd98a, `Intensity` 1.4.
- Mars: `Color` #ffb8a8, `Intensity` 0.8.
- Before you increase `Thickness`, check `ShellExtent` (1.4) in `DA_PlanetVisuals`: `Thickness` 0.12 needs 1.36; at 0.14 or more, the atmosphere is cut at the shell edge.

### MI_PlanetAtmosphere_FrostCrystal, MI_PlanetAtmosphere_StrawberryMilk, MI_PlanetAtmosphere_GachaCapsule

- Parent: `M_PlanetAtmosphere`.
- Frost Crystal: `Color` #a8d8ff, `Intensity` 1.
- Strawberry Milk: `Color` #ffb8d6, `Intensity` 1.
- Gacha Capsule: `Color` #ffd0d8, `Intensity` 0.4.

### MI_PlanetAtmosphere_Ice, MI_PlanetAtmosphere_Jelly

- Parent: `M_PlanetAtmosphere`.
- Ice: `Color` #cff4ff, `Intensity` 0.6.
- Jelly: `Color` #ffe0f0, `Intensity` 0.5.

### MI_PlanetAtmosphere_NebulaGlass

- Parent: `M_PlanetAtmosphere`. Overrides: `Color` #cc99ff, `Intensity` 0.9.

### MI_PlanetAtmosphere_SoapBubble

- Parent: `M_PlanetAtmosphere`. Overrides: `Color` #cfe8ff, `Intensity` 0.2, `Sunset` 0.3.
- The atmosphere ray stops at the analytic planet sphere, so the atmosphere behind the bubble does not show through it.

## 5. Light sources

- The light sources are the stars: each `AStar` has one Point Light (`LightSource`, Movable). The values are in `Stars[n].Light` of the stellar system DataAsset:

  | Field | Description |
  |---|---|
  | `Color` | Light color |
  | `Intensity` | Brightness of a surface at the star position that faces the star. 3 is equal to a 3 lux directional light |
  | `AttenuationRadius` | Beyond this distance (cm), there is no light. The outermost orbit should be within 55% of the radius (where the brightness is still about 70% or more) |
  | `bCastShadows` | Point Light shadows render six directions; turn it off to save cost |

- The falloff is not inverse square: brightness is `Intensity × (1 − (distance ÷ AttenuationRadius)²)` (`FalloffExponent` = 1 in `Star.cpp`). Reason: with a fixed exposure, inverse square makes the inner and outer planets differ by tens of times.
- The radii of adjacent systems overlap by 20,000–50,000 cm, so the routes between systems have light; the three radii have no common overlap area. The sum of two lights in an overlap area is still below the brightness inside a system.

  | System | `Intensity` | `AttenuationRadius` (cm) | Brightness at the outermost orbit |
  |---|---|---|---|
  | Home | 3.0 | 170,000 | 86% |
  | Dense (2 stars) | 1.5 each | 115,000 each | 92% |
  | Sparse | 3.5 | 230,000 | 77% |

  - Darkest position on each route (calculated): Home–Dense 0.76, Home–Sparse 1.33, Dense–Sparse 0.86.
  - Calculate again after you change a radius or a system position: the overlap width is the sum of the two radii minus the distance between the systems.
- The star mesh itself casts no shadow; otherwise it blocks the light source at its center.
- The engine calculates the Default Lit parts (surface diffuse and specular, ships, cargo) with the Point Light.
- The cloud shadow, stylize and atmosphere need the sun direction and illuminance, which `MF_SunDir` gives (see section 3). `APlanet` writes the Custom Primitive Data at construction and after each move along the orbit. There is no Material Parameter Collection.
- The level `DirectionalLight_0` stays as a 0.2 lux fill light; outside the radii of all stars, only it and the Sky Light give light.
- The stylize and atmosphere intensities use illuminance 3 as the reference (`PlanetStylizeReferenceIlluminance` in `PlanetSurface.ush`, `PlanetAtmosphereReferenceIlluminance` in `PlanetAtmosphere.ush`). Keep the two values the same.
