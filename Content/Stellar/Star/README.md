# Star 材質

這個檔案說明 `Content/Stellar/Star/` 內的 material 及相關 shader 檔案，令讀者不需要打開 binary 資產。

- 更新規則：建立或修改 material、`.ush` 的同一個 commit 內更新這個檔案。
- 兩者不一致時以資產為準，並立即修正這個檔案。
- Noise、`.ush` 的引用方法、Custom Primitive Data 的 slot：見 `Content/Stellar/Planet/README.md`。

## 1. 結構

```
Shaders/
├─ StarSurface.ush      星體的 emissive（內部 include PlanetSurface.ush）
└─ StarCorona.ush       光暈的 ray march（內部 include PlanetAtmosphere.ush）
Content/Stellar/Star/
├─ M_Star_Surface       星體的 master material（Unlit、Opaque）
├─ MI_Star_Sun          BP_Star 的 PrimaryMesh 使用
├─ M_StarCorona         光暈外殼的 master material（Unlit、Additive、不做 depth test）
└─ MI_StarCorona_Sun    BP_Star 的 GlowShell 使用
```

- `BP_Star` 的 component（mesh 都是 `Content/Stellar/Meshes/SM_StellarSphere`）：

| Component | Material | 設定 |
|---|---|---|
| `PrimaryMesh`（C++） | `MI_Star_Sun` | 大小由星系 DataAsset 的 `Scale` 決定 |
| `GlowShell`（`PrimaryMesh` 的 child） | `MI_StarCorona_Sun` | `RelativeScale3D` 3、`Reverse Culling` 開啟、沒有 collision、不投射陰影 |

- Home、Dense、Sparse 三個星系的四顆恆星都使用 `BP_Star`。
- 所有外觀數值在 MI。光的顏色及強度在 `DA_StellarSystem_*` 的 `Stars[n].Light`，兩者互相獨立：改變其中一個時，另一個要人手配合。
- `Content/Stellar/MI_StarGlow`、`MI_StarGlowHaze` 是舊的光暈，已沒有使用。

## 2. M_Star_Surface

- 設定：Surface、Unlit、Opaque。只輸出 Emissive Color。
- `.ush`：`StarSurfaceEmissive`、`StarSurfacePatternMask`（`StarSurface.ush`）；`PlanetDomainWarp`、`PlanetFbm3D`（`PlanetNoise.ush`）；`PlanetAAStep`（`PlanetSurface.ush`）。
- 沒有獨立的 MF：一個 Custom node 把參數填入三個 struct，然後呼叫 `StarSurfaceEmissive`。
- 資料流：

```
MF_PlanetCoords ─ UnitPosition ─┐
dot(VertexNormalWS, CameraVector) = Facing ─┤
Time ─┤
參數 ─┴→ StarSurfaceEmissive ─→ Emissive Color
```

- 行為：
  - `Edge = 1 - saturate(Facing)`：圓面中心 0，輪廓 1。
  - 顏色：`CoreColor → MidColor` 用 `smoothstep(0, 1 - EdgeWidth, Edge)`，`MidColor → EdgeColor` 用 `smoothstep(1 - EdgeWidth, 1, Edge)`。向輪廓改變的是色相，不是亮度，所以圓面保持飽和。
  - 圖案：`P = UnitPosition × NoiseScale + Seed`；`Noise = saturate(fBM(P + DomainWarp(P, Time × FlowSpeed) × Warp, Detail) × 0.8 + 0.5)`。
    - 鏡頭接近時 fBM 在 `Detail` 之上追加最多 `CloseDetail` 個 octave，圖案的邊界因此有細節。做法見 `Content/Stellar/Planet/README.md` 的 `MF_FBM3D`。
    - `Terrace` 0：`smoothstep(TerraceCutLow, TerraceCutHigh, Noise)`。
    - `Terrace` 1：在兩個 cut 各做一次 `PlanetAAStep`，結果是 0、0.5、1 三個平面色階，邊緣有 anti-aliasing。
    - 顏色向 `PatternColor` 混合 `圖案 × PatternStrength`。`PatternStrength` 0 時不計算 noise。
  - 亮度：`lerp(CoreIntensity, EdgeIntensity, smoothstep(0, 1, Edge))`。
  - Rim：加上 `RimColor × RimIntensity × smoothstep(1 - RimWidth, 1, Edge)`。
- 參數（括號內是預設值，亦是 `MI_Star_Sun` 的數值）：

| Group | 參數 | 說明 |
|---|---|---|
| 01 Colors | `CoreColor` (#fff8d6)、`MidColor` (#ffd23f)、`EdgeColor` (#ff8a3c) | 圓面由中心到輪廓的顏色 |
| | `CoreIntensity` (1.3)、`EdgeIntensity` (1.1) | 中心及輪廓的 emissive 倍數 |
| | `EdgeWidth` (0.5) | `EdgeColor` 由輪廓向內延伸的範圍，0 至 1 |
| 02 Pattern | `Seed` (0)、`NoiseScale` (2)、`Warp` (0.6)、`Detail` (2)、`CloseDetail` (4)、`FlowSpeed` (0.03) | 與 `M_Planet_Terrain` 的同名參數相同 |
| | `PatternColor` (#fff3a8)、`PatternStrength` (0.6) | 圖案的顏色及混合量；0 = 沒有圖案 |
| | `Terrace` (1)、`TerraceCutLow` (0.45)、`TerraceCutHigh` (0.65) | 0 = 平滑，1 = 色階 |
| 03 Rim | `RimColor` (#ff5fa2)、`RimIntensity` (0.8)、`RimWidth` (0.2) | 輪廓的色環；`RimIntensity` 0 = 關閉 |

- 顏色的 hex 是 sRGB；material 內儲存的是 linear 數值。
- 亮度的選擇：`CoreIntensity` 8、`EdgeIntensity` 3 時，tonemapper 把整個圓面推向白色，圖案及邊緣顏色消失（2026-11-13，`L_SolarSystem`）。數值保持在 1 至 2，「亮」的感覺由 Bloom 提供。
- 限制：
  - 只可以在 pixel shader 使用。Mesh 必須是以 pivot 為中心的球體。
  - 鏡頭貼近時，畫面大部分是面向鏡頭的表面（`Facing` 接近 1），所以主要是 `CoreColor` 及圖案，`EdgeColor` 及 rim 只在地平線附近。
  - `MF_PlanetCoords` 讀取的極軸在恆星上沒有使用。
- 成本：`Detail` 2 時每個 pixel 3 次 simplex（warp 1、fBM 2）；貼近時最多再加 `CloseDetail` 次。Pixel shader instructions：480。GPU 時間未量度。

## 3. MI_Star_Sun

- Parent：`M_Star_Surface`。沒有 override：全部使用 parent 的預設值。

## 4. M_StarCorona

- 用途：畫在星體之外的圓形光暈，內有緩慢向外移動的明暗色帶。做法與 `M_PlanetAtmosphere` 相同（由它複製，所以 material 的設定一致），見 `Content/Stellar/Planet/README.md`。
- 設定：Surface、Unlit、Additive、`Disable Depth Test` 開啟。
- `.ush`：`StarCoronaGlow`（`StarCorona.ush`）；`PlanetAtmosphereJitter`（`PlanetAtmosphere.ush`）。沒有 noise。
- 外殼的大小：
  - `GlowShell` 的 `RelativeScale3D` 是 3。Material graph 內的 constant `ShellExtent`（3）必須與它相同：星體半徑 = `ObjectRadius ÷ ShellExtent`。
  - 沒有使用 Custom Primitive Data，不需要 C++ 傳入半徑。
  - 可見的範圍由 `Size` 控制，上限是 `ShellExtent − 1` = 2 個星體半徑；超過的部分會被限制在外殼之內。
- 行為：
  - 所有長度以星體半徑為單位，位置以球心為原點。Ray 由鏡頭出發，方向是 `-CameraVector`。
  - 輪廓是正圓：光暈的範圍是半徑 `1 + Size` 的球。
  - Ray 的範圍：進入該球的位置，至以下三者最近的一個：離開該球、碰到星體（單位球的解析式）、scene depth（星球、飛船等不透明物件）。
  - 這一段分為 12 步，起點以 pixel 位置的 noise 錯開。每一步：`t = 高度 ÷ Size`；顏色 `lerp(InnerColor, OuterColor, t)`；密度 `pow(1 − t, Falloff) × lerp(1, Band, BandStrength)`。
  - 色帶：`Band = 0.5 + 0.5 × cos(2π × (t × BandCount − Time × BandSpeed))`。亮的環由表面向外移動，到邊緣時因為密度降至 0 而淡出。
  - 亮度 = `(1 − exp(−累計密度 × 2.5)) × Intensity × (1 − CloseFade × 鏡頭在光暈內的深度)`。鏡頭在表面時深度是 1，在 `Size` 的高度或以外是 0。
- 參數（括號內是預設值，亦是 `MI_StarCorona_Sun` 的數值）：

| Group | 參數 | 說明 |
|---|---|---|
| 01 Look | `InnerColor` (#ffc84a)、`OuterColor` (#ff5fa2) | 貼近表面及光暈邊緣的顏色 |
| | `Intensity` (0.4) | 累計密度飽和時的亮度 |
| | `Size` (0.5) | 表面之上的可見範圍（星體半徑） |
| | `Falloff` (3) | 數值大 = 光暈較貼近表面 |
| 02 Bands | `BandStrength` (0.5) | 0 = 沒有色帶，只有靜止的漸層；1 = 色帶的暗處完全沒有光 |
| | `BandCount` (2) | 表面至邊緣之間的色帶數目 |
| | `BandSpeed` (0.05) | 每秒向外移動多少條色帶的闊度；0.05 = 每 20 秒移動一條。0 = 靜止 |
| 03 Close-up | `CloseFade` (0.6) | 0 = 鏡頭在光暈內時不減弱；1 = 在表面時完全消失 |

- 火舌已移除（2026-11-13）。之前的做法是每個 pixel 取樣一次 noise 來改變光暈伸出的距離：輪廓不是圓形，而且沿半徑方向沒有細節。要再加入時，noise 應在每一步以 3D 位置取樣，只改變光暈內部的明暗。
- 限制：
  - 只支援球體；`GlowShell` 的 mesh 必須與 `PrimaryMesh` 相同，而且以 pivot 為中心。
  - 視線穿過多條色帶時，各條的明暗互相平均，所以色帶的對比低於 `BandStrength` 的數值。`BandCount` 愈大愈不明顯。
  - 半透明物件與光暈之間沒有排序處理。星球的大氣外殼及光環同樣不做 depth test；它們與光暈重疊時的次序取決於 engine 的距離排序。
- 成本：222 個 pixel shader instructions（迴圈以一次計算）；12 步，沒有 noise。外殼是星體的 3 倍，貼近時佔滿畫面。GPU 時間未量度。
- `validate_material` 的 `translucent_no_opacity` 警告是預期的：Additive 的 Unlit material 只輸出 Emissive。

## 5. MI_StarCorona_Sun

- Parent：`M_StarCorona`。沒有 override。
