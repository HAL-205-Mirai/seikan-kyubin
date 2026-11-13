# Planet materials

This file describes the materials, the Material Functions (MF) and the related shader files in `Content/Stellar/Planet/`, so that a reader does not need to open the binary assets.

- Update rule: update this file in the same commit that creates or changes an MF, a material or a `.ush` file.
- If this file and the assets do not agree, the assets are correct. Fix this file immediately.
- The editor does not recognize `.md`: this file does not show in the Content Browser, and the cook does not package it.

## 1. Structure

```
Shaders/
├─ PlanetNoise.ush      simplex noise, fBM, domain warp
└─ PlanetSurface.ush    height ramp, craters, gas bands, storm, polar cap, AO, normal, anti-aliased step, clouds, stylize
                        (includes PlanetNoise.ush)
├─ PlanetAtmosphere.ush Ray march of the atmosphere
└─ PlanetRing.ush       Ring surface, and the ring shadow on the planet
Content/Stellar/Planet/
├─ Functions/           MFs: each MF is one Custom node that calls one function in a .ush file
├─ M_Planet_Terrain     Master material of the surface (Default Lit, Opaque, world-space normal)
├─ MI_Planet_KawaiiTerra
├─ MI_Planet_MochiMoon
│  └─ MI_Planet_Mercury, MI_Planet_Venus, MI_Planet_Mars (parent is MI_Planet_MochiMoon)
├─ M_Planet_GasGiant    Master material of the gas giant surface (same settings as M_Planet_Terrain)
├─ MI_Planet_GasGiant
│  └─ MI_Planet_Jupiter, MI_Planet_Saturn, MI_Planet_Uranus, MI_Planet_Neptune (parent is MI_Planet_GasGiant)
├─ M_PlanetRing         Master material of the ring (Unlit, Translucent, no depth test)
├─ MI_PlanetRing_Saturn, MI_PlanetRing_Uranus, MI_PlanetRing_Neptune
├─ M_PlanetAtmosphere   Master material of the atmosphere shell (Unlit, Additive, no depth test)
├─ MI_PlanetAtmosphere_KawaiiTerra
├─ MI_PlanetAtmosphere_MochiMoon
├─ MI_PlanetAtmosphere_Venus, MI_PlanetAtmosphere_Mars
├─ MI_PlanetAtmosphere_Jupiter, MI_PlanetAtmosphere_Saturn
└─ MI_PlanetAtmosphere_Uranus, MI_PlanetAtmosphere_Neptune
```

- The logic is in the `.ush` files (text files that you can diff and review). The MFs are only the material graph interface.
- A Custom node uses `Include File Paths` to include `/Project/PlanetNoise.ush` or `/Project/PlanetSurface.ush`. At startup, the engine maps the project `Shaders/` folder to `/Project`.
- After you change a `.ush` file, if the material does not recompile automatically, click Apply in the Material Editor, or run the console command `recompileshaders changed`.

## 2. Data flow (`M_Planet_Terrain`)

```
MF_PlanetCoords ─ UnitPosition ─→ × NoiseScale + Seed ─→ P
                                   P ─→ MF_DomainWarp(P, Time × FlowSpeed) ─→ × Warp ─→ + P
                                                                             └→ MF_FBM3D(·, Detail) ─→ × 0.8 + 0.5 ─→ saturate = Terrain
Terrain ─→ [static switch Craters] + MF_PlanetCraters(UnitPosition, Seed, CraterScale, CraterDensity) × CraterStrength = Height
Height ─→ MF_PlanetHeightRamp ─→ Color, Roughness, ReliefHeight
           └→ MF_PlanetPolarCap(Latitude, Terrain) ─→ Color, Roughness, ReliefMask
              └→ [static switch Clouds] MF_PlanetClouds(UnitPosition, PoleAxis, MF_SunDir.Direction, Billow = Warp.R of MF_DomainWarp)
                 ─→ Color → Base Color
                    Roughness → Roughness
                    ReliefMask
ReliefHeight, Bump × ReliefMask ─→ MF_HeightToNormal ─→ Normal
ReliefHeight, ReliefMask, HeightAO ─→ MF_HeightAO ─→ Ambient Occlusion
Base Color, AO, Normal, MF_SunDir ─→ MF_NPR_Stylized ─→ Emissive Color
```

- When `Clouds` is off, the output of `MF_PlanetPolarCap` is used directly, and the cloud calculation is not compiled into the shader.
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
  - `Band = Latitude × BandFrequency + Noise × BandTurbulence × (1 + BandPolarTurbulence × Latitude²)`; band centers are at integer values.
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

## 4. Materials

### M_Planet_Terrain

- Settings: Surface, Opaque, Default Lit, `Tangent Space Normal` off.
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

- `FlowSpeed` is 0: the terrain is a fixed pattern, and only the clouds move. The prototype Kawaii Terra uses 0.03 (slow terrain flow); this is intentionally different. Increase this value only in MIs with a liquid or gas look.
- The color hex values are sRGB. The material stores linear values.
- `CloseDetail`: maximum number of octaves the terrain adds on top of `Detail` when the camera is near, 0 to 4 (see `MF_FBM3D`). 0 = the same pattern at all distances. It gives detail to coastlines and step borders at close range. The smooth gradient of `Terrace` 0 changes less, because the added octaves have a small amplitude.
- The clouds use the terrain `Seed` and `Detail`, not `CloseDetail`: the cloud shadow uses only 1 octave, and with too much cloud detail the two do not match.
- Cost: with `Detail = 3`, 8 simplex per pixel (warp 1, terrain 3, clouds 3, cloud shadow 1). With `Clouds` off, 4. Near the surface, the terrain adds up to `CloseDetail` more. Pixel shader instructions: 1003 (`Clouds` on, `Craters` off; 988 before `CloseDetail` was added). `Clouds` off and `Craters` on (that is, `MI_Planet_MochiMoon`) was 708 before `CloseDetail` was added; not measured again after.
  - When one planet fills a 2560×1440 screen (RTX 3080), each simplex costs about 0.09 ms; BasePass is about 1.0 to 1.3 ms.

### MI_Planet_KawaiiTerra

- Parent: `M_Planet_Terrain`. No overrides now: all values are the parent defaults.

### MI_Planet_MochiMoon

- Parent: `M_Planet_Terrain`. Purpose: the base look of the rocky planets (Mercury, Venus, Mars); each planet has a child MI with this MI as its parent.
- `visual-2` in `DA_PlanetVisuals`; `BP_Planet_MochiMoon` uses it.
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

| MI | Visual | BP | Override |
|---|---|---|---|
| `MI_Planet_Mercury` | `visual-3` | `BP_Planet_Mercury` | `LowColor` #8f8a9c, `MidColor` #c4bfd0, `HighColor` #f0ecf5, `CraterScale` 4, `CraterDensity` 0.9 |
| `MI_Planet_Venus` | `visual-4` | `BP_Planet_Venus` | `LowColor` #d9a05a, `MidColor` #f2cf8a, `HighColor` #fff0c8, `Clouds` on, `CloudCover` 0.6, `CloudSoftness` 0.3, `CloudColor` #ffe2a0, `CloudSpeedDegPerSec` 2, `Craters` off |
| `MI_Planet_Mars` | `visual-5` | `BP_Planet_Mars` | `LowColor` #b8553a, `MidColor` #e08a5c, `HighColor` #ffc9a8, `PolarCapAmount` 0.1, `CraterDensity` 0.4 |

- The Venus static switch combination (`Clouds` on, `Craters` off) is the same as the `M_Planet_Terrain` default, so it shares the shader permutation with Kawaii Terra (988 instructions). No new permutation is added.
- Mercury and Mars share the permutation with `MI_Planet_MochiMoon` (708 instructions).
- Mercury has no atmosphere: `Atmosphere.Material` in `DA_PlanetVisuals` is empty.

### M_Planet_GasGiant

- Purpose: the surface of the gas giants (Jupiter, Saturn). It is a copy of `M_Planet_Terrain` with the sea, clouds and craters removed; the height source is the bands.
- Settings, outputs and Custom Primitive Data are the same as `M_Planet_Terrain`. No static switches: there is one shader permutation only.
- Data flow:

```
MF_PlanetCoords ─ UnitPosition, PoleAxis ─→ MF_PlanetGasSurface(Time, parameters of 01 Noise, 02 Bands, 06 Storm) ─→ Height, StormTint, Noise
Height ─→ MF_PlanetHeightRamp(SeaLevel = 0) ─→ Color, Roughness, ReliefHeight
   └→ MF_PlanetPolarCap(Terrain = Noise) ─→ Color ─→ lerp(·, StormColor, StormTint)
      ─→ × (1 − MF_PlanetRingShadow × RingShadow) ─→ Base Color
ReliefHeight ─→ MF_HeightToNormal, MF_HeightAO; Base Color ─→ MF_NPR_Stylized ─→ Emissive Color
```

- Parameters (the value in parentheses is the default, and also the value in `MI_Planet_GasGiant`):

| Group | Parameters |
|---|---|
| 01 Noise | `Seed` (0), `NoiseScale` (1.5), `Warp` (1), `Detail` (3), `CloseDetail` (4), `FlowSpeed` (0.02) |
| 02 Bands | `BandFrequency` (6), `BandTurbulence` (0.6), `BandVariation` (0.5), `BandSoftness` (0.3), `BandStretch` (3), `BandStreaks` (0.25), `BandPolarTurbulence` (1), `Terrace` (0), `TerraceCutLow` (0.42), `TerraceCutHigh` (0.6), `Bump` (0.3), `HeightAO` (0.3) |
| 03 Colors | `LowColor` (#b8704a), `MidColor` (#e8c9a0), `HighColor` (#fff3e0) |
| 04 Surface | `Roughness` (0.45) |
| 05 Polar Cap | `PolarCapAmount` (0, off), `PolarCapColor`, `PolarCapRoughness`, `PolarCapEdgeNoise`: used to tint the poles |
| 06 Storm | `StormAmount` (0, off), `StormLatitudeDeg` (-22), `StormLongitudeDeg` (0), `StormSizeEast` (0.25), `StormSizeNorth` (0.12), `StormColor` (#d9564a), `StormTwist` (7), `StormInfluence` (2), `StormEdgeSoftness` (0.3), `StormRimDarkness` (0.5), `StormSpinDegPerSec` (10) |
| 07 Stylize | `ShadeColor` (#7a6fb8), `ShadeStrength` (0.4), `RimColor` (#ffe6f0), `RimIntensity` (0.6), `RimWidth` (0.3), `RimSoftness` (0.1), `RimLightSide` (0) |

| 08 Ring | `RingShadow` (0.7): depth of the ring shadow. The ring radii are not in the MI: `APlanet` writes them to Custom Primitive Data slots 12 (inner) and 13 (outer); they are 0 when there is no ring |

- `FlowSpeed` 0.02: the band turbulence changes slowly. The prototype differential rotation (fast at the equator, slow at the poles) is not ported: the rotation angle increases with time without limit, and the pattern stretches into thin lines.
- With `Terrace` 1, `MF_PlanetHeightRamp` cuts the color into three flat steps (the method of the prototype `Pastel Ring Giant`).
- Cost: outside the storm range, 4 simplex; inside, 8 (see `MF_PlanetGasSurface`). Near the surface, each noise adds up to `CloseDetail` more. Pixel shader instructions: 1127 (1109 before `CloseDetail` was added). This number counts both sides of the branch; it is not the number each pixel actually runs. GPU time not measured.
- `StormSpinDegPerSec` 10: one cycle (2 radians) takes about 11.5 seconds.
- The prototype fuzz, clear coat and anisotropy are not ported (they need a shading model other than Default Lit).

### MI_Planet_GasGiant

- Parent: `M_Planet_GasGiant`. No overrides. Purpose: shared parent of all gas giants.

### MI_Planet_Jupiter

- Parent: `MI_Planet_GasGiant`. `visual-6` in `DA_PlanetVisuals`; `BP_Planet_Jupiter` uses it.
- Overrides: `BandFrequency` 7, `BandSoftness` 0.2, `StormAmount` 1, `StormLatitudeDeg` -22 (same as the default).
- The values are initial values, for tuning later in the MI.

### MI_Planet_Saturn

- Parent: `MI_Planet_GasGiant`. `visual-7` in `DA_PlanetVisuals`; `BP_Planet_Saturn` uses it.
- Overrides: `BandFrequency` 9, `BandTurbulence` 0.3, `BandSoftness` 0.5, `BandStreaks` 0.15, `LowColor` #c9a86a, `MidColor` #ecd9a8, `HighColor` #fff6dc. No storm.
- The values are initial values, for tuning later in the MI.

### MI_Planet_Uranus

- Parent: `MI_Planet_GasGiant`. `visual-8` in `DA_PlanetVisuals`; `BP_Planet_Uranus` uses it.
- Look: smooth, low contrast. Few bands with fully blended edges and three similar colors, so the result is a hazy gradient; `PolarCap` adds a light haze at the poles. No storm.
- Overrides:

| Group | Override |
|---|---|
| 01 Noise | `FlowSpeed` 0.005 |
| 02 Bands | `BandFrequency` 3, `BandTurbulence` 0.1, `BandVariation` 0.3, `BandSoftness` 0.5, `BandStreaks` 0.03 |
| 03 Colors | `LowColor` #8fd6d9, `MidColor` #a9e4e2, `HighColor` #c8f1ec |
| 05 Polar Cap | `PolarCapAmount` 0.3, `PolarCapColor` #dff7f2, `PolarCapEdgeNoise` 0.05 |
| 07 Stylize | `ShadeColor` #5f7fb8, `RimColor` #e6fffb |
| 08 Ring | `RingShadow` 0.1 |

### MI_Planet_Neptune

- Parent: `MI_Planet_GasGiant`. `visual-9` in `DA_PlanetVisuals`; `BP_Planet_Neptune` uses it.
- Look: higher-contrast stripes, with stronger turbulence and flow than the other gas giants. The storm uses a dark `StormColor` and becomes the Great Dark Spot.
- Overrides:

| Group | Override |
|---|---|
| 01 Noise | `FlowSpeed` 0.06 |
| 02 Bands | `BandFrequency` 8, `BandTurbulence` 1.0, `BandSoftness` 0.2, `BandStreaks` 0.4 |
| 03 Colors | `LowColor` #1f3fae, `MidColor` #3f74e0, `HighColor` #9fd0ff |
| 06 Storm | `StormAmount` 1, `StormLatitudeDeg` -20, `StormSizeEast` 0.22, `StormSizeNorth` 0.14, `StormColor` #0d1b5e, `StormTwist` 8, `StormSpinDegPerSec` 20 |
| 07 Stylize | `ShadeColor` #3a2f9a, `RimColor` #bfe0ff |
| 08 Ring | `RingShadow` 0 |

- The values of both MIs are initial values, for tuning later in the MIs.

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
| | `Opacity` (0.8) | Opacity at the densest position |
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
