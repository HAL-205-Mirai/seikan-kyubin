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

## Springin’ Sound Stock

The sound team identified these 14 effects as [Springin’ Sound Stock](https://www.springin.org/sound-stock/guideline/) material. Its 2026-12-15 license notes allow game use and editing and prohibit redistribution, sale or transfer of the material, including edited copies. Individual listing URLs have not been verified.

The team averaged the stereo channels to mono, trimmed the ends, resampled to 48 kHz, corrected DC offset, faded the edges and adjusted true peaks.

| SoundWave | Original filename |
|---|---|
| SE_09 | 8bit何かにぶつかった時系.mp3 |
| SE_15 | 8bit決定・確定系.mp3 |
| SE_16 | 8bit配達完了系.mp3 |
| SE_26 | 8bit配達開始系.mp3 |
| SE_27 | 8bitアラート系.mp3 |
| SE_28 | 8bit小さな通知音系.mp3 |
| SE_29 | 8bitポジティブ系.mp3 |
| SE_30 | 8bitネガティブ系.mp3 |
| SE_31 | 8bitキャンセル系.mp3 |
| SE_32 | 8bit選択・決定系.mp3 |
| SE_33 | 8bitかわす・回避系.mp3 |
| SE_34 | 8bitバフ・ポジティブ系.mp3 |
| SE_35 | 8bitクリア・達成系.mp3 |
| SE_43 | 8bitシワープ系.mp3 |

## Sound effects supplied by the project’s sound team

- `SE_06_A_v4`
- `SE_18_A_v4`
- `SE_24_B_v6`
- `SE_49_B_Card`
- `SE_49_B_Stamp`
- `SE_49_B_Title`
- `SE_01_A`
- `SE_02_Wind`
- `SE_03_Thrust`
- `SE_04_Drift`
- `SE_05_Brake`
- `SE_08_Cutoff`
- `SE_11_Friction`
- `SE_12_Boundary`
- `SE_13_Capture`
- `SE_14_Intake`
- `SE_19_Resume`
- `SE_20_Dock_v3`
- `SE_21_Gate`
- `SE_22_Pass`
- `SE_23_Axis`
- `SE_25_Flight`
- `SE_36_Deadline_v4`
- `SE_39_Start`
- `SE_40_End`
- `SE_44_Warp`
- `SE_45_Exit`
- `SE_46_Ring`
- `SE_47_Fog`
- `SE_48_FlyIn`
- `SE_EX01_Toast`
- `SE_EX02_RewardBurst`
- `SE_EX03_RewardSnap`
- `SE_EX04_Upgrade`
- `SE_EX05_Unlock`
- `SE_EX06_Sprout`
- `SE_EX07_Bloom`
- `SE_EX08_PopOut`
- `SE_EX09_SpinIn`
- `SE_EX10_Mount`
- `SE_EX11_Release`
- `SE_EX12_SpinOut`
- `SE_UI_Back`
- `SE_UI_ClickDisabled`
- `SE_UI_Confirm`
- `SE_UI_FocusMove`
- `SE_UI_Start`
- `SE_UI_ViewTransition`
- `SE_EX17_CargoAlert`
- `SE_EX18_HoldFull`
- `SE_EX19_ReadyTick`
- `SE_EX20_DriftRelease`
- `SE_EX21_Settle`

## Background music

- Created with Suno (<https://suno.com/>).
  Used as `Content/Audio/BGM/BGM_*`.

## QR Code generator

- QR Code generator library (C) by Project Nayuki, v1.8.0, MIT License (<https://github.com/nayuki/QR-Code-generator>, <https://www.nayuki.io/page/qr-code-generator-library>).
  Unchanged except for a comment at the top of each file naming the upstream source. License text: `Source/SeikanKyubin/Record/ThirdParty/qrcodegen/LICENSE`.
  Used by `Source/SeikanKyubin/Record/SKKBQrCode.cpp` (the QR code on the result card).
