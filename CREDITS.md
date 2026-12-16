# Credits

Third-party assets used in this project.

## Space Spheremaps

- Source: <https://www.spacespheremaps.com/hdr-spheremaps/>
- License: Creative Commons BY 4.0, with no attribution required (credited here because the author appreciates it). The images must not be used for AI image training. See the Licensing Terms on <https://www.spacespheremaps.com/about/>.

| Asset | Source file |
|---|---|
| `Content/World/Sky/T_SkyGalacticPlane3` | `HDR_galactic_plane_3.hdr` |
| `Content/World/Sky/T_SkyHazyNebulae` | `HDR_hazy_nebulae.hdr` |
| `Content/World/Sky/T_SkyWhiteStarNebulae` | `HDR_white_local_star_and_nebulae.hdr` |

## Polyfork Scout Ship

- Scout Ship by Polyfork (https://polyfork.dev/asset/scout-ship-289ccc), CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
  Modified: split into hull, wings and radar parts at their pivots, one material slot per colour, smooth normals (`Tools/Ship/SplitScoutGlb.py`), hull section and details regenerated as smooth curves with every part joined to the hull; hinge sockets and materials added in Unreal.
  Used as Content/Ship/Scout/SM_SKKBScout*.

## Polyfork Warp Gate

- Warp Gate by Polyfork (https://polyfork.dev/asset/warp-gate-b507bf), CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
  Modified: base removed, ring bottom patched, split into ring and radar parts at their pivots, glow material slots separated.
  Used as Content/Expressway/Gate/SM_SKKBWarpGate*.

## Sound effects

- Created by Codex with sfx-skill (<https://github.com/owoevan-dev/sfx-skill>).
  Used as `Content/Audio/UI/SFX_UI_*` and `Content/Audio/SFX/SFX_*`.

## Background music

- Created with Suno (<https://suno.com/>).
  Used as `Content/Audio/BGM/BGM_*`.

## QR Code generator

- QR Code generator library (C) by Project Nayuki, v1.8.0, MIT License (<https://github.com/nayuki/QR-Code-generator>, <https://www.nayuki.io/page/qr-code-generator-library>).
  Unchanged except for a comment at the top of each file naming the upstream source. License text: `Source/SeikanKyubin/Record/ThirdParty/qrcodegen/LICENSE`.
  Used by `Source/SeikanKyubin/Record/SKKBQrCode.cpp` (the QR code on the result card).
