# Star materials

This file describes the materials and the related shader files in `Content/Stellar/Star/`, so that a reader does not need to open the binary assets.

- Update rule: update this file in the same commit that creates or changes a material or a `.ush` file.
- If this file and the assets do not agree, the assets are correct. Fix this file immediately.
- Noise, how to include a `.ush` file, and the Custom Primitive Data slots: see `Content/Stellar/Planet/README.md`.

## 1. Structure

```
Shaders/
├─ StarSurface.ush      Emissive of the star body: pattern, tone steps, Voronoi cells, cat (includes PlanetSurface.ush)
└─ StarCorona.ush       Ray march of the corona (includes PlanetAtmosphere.ush)
Content/Stellar/Star/
├─ M_Star_Surface       Master material of the star body (Unlit, Opaque)
├─ MI_Star_Sun          Used by the PrimaryMesh of BP_Star
├─ M_Star_ToneSteps     Master material of a star body cut into three flat tones (Unlit, Opaque)
├─ MI_Star_NeonStar     Used by the PrimaryMesh of BP_Star_NeonStar
├─ M_Star_Cells         Master material of a star body made of Voronoi cells with glowing borders (Unlit, Opaque)
├─ MI_Star_Lava, MI_Star_Crystal  Used by the PrimaryMesh of BP_Star_Lava and BP_Star_Crystal
├─ M_Star_Cat           Master material of a star body drawn as a cat: stripes, face, collar (Unlit, Opaque)
├─ MI_Star_PilotCat     Used by the PrimaryMesh of BP_Star_PilotCat
├─ M_Star_CatEar        Master material of the cat ears: body color with an inner ear read from UV0 (Unlit, Opaque)
├─ MI_Star_PilotCatEar  Used by EarLeft and EarRight of BP_Star_PilotCat
├─ M_Star_CatCollar     Master material of the collar mesh: band, tag and lamp read from UV0 (Unlit, Opaque)
├─ MI_Star_PilotCatCollar  Used by the Collar of BP_Star_PilotCat
├─ M_StarCorona         Master material of the corona shell (Unlit, Additive, no depth test)
├─ MI_StarCorona_Sun    Used by the GlowShell of BP_Star
├─ MI_StarCorona_NeonStar  Used by the GlowShell of BP_Star_NeonStar
├─ MI_StarCorona_Lava, MI_StarCorona_Crystal  Used by the GlowShell of BP_Star_Lava and BP_Star_Crystal
└─ MI_StarCorona_PilotCat  Used by the GlowShell of BP_Star_PilotCat
```

- Components of `BP_Star` (all meshes are `Content/Stellar/Meshes/SM_StellarSphere`):

| Component | Material | Settings |
|---|---|---|
| `RotationPivot` (C++) | — | Spins or sways by `Stars[n].Motion`; `Collision` and `LightSource` stay on `Root` |
| `PrimaryMesh` (C++, child of `RotationPivot`) | `MI_Star_Sun` | The `Scale` in the stellar system DataAsset sets the size |
| `GlowShell` (child of `PrimaryMesh`) | `MI_StarCorona_Sun` | `RelativeScale3D` 3, `Reverse Culling` on, no collision, casts no shadow |

- Motion (`Stars[n].Motion` of `DA_StellarSystem_*`): `SpinSpeedDegS` around `SpinAxis` (star-local), or, while `SwayAmplitudeDeg` > 0, a sine sway of that many degrees each way with period `SwayPeriodS`; `OrbitalSpeedDegS` turns the star around the system's Z axis through its initial location. Components added under `PrimaryMesh` (corona, ears, collar) follow the spin. Planets read each star's current location for their sun light.

- All four stars of the Home, Dense and Sparse systems use `BP_Star`.
- `BP_Star_NeonStar` is a child Blueprint of `BP_Star`. It changes only the material of `PrimaryMesh` (`MI_Star_NeonStar`) and of `GlowShell` (`MI_StarCorona_NeonStar`); every other setting comes from `BP_Star`. No stellar system uses it yet: set it as `Stars[n].StarClass` of a `DA_StellarSystem_*`.
- All look values are in the MIs. The light color and intensity are in `Stars[n].Light` of `DA_StellarSystem_*`. The two are independent: when you change one, adjust the other by hand.
- `Content/Stellar/MI_StarGlow` and `MI_StarGlowHaze` are the old glow. They are not used.

## 2. M_Star_Surface

- Settings: Surface, Unlit, Opaque. The only output is Emissive Color.
- `.ush`: `StarSurfaceEmissive`, `StarSurfacePatternMask` (`StarSurface.ush`); `PlanetDomainWarp`, `PlanetFbm3D` (`PlanetNoise.ush`); `PlanetAAStep` (`PlanetSurface.ush`).
- There is no separate MF: one Custom node fills three structs with the parameters, then calls `StarSurfaceEmissive`.
- Data flow:

```
MF_PlanetCoords ─ UnitPosition ─┐
dot(VertexNormalWS, CameraVector) = Facing ─┤
Time ─┤
Parameters ─┴→ StarSurfaceEmissive ─→ Emissive Color
```

- Behavior:
  - `Edge = 1 - saturate(Facing)`: 0 at the center of the disc, 1 at the silhouette.
  - Color: `CoreColor → MidColor` uses `smoothstep(0, 1 - EdgeWidth, Edge)`, `MidColor → EdgeColor` uses `smoothstep(1 - EdgeWidth, 1, Edge)`. Toward the silhouette the hue changes, not the brightness, so the disc stays saturated.
  - Pattern: `P = UnitPosition × NoiseScale + Seed`; `Noise = saturate(fBM(P + DomainWarp(P, Time × FlowSpeed) × Warp, Detail) × 0.8 + 0.5)`.
    - When the camera is near, the fBM adds up to `CloseDetail` octaves on top of `Detail`, so the pattern borders get detail. For the method, see `MF_FBM3D` in `Content/Stellar/Planet/README.md`.
    - `Terrace` 0: `smoothstep(TerraceCutLow, TerraceCutHigh, Noise)`.
    - `Terrace` 1: one `PlanetAAStep` at each of the two cuts. The result is three flat color steps (0, 0.5, 1) with anti-aliased edges.
    - The color blends toward `PatternColor` by `pattern × PatternStrength`. When `PatternStrength` is 0, the noise is not calculated.
  - Brightness: `lerp(CoreIntensity, EdgeIntensity, smoothstep(0, 1, Edge))`.
  - Rim: adds `RimColor × RimIntensity × smoothstep(1 - RimWidth, 1, Edge)`.
- Parameters (the value in parentheses is the default, and also the value in `MI_Star_Sun`):

| Group | Parameter | Description |
|---|---|---|
| 01 Colors | `CoreColor` (#fff8d6), `MidColor` (#ffd23f), `EdgeColor` (#ff8a3c) | Disc colors from the center to the silhouette |
| | `CoreIntensity` (1.3), `EdgeIntensity` (1.1) | Emissive multiplier at the center and at the silhouette |
| | `EdgeWidth` (0.5) | How far `EdgeColor` extends inward from the silhouette, 0 to 1 |
| 02 Pattern | `Seed` (0), `NoiseScale` (2), `Warp` (0.6), `Detail` (2), `CloseDetail` (4), `FlowSpeed` (0.03) | Same as the parameters with the same names in `M_Planet_Terrain` |
| | `PatternColor` (#fff3a8), `PatternStrength` (0.6) | Pattern color and blend amount; 0 = no pattern |
| | `Terrace` (1), `TerraceCutLow` (0.45), `TerraceCutHigh` (0.65) | 0 = smooth, 1 = color steps |
| 03 Rim | `RimColor` (#ff5fa2), `RimIntensity` (0.8), `RimWidth` (0.2) | Color ring at the silhouette; `RimIntensity` 0 = off |

- The color hex values are sRGB. The material stores linear values.
- Brightness choice: with `CoreIntensity` 8 and `EdgeIntensity` 3, the tonemapper pushes the full disc to white, and the pattern and edge colors disappear (2026-11-13, `L_SolarSystem`). Keep the values between 1 and 2. Bloom gives the "bright" look.
- Limits:
  - Pixel shader only. The mesh must be a sphere centered on its pivot.
  - When the camera is very near, most of the screen is surface that faces the camera (`Facing` near 1). So you see mostly `CoreColor` and the pattern; `EdgeColor` and the rim show only near the horizon.
  - The stars do not use the polar axis that `MF_PlanetCoords` reads.
- Cost: with `Detail` 2, 3 simplex samples per pixel (warp 1, fBM 2); near the surface, up to `CloseDetail` more. Pixel shader instructions: 480. GPU time not measured.

## 3. MI_Star_Sun

- Parent: `M_Star_Surface`. No overrides: all values are the parent defaults.

## 3a. M_Star_ToneSteps

- Purpose: a star body whose pattern noise is cut into three flat tones, with a rim color on the silhouette. `M_Star_Surface` cannot give this look: its color comes from the edge gradient, and its pattern blends toward one color only.
- Settings: Surface, Unlit, Opaque. The only output is Emissive Color. It is a copy of `M_Star_Surface`, so the graph inputs are the same (`MF_PlanetCoords.UnitPosition`, `Facing`, `Time`).
- `.ush`: `StarToneStepsEmissive`, `StarSurfacePatternNoise` (`StarSurface.ush`); `PlanetHeightRamp` (`PlanetSurface.ush`).
- Behavior:
  - `Noise` = the same warped fBM as the pattern of `M_Star_Surface` (`StarSurfacePatternNoise`; only the noise fields of the pattern struct are read).
  - Color = `PlanetHeightRamp` with no sea and `Terrace` 1: `LowColor` below `TerraceCutLow`, `MidColor` up to `TerraceCutHigh`, `HighColor` above; the edges are anti-aliased.
  - Result = `Color × Intensity + RimColor × RimIntensity × smoothstep(1 − RimWidth, 1 − RimWidth + RimSoftness, 1 − Facing)`.
- Parameters (the value in parentheses is the default, and also the value in `MI_Star_NeonStar`):

| Group | Parameter |
|---|---|
| 01 Colors | `LowColor` (#ff4fb0), `MidColor` (#ffb040), `HighColor` (#fff6d0), `Intensity` (1.1) |
| 02 Pattern | `Seed` (0), `NoiseScale` (1.5), `Warp` (1.2), `Detail` (2), `CloseDetail` (4), `FlowSpeed` (0.15), `TerraceCutLow` (0.42), `TerraceCutHigh` (0.6) |
| 03 Rim | `RimColor` (#40f0ff), `RimIntensity` (1.5), `RimWidth` (0.3), `RimSoftness` (0.06) |

- Cost: 457 pixel shader instructions; 3 simplex per pixel (warp 1, fBM 2), up to `CloseDetail` more near the surface.
- Prototype equivalent: the `Neon Star` preset of Stylized PBR v2.0 (`galleryPresets.ts`): the parametric surface with `surfaceEmissive` 1.1 and the stylize rim. The prototype planet spin (9°/s) is not in the material.

## 3b. MI_Star_NeonStar, MI_StarCorona_NeonStar

- `MI_Star_NeonStar`: parent `M_Star_ToneSteps`, no overrides.
- `MI_StarCorona_NeonStar`: parent `M_StarCorona`; `InnerColor` #40f0ff (the rim color), `OuterColor` #ff4fb0 (the low tone). The prototype halo is a sun-lit atmosphere shell; a star uses the corona instead.
- `BP_Star_NeonStar` uses them (see section 1).

## 3c. M_Star_Cells

- Purpose: a star body of Voronoi cells: a tone per cell and glowing cell borders (lava crust, gem facets). The cell layout is the same as the planet cells (`PlanetVoronoi`); `M_Star_Surface` and `M_Star_ToneSteps` have only noise patterns.
- Settings: Surface, Unlit, Opaque. The only output is Emissive Color. It is a copy of `M_Star_ToneSteps`, plus a `Transform` node (`CameraVectorWS`, World → Local) for `ViewDirection`.
- `.ush`: `StarCellsEmissive` (`StarSurface.ush`); `PlanetVoronoi` (`PlanetNoise.ush`).
- Behavior:
  - Cell position = `UnitPosition × CellScale + Seed × 0.53`. Tone per cell: `lerp(LowColor, MidColor, hash)`; one cell in five (hash ≥ 0.8) uses `HighColor`.
  - Facet shade: each cell has a normal (cell direction plus a hash jitter). The camera is the light, because an unlit body has none: `Color × lerp(1, 0.4 + 0.8 × saturate(FacetNormal·View), FacetShade)`. The facets change brightness when the camera moves.
  - Border: F2 − F1 below `CrackWidth` (never thinner than one pixel). The border is black in the tone and emits `GlowColor × GlowIntensity × pulse × (1 + 2 × core)`; the core is the inner 20–50 % of the border width. Pulse = `0.8 + 0.2 × sin(PulseSpeed × t + 2π × hash)`, a different phase per cell.
  - Flash (`Flash` 1): one cell in twenty (hash ≥ 0.95) adds `2 × sin(2.4 t + 40 × hash)⁸`.
  - Result = `Color × Intensity + Glow + Flash + RimColor × RimIntensity × smoothstep(1 − RimWidth, 1 − RimWidth + RimSoftness, 1 − Facing)`.
- Parameters (the value in parentheses is the default, and also the value in `MI_Star_Lava`):

| Group | Parameter |
|---|---|
| 01 Colors | `LowColor` (#7a2a20), `MidColor` (#5a2030), `HighColor` (#7a2a20), `Intensity` (1) |
| 02 Cells | `Seed` (7), `CellScale` (3), `CrackWidth` (0.08), `FacetShade` (0), `Flash` (0) |
| 03 Glow | `GlowColor` (#ff4a14), `GlowIntensity` (2.2), `PulseSpeed` (1.5) |
| 04 Rim | `RimColor` (#ff7a40), `RimIntensity` (0.6), `RimWidth` (0.22), `RimSoftness` (0.06) |

- Cost: 231 pixel shader instructions (the 27-cell Voronoi loop counted once); 27 hashes per pixel, no simplex noise.
- Prototype equivalent: the `Lava` and `Crystal` presets of Stylized PBR v2.0 (`galleryPresets.ts`; `cellGlow`, `cellFacets` in `planet.ts`). The prototype bodies are lit planets; here they are unlit stars. Lava uses a warm crust (#7a2a20, #5a2030) instead of the prototype rock (#3a2a30, #2a2438), so it still reads as a light source.

## 3d. MI_Star_Lava, MI_Star_Crystal and their coronas

| MI | Parent | Overrides |
|---|---|---|
| `MI_Star_Lava` | `M_Star_Cells` | None |
| `MI_Star_Crystal` | `M_Star_Cells` | `LowColor` #a070f0, `MidColor` #50d8f0, `HighColor` #f0e0ff, `Intensity` 1.1, `Seed` 6, `CellScale` 3.5, `CrackWidth` 0.03, `FacetShade` 0.5, `Flash` 1, `GlowColor` #80f0ff, `GlowIntensity` 1.2, `RimColor` #d0c0ff |
| `MI_StarCorona_Lava` | `M_StarCorona` | `InnerColor` #ff7a40, `OuterColor` #ff4a14 |
| `MI_StarCorona_Crystal` | `M_StarCorona` | `InnerColor` #d0c0ff, `OuterColor` #80f0ff |

- `BP_Star_Lava` and `BP_Star_Crystal` are child Blueprints of `BP_Star`, like `BP_Star_NeonStar`: they change only the materials of `PrimaryMesh` and `GlowShell`. No stellar system uses them yet.

## 3e. M_Star_Cat

- Purpose: a star body drawn as a cat: noise-bent latitude stripes, a face, and a collar with a tag and a lamp.
- Settings: Surface, Unlit, Opaque. The only output is Emissive Color. It is a copy of `M_Star_ToneSteps`, so the graph inputs are the same (`MF_PlanetCoords.UnitPosition`, `Facing`, `Time`).
- `.ush`: `StarCatEmissive`, `StarCatEllipse`, `StarCatArc`, `StarCatSegmentDistance` (`StarSurface.ush`); `PlanetDomainWarp`, `PlanetFbm3D` (`PlanetNoise.ush`); `PlanetAAStep` (`PlanetSurface.ush`).
- Orientation: mesh +Z is up and the face is on mesh +X. The star does not read the polar axis of `MF_PlanetCoords`.
- Behavior:
  - Stripes: `0.5 + 0.5 × sin((UnitPosition.z × StripeFrequency + Turbulence × StripeTurbulence) × π)`. `Turbulence` is a warped fBM at `NoiseScale × 1.5` (`min(Detail, 4)` octaves, up to 2 more near the surface). The stripe color starts at 0.6 with one anti-aliased step, so the body has two flat tones.
  - Face mask: `smoothstep(0.55, 0.8, x) × (1 − smoothstep(0.15, 0.5, z))` resets the color to `BodyColor`, so no stripe crosses the face.
  - Face, drawn on `(−y, z)` of the front half: two eyes with a white shine, blush, a nose, a two-arc mouth and three whiskers per side. `Blink` 1 closes the eyes for about 0.25 s every 3.3 s. The lines are `FaceColor`; the shine also emits 0.4.
  - Collar (`Collar` 1): a band 0.12 high at `z = −0.42` in `CollarColor`, a rounded tag in `TagColor` below it on the front, and a lamp on the tag that emits `CollarColor × LampIntensity`. `BP_Star_PilotCat` turns it off (`Collar` 0) and uses the collar mesh of section 3h instead.
  - Every face and collar edge is at least one pixel wide, so the lines do not flicker when the star is small on screen.
  - Result = `Color × Intensity + Glow + RimColor × RimIntensity × smoothstep(1 − RimWidth, 1 − RimWidth + RimSoftness, 1 − Facing)`.
- The fixed prototype values (warp 0.35, flow speed 0.03, stripe cut 0.6, collar and tag size) are `static const` values in `StarSurface.ush`, not parameters.
- Parameters (the value in parentheses is the default, and also the value in `MI_Star_PilotCat`):

| Group | Parameter |
|---|---|
| 01 Colors | `BodyColor` (#eef2fa), `StripeColor` (#3d4f85), `Intensity` (1) |
| 02 Stripes | `Seed` (0), `NoiseScale` (1.4), `Detail` (2), `StripeFrequency` (3.6), `StripeTurbulence` (0.5) |
| 03 Face | `FaceColor` (#33203a), `BlushColor` (#ffb0a0), `Blush` (1), `Whiskers` (1), `Blink` (1) |
| 04 Collar | `Collar` (1), `CollarColor` (#ff9a3a), `TagColor` (#edbd80), `LampIntensity` (2.2) |
| 05 Rim | `RimColor` (#ffd0e4), `RimIntensity` (0.7), `RimWidth` (0.2), `RimSoftness` (0.1) |

- Cost: 642 pixel shader instructions; 3 simplex per pixel (warp 1, fBM 2 at `Detail` 2), up to 2 more near the surface.
- Prototype equivalent: the `Pilot Cat` preset of Cat-Ear v1.0 (`galleryPresets.ts`; the face in `planet.ts`). The prototype body is a lit planet with a clear coat; here it is an unlit star. The ears are separate meshes (section 3g). Not ported: the non-uniform scale, the sway and the orbit line.

## 3f. MI_Star_PilotCat, MI_StarCorona_PilotCat

| MI | Parent | Overrides |
|---|---|---|
| `MI_Star_PilotCat` | `M_Star_Cat` | `Collar` 0 (the collar is a mesh, section 3h) |
| `MI_StarCorona_PilotCat` | `M_StarCorona` | `InnerColor` #ff9a3a, `OuterColor` #ffb0a0, `Intensity` 0.15 |

- The corona is Additive and is also drawn between the camera and the body, so it tints the body. At the default `Intensity` 0.4 the navy stripes turned light purple and the black eyes turned brown; 0.15 keeps the stripes blue with a slight purple tint.
- `BP_Star_PilotCat` is a child Blueprint of `BP_Star`: it changes the materials of `PrimaryMesh` and `GlowShell` and adds the two ears (section 3g) and the collar (section 3h). No stellar system uses it yet.

## 3g. Cat ears: SM_StellarCatEar, M_Star_CatEar, MI_Star_PilotCatEar

- `Content/Stellar/Meshes/SM_StellarCatEar` is generated by `Tools/Stellar/GenerateCatMeshes.py`, which also builds the collar (section 3h). The script is the source of both meshes: change the values in `EAR` or `COLLAR` and run it in the open editor (`ue_cli run` with the file path). It rebuilds both meshes in place and prints the two ear transforms.
  - Shape: seen from the front, a rounded triangle (88 × 61 cm before rounding, tip radius 10 cm, side bulge 10 %, three Chaikin smoothing passes). Each height is a crescent section: a puffed back (49 cm at the base) and a slightly cupped front (`front_puff` 6.5, `front_cup` 5). The thickness tapers to a round tip. The base is closed.
  - Mesh frame: base on z = 0, ear up +Z, width along Y, front (the face side) +X. Bounds: X −49 to 1, Y ±42.1, Z 0 to 53.9 cm. 5120 triangles, one material slot, no collision, no lightmap UVs; normals are recomputed by the build.
  - `UV0.x` is the signed distance in cm to the inner ear outline (the front outline scaled by 0.6 and lifted by 9 % of the height), positive inside. Back vertices store −10, so only the front shows the inner ear.
  - The values were chosen with a throw-away 2D tuner page; the 3D section is an approximation of its front, side and top views.
- `M_Star_CatEar`: Unlit, Opaque (a copy of `M_Star_Cat` with a new graph). `.ush`: `StarCatEarEmissive` (`StarSurface.ush`).
  - Color = `lerp(BodyColor, InnerColor, PlanetAAStep(UV0.x, 0))`: the inner ear edge is anti-aliased and follows the exact outline.
  - Result = `Color × Intensity + RimColor × RimIntensity × smoothstep(1 − RimWidth, 1 − RimWidth + RimSoftness, 1 − Facing)`.
  - Parameters (the value in parentheses is the default, and also the value in `MI_Star_PilotCatEar`, which has no overrides): 01 Colors `BodyColor` (#eef2fa), `InnerColor` (#ff9a3a), `Intensity` (1); 02 Rim `RimColor` (#ffd0e4), `RimIntensity` (0.7), `RimWidth` (0.2), `RimSoftness` (0.1). The body and rim values are the same as `MI_Star_PilotCat`; change both together.
  - Cost: 120 pixel shader instructions.
- Components of `BP_Star_PilotCat` (children of `PrimaryMesh`, so they follow the star's `Scale`):

| Component | Relative location | Relative rotation | Settings |
|---|---|---|---|
| `EarLeft` | (0, 50.55, 67.09) | Roll 32.5 | `SM_StellarCatEar`, `MI_Star_PilotCatEar`, no shadow, `NoCollision` |
| `EarRight` | (0, −50.55, 67.09) | Roll −32.5 | same |

  - Placement: the base is 37° from the top of the head and sinks 16 cm into the body; the ear leans 4.5° inwards from the surface normal, so its axis is 32.5° from vertical. The rotation is only about X, so the ear front stays on +X with the face.
  - The ears are outside the collision sphere; `GetBodyRadiusCm` reads only `PrimaryMesh`.

## 3h. Collar: SM_StellarCatCollar, M_Star_CatCollar, MI_Star_PilotCatCollar

- `Content/Stellar/Meshes/SM_StellarCatCollar` is generated by `Tools/Stellar/GenerateCatMeshes.py` (values in `COLLAR`, prototype sizes for a 100 cm body). One mesh holds three parts:
  - Band: a torus around the neck, centre at z = −42, ring radius 91.75 cm, tube radius 6 cm. Its seam is on the inner side of the tube, inside the body.
  - Tag: a rounded box (superellipsoid, exponent 0.25) 5 × 22 × 20 cm (X × Y × Z), centre (96.75, 0, −59). It hangs straight down in front of the band, as in the prototype, so from the side it stands about 20 cm off the body at its lower edge.
  - Lamp: a flat ellipsoid 2.1 × 7 × 7 cm on the tag front, centre (99.75, 0, −59).
  - Mesh frame: the star body centre, face side +X, so the component has no offset or rotation. Bounds: X −97.75 to 100.8, Y ±97.75, Z −69 to −36 cm. 6080 triangles, no collision, no lightmap UVs.
  - `UV0.x` is the part: 0 band, 1 tag, 2 lamp. Each triangle is oriented against the part's inside point (the tube core circle, or the tag or lamp centre), so the script needs no hand-written winding.
- `M_Star_CatCollar`: Unlit, Opaque (a copy of `M_Star_CatEar` with a new graph). `.ush`: `StarCatCollarEmissive` (`StarSurface.ush`).
  - Lamp: emits `CollarColor × LampIntensity`.
  - Band and tag: `Color × Intensity × lerp(1, saturate(Facing), ViewShade) + rim`. An unlit tube looks flat; `ViewShade` darkens the surfaces that turn away from the camera, so the band reads as a tube and the tag edges show their thickness. 0 = flat color.
  - Parameters (the value in parentheses is the default, and also the value in `MI_Star_PilotCatCollar`, which has no overrides): 01 Colors `CollarColor` (#ff9a3a), `TagColor` (#edbd80), `LampIntensity` (2.2), `Intensity` (1), `ViewShade` (0.4); 02 Rim `RimColor` (#ffd0e4), `RimIntensity` (0.7), `RimWidth` (0.2), `RimSoftness` (0.1).
  - Cost: 120 pixel shader instructions.
- Component `Collar` of `BP_Star_PilotCat`: child of `PrimaryMesh`, `SM_StellarCatCollar`, `MI_Star_PilotCatCollar`, location and rotation zero, no shadow, `NoCollision`.
- The painted collar of `M_Star_Cat` stays in the material; `MI_Star_PilotCat` turns it off with `Collar` 0.

## 4. M_StarCorona

- Purpose: a round glow drawn outside the star body, with light and dark bands that move slowly outward. The method is the same as `M_PlanetAtmosphere` (it is a copy of it, so the material settings are the same). See `Content/Stellar/Planet/README.md`.
- Settings: Surface, Unlit, Additive, `Disable Depth Test` on.
- `.ush`: `StarCoronaGlow` (`StarCorona.ush`); `PlanetAtmosphereJitter` (`PlanetAtmosphere.ush`). No noise.
- Shell size:
  - The `RelativeScale3D` of `GlowShell` is 3. The constant `ShellExtent` (3) in the material graph must be the same value: star radius = `ObjectRadius ÷ ShellExtent`.
  - No Custom Primitive Data is used. C++ does not need to send the radius.
  - `Size` controls the visible range. The maximum is `ShellExtent − 1` = 2 star radii; a larger value is clamped to the inside of the shell.
- Behavior:
  - All lengths are in star radii, and all positions use the sphere center as the origin. The ray starts at the camera, with direction `-CameraVector`.
  - The silhouette is a true circle: the glow fills a sphere of radius `1 + Size`.
  - Ray range: from where the ray enters that sphere, to the nearest of these three: where it exits that sphere, where it hits the star body (analytic unit sphere), or the scene depth (opaque objects such as planets and ships).
  - The range is split into 12 steps. A per-pixel noise offsets the start. Each step: `t = height ÷ Size`; color `lerp(InnerColor, OuterColor, t)`; density `pow(1 − t, Falloff) × lerp(1, Band, BandStrength)`.
  - Bands: `Band = 0.5 + 0.5 × cos(2π × (t × BandCount − Time × BandSpeed))`. Bright rings move outward from the surface and fade out at the edge because the density goes to 0.
  - Brightness = `(1 − exp(−accumulated density × 2.5)) × Intensity × (1 − CloseFade × depth of the camera inside the glow)`. The depth is 1 when the camera is at the surface, and 0 at height `Size` or above.
- Parameters (the value in parentheses is the default, and also the value in `MI_StarCorona_Sun`):

| Group | Parameter | Description |
|---|---|---|
| 01 Look | `InnerColor` (#ffc84a), `OuterColor` (#ff5fa2) | Color near the surface and at the glow edge |
| | `Intensity` (0.4) | Brightness when the accumulated density is saturated |
| | `Size` (0.5) | Visible range above the surface (star radii) |
| | `Falloff` (3) | Larger value = glow stays closer to the surface |
| 02 Bands | `BandStrength` (0.5) | 0 = no bands, only a still gradient; 1 = no light in the dark part of the bands |
| | `BandCount` (2) | Number of bands from the surface to the edge |
| | `BandSpeed` (0.05) | How many band widths the bands move outward per second; 0.05 = one band per 20 seconds. 0 = still |
| 03 Close-up | `CloseFade` (0.6) | 0 = no fade when the camera is inside the glow; 1 = fully gone when the camera is at the surface |

- The flares were removed (2026-11-13). The old method sampled noise once per pixel to change how far the glow extends: the silhouette was not round, and there was no detail along the radius. To add them again, sample the noise at each step with the 3D position, and change only the brightness inside the glow.
- Limits:
  - Spheres only. The mesh of `GlowShell` must be the same as `PrimaryMesh`, and centered on its pivot.
  - When the view ray crosses many bands, their light and dark parts average out, so the band contrast is lower than the `BandStrength` value. A larger `BandCount` makes the bands less visible.
  - There is no sorting between translucent objects and the glow. The planet atmosphere shells and rings also have no depth test; when they overlap the glow, the engine distance sort sets the order.
- Cost: 222 pixel shader instructions (the loop counted once); 12 steps, no noise. The shell is 3 times the star size and fills the screen when the camera is near. GPU time not measured.
- The `translucent_no_opacity` warning from `validate_material` is expected: an Additive Unlit material outputs only Emissive.

## 5. MI_StarCorona_Sun

- Parent: `M_StarCorona`. No overrides.
