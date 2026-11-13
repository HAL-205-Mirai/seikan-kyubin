# Planet 材質

這個檔案說明 `Content/Stellar/Planet/` 內的 material、Material Function（MF）及相關 shader 檔案，令讀者不需要打開 binary 資產。

- 更新規則：建立或修改 MF、material、`.ush` 的同一個 commit 內更新這個檔案。
- 兩者不一致時以資產為準，並立即修正這個檔案。
- Editor 不識別 `.md`：這個檔案不會出現在 Content Browser，cook 時亦不會打包。

## 1. 結構

```
Shaders/
├─ PlanetNoise.ush      simplex noise、fBM、domain warp
└─ PlanetSurface.ush    height ramp、craters、gas bands、storm、polar cap、AO、normal、anti-aliased step、clouds、stylize
                        （內部 include PlanetNoise.ush）
├─ PlanetAtmosphere.ush 大氣的 ray march
└─ PlanetRing.ush       光環的表面，以及光環投在星球上的陰影
Content/Stellar/Planet/
├─ Functions/           MF：每個 MF 是一個 Custom node，呼叫 .ush 內的一個函數
├─ M_Planet_Terrain     表面的 master material（Default Lit、Opaque、world-space normal）
├─ MI_Planet_KawaiiTerra
├─ MI_Planet_MochiMoon
│  └─ MI_Planet_Mercury、MI_Planet_Venus、MI_Planet_Mars（parent 是 MI_Planet_MochiMoon）
├─ M_Planet_GasGiant    氣體巨星表面的 master material（設定與 M_Planet_Terrain 相同）
├─ MI_Planet_GasGiant
│  └─ MI_Planet_Jupiter、MI_Planet_Saturn、MI_Planet_Uranus、MI_Planet_Neptune（parent 是 MI_Planet_GasGiant）
├─ M_PlanetRing         光環的 master material（Unlit、Translucent、不做 depth test）
├─ MI_PlanetRing_Saturn、MI_PlanetRing_Uranus、MI_PlanetRing_Neptune
├─ M_PlanetAtmosphere   大氣外殼的 master material（Unlit、Additive、不做 depth test）
├─ MI_PlanetAtmosphere_KawaiiTerra
├─ MI_PlanetAtmosphere_MochiMoon
├─ MI_PlanetAtmosphere_Venus、MI_PlanetAtmosphere_Mars
├─ MI_PlanetAtmosphere_Jupiter、MI_PlanetAtmosphere_Saturn
└─ MI_PlanetAtmosphere_Uranus、MI_PlanetAtmosphere_Neptune
```

- 邏輯放在 `.ush`（文字檔，可以 diff 及 review）；MF 只是 material graph 的介面。
- Custom node 以 `Include File Paths` 引用 `/Project/PlanetNoise.ush` 或 `/Project/PlanetSurface.ush`。Engine 在啟動時把專案的 `Shaders/` 資料夾 mapping 為 `/Project`。
- 修改 `.ush` 後，如果 material 沒有自動重新編譯，在 Material Editor 按 Apply，或執行 console command `recompileshaders changed`。

## 2. 資料流（`M_Planet_Terrain`）

```
MF_PlanetCoords ─ UnitPosition ─→ × NoiseScale + Seed ─→ P
                                   P ─→ MF_DomainWarp(P, Time × FlowSpeed) ─→ × Warp ─→ + P
                                                                             └→ MF_FBM3D(·, Detail) ─→ × 0.8 + 0.5 ─→ saturate = Terrain
Terrain ─→ [static switch Craters] + MF_PlanetCraters(UnitPosition, Seed, CraterScale, CraterDensity) × CraterStrength = Height
Height ─→ MF_PlanetHeightRamp ─→ Color, Roughness, ReliefHeight
           └→ MF_PlanetPolarCap(Latitude, Terrain) ─→ Color, Roughness, ReliefMask
              └→ [static switch Clouds] MF_PlanetClouds(UnitPosition, PoleAxis, MF_SunDir.Direction, Billow = MF_DomainWarp 的 Warp.R)
                 ─→ Color → Base Color
                    Roughness → Roughness
                    ReliefMask
ReliefHeight, Bump × ReliefMask ─→ MF_HeightToNormal ─→ Normal
ReliefHeight, ReliefMask, HeightAO ─→ MF_HeightAO ─→ Ambient Occlusion
Base Color, AO, Normal, MF_SunDir ─→ MF_NPR_Stylized ─→ Emissive Color
```

- `Clouds` 關閉時，`MF_PlanetPolarCap` 的輸出直接使用，雲的計算不會編譯進 shader。
- `Craters` 關閉時，`Terrain` 直接作為 `Height`，隕石坑的計算不會編譯進 shader。
- `MF_PlanetPolarCap` 的 `Terrain` 輸入使用沒有隕石坑的 `Terrain`。

- 高度來源（Terrain）是這個 family 專用；之後的 ramp、cap、normal、AO 是所有 family 共用。
- `MF_FBM3D` 及 `MF_DomainWarp` 是地形的 noise 入口。
- 以 Volume Texture 代替 noise 的做法已試驗並放棄：128³、每格 16 個 texel 時，貼近星球會看到 texel 的格線及鋸齒（2026-11-12）。

## 3. Material Functions

所有 MF 在 Material Function library 的 `Planet` 分類。預設值一欄為空，表示必須連接。

### MF_PlanetCoords

- 用途：提供星球表面 pixel 的球面座標。
- 使用者：`M_Planet_Terrain`。

| 輸出 | 類型 | 說明 |
|---|---|---|
| `UnitPosition` | V3 | Mesh space 內由球心指向 pixel 的方向，長度 1。跟隨星球自轉 |
| `PoleAxis` | V3 | Mesh space 的自轉軸，長度 1 |
| `Latitude` | S | `dot(UnitPosition, PoleAxis)`：南極 -1，赤道 0，北極 1 |

- 行為：
  - `UnitPosition = normalize(World Position 轉為 Local)`。
  - `PoleAxis` 讀取 Custom Primitive Data slot 0–2（vector parameter `PoleAxis`，佔用 slot 0–3）。
  - 長度平方小於 0.5 時改用 +Z。原因：沒有設定 Custom Primitive Data 的 primitive 讀到的是 0，不是 parameter 的預設值（例如 Material Editor 的 preview）。
- 限制：mesh 必須是以 pivot 為中心的球體。沒有輸入。

### MF_FBM3D

- 用途：在 3D 位置取 fractal simplex noise。
- `.ush`：`PlanetFbm3D`（`PlanetNoise.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Position` | V3 |  | 取樣位置；1 單位是一個 noise cell |
| `Octaves` | S | 3 | 任何距離都計算的 octave 數目，1 至 6 |
| `CloseOctaves` | S | 0 | 鏡頭接近時在 `Octaves` 之上追加的 octave 數目上限。0 = 不追加 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Noise` | S | 約 -1 至 1 |

- 行為：每個 octave 的振幅是上一個的一半（由 0.5 開始），位置為 `p × 2.03 + 11.7`。
- 追加的 octave（`PlanetFbm3D` 的四個參數版本）：
  - 第 n 個 octave 的紋理闊度約是 `1 ÷ 2.03ⁿ` 個 noise cell。它只在這個闊度大於 3 個 pixel（`PlanetFbmMinFeaturePixels`）時加入；更細的 octave 小於 pixel，只會閃爍。
  - Pixel 的大小由 `PlanetPixelSize`（`ddx`／`ddy`）量度。可用的 octave 數目 = `1 − log(pixel 大小 × 3) ÷ log(2.03)`，限制在 `Octaves` 至 `Octaves + CloseOctaves` 之間。
  - 數目是小數：最後一個 octave 按小數部分加權，所以鏡頭移動時細節是淡入，不會跳變。
  - 總數上限是 10（`PlanetFbmMaxOctaves`）。
  - 追加不只在貼近時發生：星體在畫面上愈大，可用的 octave 愈多。星體佔畫面高度約三分之一時已經有部分追加的 octave。
  - `PlanetPixelSize` 不可以在分支或迴圈內呼叫；在分支內取樣的函式（`PlanetGasNoise`、`StarSurfacePatternMask`）由呼叫者在分支之前量度後傳入。
- 兩個參數的版本 `PlanetFbm3D(p, Octaves)` 不追加；雲使用這個版本。
- 成本：每個 octave 一次 simplex 計算。貼近時最多是 `Octaves + CloseOctaves` 次。
- Custom node 的 `Include File Paths` 是 `/Project/PlanetNoise.ush`。Monolith 不能在 material function 內設定這個欄位，亦不能更新 function 內的 Custom node：需要以 `build_function_graph` 新增節點、接線、刪除舊節點，然後以 editor Python 設定 `include_file_paths`（2026-11-13）。
- 原型對應：`src/shaders/planet.ts` 的 `planetFbm`。

### MF_DomainWarp

- 用途：產生三個數值，用來偏移取樣位置。
- `.ush`：`PlanetDomainWarp`、`PlanetSimplex3DWithGradient`（`PlanetNoise.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Position` | V3 |  | 取樣位置 |
| `FlowOffset` | S | 0 | `Time × FlowSpeed`；0 是靜止 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Warp` | V3 | 每個 channel 約 -1 至 1。乘以 warp 強度後加到位置 |

- 行為：三個數值是一次 simplex noise 沿 X、Y、Z 的斜率，除以 `PlanetSimplexGradientSpread`（4.44）後與 noise 值有相同的分佈闊度。
  - 斜率由 noise 的公式直接得出，不需要額外取樣。
  - 與三次獨立 noise 的分別：位置會被推向 noise 的高處或低處，圖案帶有收束及漩渦的形狀。
  - `Warp` 的 R channel 同時供 `MF_PlanetClouds` 的 `Billow` 使用。
- 成本：一次 simplex 計算。
- 原型對應：`planetHeight` 開頭的 `warp`。原型用三次獨立的 noise；這裏為了成本改用斜率。

### MF_PlanetCraters

- 用途：產生隕石坑的高度偏移：碗形凹陷加凸起的坑邊。加到 terrain 的高度後再進入 `MF_PlanetHeightRamp`，所以顏色、normal 及 AO 自動跟隨。
- `.ush`：`PlanetCraterHeight`（`PlanetSurface.ush`）、`PlanetHashCell`（`PlanetNoise.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `UnitPosition` | V3 |  | 來自 `MF_PlanetCoords` |
| `Seed` | S | 0 | 移動隕石坑的格網 |
| `Scale` | S | 4 | 每個星球半徑的格數。數值大 = 坑較細較多 |
| `Density` | S | 0.5 | 有隕石坑的格子比例，0 至 1 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `HeightOffset` | S | 坑底約 -0.18，坑邊約 0.09，坑外 0。重疊的坑會相加 |

- 行為：
  - 3D 格網，每個有坑的格子有一個坑：中心在格內的隨機位置，半徑是 0.15 至 0.33 格。
  - 以坑的半徑為單位的距離 `d`：`d < 1` 是碗（`d² - 1`）；坑邊在 `d = 1`，闊度至 `d = 0.5` 及 `1.5`。
  - 坑的影響範圍最遠是 1.5 × 0.33 = 0.5 格，所以每個 pixel 只需檢查最近的 2×2×2 = 8 格。修改 `PlanetCraterRadiusRange` 時必須保持這個上限，否則坑會在格的邊界被切斷。
  - 一格小於 4 個 pixel（每個 pixel 0.25 格）時隕石坑完全淡出，由每個 pixel 0.08 格開始；淡出後不執行迴圈。
  - Hash 是整數運算（PCG3D），每格一次，不同 GPU 的結果相同。
- 限制：只可以在 pixel shader 使用。球面只切過 3D 格網的一部分，所以畫面上坑的數目少於 `Density` 的比例，大小亦不一。
- 成本：8 格，每格一次 hash；沒有 simplex 計算。
- 原型對應：`planetHeight` 的「Craters」。原型檢查 27 格、每格兩次 `sin` hash、坑的半徑是 0.25 至 0.55 格、坑邊用 `exp`；這裏為了成本改為 8 格，所以同一個 `Scale` 之下坑較細。

### MF_PlanetGasSurface

- 用途：氣體巨星的表面圖案：被 noise 彎曲的緯度色帶，以及一個把色帶捲成螺旋並持續旋轉的風暴。`Height` 交給 `MF_PlanetHeightRamp`（`SeaLevel` 0）轉為顏色。
- `.ush`：`PlanetGasSurface`、`PlanetGasBandHeight`、`PlanetGasNoise`（`PlanetSurface.ush`）；`PlanetHashCell`、`PlanetFbm3D`、`PlanetDomainWarp`（`PlanetNoise.ush`）。
- 使用者：`M_Planet_GasGiant`。Noise 在這個 MF 內計算，不經過 `MF_FBM3D` 及 `MF_DomainWarp`：風暴需要在扭曲後的位置重新取樣。
- 所有輸入必須連接，沒有預設值。Custom node 的程式碼只是把輸入填入三個 struct，然後呼叫 `PlanetGasSurface`。

| 輸入 | 類型 | 說明 |
|---|---|---|
| `UnitPosition`、`PoleAxis` | V3 | 來自 `MF_PlanetCoords` |
| `Time` | S | 秒；驅動 noise 的流動及風暴的旋轉 |
| `Seed` | S | 移動 noise，並改變每條色帶的高度 |
| `NoiseScale`、`Warp`、`Detail`、`CloseDetail`、`FlowSpeed` | S | 與 `M_Planet_Terrain` 的同名參數相同 |
| `BandStretch` | S | Noise 沿東西方向拉長的倍數 |
| `BandFrequency` | S | 每個半球的色帶數目 |
| `BandTurbulence` | S | Noise 為 1 時色帶邊緣移動的距離，以色帶闊度為單位 |
| `BandVariation` | S | 0：色帶在 0 與 1 之間交替。1：每條色帶是隨機高度 |
| `BandSoftness` | S | 兩條色帶之間混合範圍的一半，以色帶闊度為單位。0 = 硬邊，0.5 = 平滑的波浪 |
| `BandStreaks` | S | Noise 改變色帶內部高度的幅度（色帶內的細紋） |
| `BandPolarTurbulence` | S | 兩極額外的擾動，是 `BandTurbulence` 的倍數 |
| `StormAmount` | S | 0 = 沒有風暴：沒有扭曲，沒有染色 |
| `StormLatitudeDeg`、`StormLongitudeDeg` | S | 風暴中心；經度 0 是固定在 mesh 上的一個方向 |
| `StormSize` | V2 | 橢圓的半徑（星球半徑）：東、北 |
| `StormTwist` | S | 風暴中心的旋轉量（radians）。0 = 沒有螺旋；正負號決定方向 |
| `StormInfluence` | S | 扭曲在這個倍數的橢圓半徑處減至 0；最少 1 |
| `StormEdgeSoftness` | S | 染色邊緣的闊度（橢圓半徑）。0 = 硬邊 |
| `StormRimDarkness` | S | 邊緣內側一圈深色環減去的高度 |
| `StormSpinDegPerSec` | S | 風暴中心的旋轉速度；0 = 靜止 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Height` | S | 0 至 1 |
| `StormTint` | S | 風暴顏色的混合量，0 至 1 |
| `Noise` | S | 色帶的 noise，0 至 1（供 `MF_PlanetPolarCap` 的 `Terrain`） |

- 行為（色帶）：
  - Noise 的取樣位置先把垂直於極軸的部分除以 `BandStretch`，所以擾動是沿緯度流動的長條。
  - `Band = Latitude × BandFrequency + Noise × BandTurbulence × (1 + BandPolarTurbulence × Latitude²)`；色帶的中心在整數位置。
  - 每條色帶的高度 = `lerp(色帶編號的奇偶, hash, Variation)`。`Variation` 0.5 時色帶保持深淺交替，同時每條的顏色不同。
  - 每個 pixel 只混合最近的兩條色帶。混合範圍不會小於一個 pixel，所以硬邊有 anti-aliasing；遠距離時色帶小於一個 pixel，結果是兩條色帶的平均。
  - `Latitude` 是沿極軸的位置（緯度的 sine），所以色帶沿極軸等距，接近兩極時在表面上較闊。
  - 最後加上 `Noise × BandStreaks`。
- 行為（風暴）：
  - 風暴不是覆蓋在色帶上的顏色。它把色帶及 noise 的取樣位置繞風暴中心旋轉：角度在中心是 `StormTwist`，向外按 `(1 − 距離 ÷ StormInfluence)²` 減至 0。直的色帶因此被捲成螺旋，附近的色帶亦會彎曲。
  - 位置在風暴中心的切面上量度（東、北兩個方向，除以 `StormSize`），旋轉沿橢圓進行。不使用 `atan`，沒有經線接縫。只影響中心所在的半球。
  - 旋轉動畫：直接以時間增加角度，螺旋會無限收緊成細線。所以圖案計算兩次，兩者相差半個週期，各自在 2 radians（`PlanetGasStormWindUpRadians`）之內由鬆到緊，然後重新開始；一個在重新開始時，畫面顯示的是另一個。
  - 只有扭曲範圍內的 pixel（`StormInfluence` 倍的橢圓）計算兩次；範圍外只計算一次。分支內沒有 `ddx`／`ddy`（色帶的 pixel 闊度在分支之前量度），所以 compiler 可以保留分支。
  - 染色：`StormTint` = 橢圓內（邊緣闊度 `StormEdgeSoftness`）× `StormAmount`，淺色的色帶只染 70%，令螺旋在風暴內仍然可見。邊緣內側的高度減去 `StormRimDarkness`，成為一圈深色環。
- 限制：只可以在 pixel shader 使用。只有一個風暴。`StormTwist` 太大時螺旋的條紋會小於一個 pixel。
- 成本：風暴範圍外 4 次 simplex（warp 1、noise 3）；範圍內 8 次。鏡頭接近時每次 noise 最多再加 `CloseDetail` 次（見 `MF_FBM3D`）。
- 追加的 octave 以沿極軸方向（沒有拉長）的 pixel 大小計算；風暴範圍內的 pixel 大小乘以 `1 + |旋轉角度|`，與色帶的處理相同。
- 原型對應：`planetHeight` 的「Gas-giant bands」（`sin` 條紋）及 `planetRecipe.ts` recipe 2（每條色帶以 hash 選色、一個單色橢圓的 storm）。色帶合併為一條公式；風暴改為扭曲取樣位置。差速自轉及 `bandTwist` 沒有移植。

### MF_PlanetRingShadow

- 用途：光環投在星球表面的陰影。
- `.ush`：`PlanetRingShadowOnPlanet`（`PlanetRing.ush`）。
- 使用者：`M_Planet_GasGiant`。

| 輸入 | 類型 | 說明 |
|---|---|---|
| `UnitPosition`、`PoleAxis` | V3 | 來自 `MF_PlanetCoords`。光環在垂直於 `PoleAxis` 的平面上 |
| `SunDirection` | V3 | World space，來自 `MF_SunDir`；MF 內部轉為 mesh space |
| `InnerRadius`、`OuterRadius` | S | 光環的內、外半徑（星球半徑）。`OuterRadius` 不大於 `InnerRadius` = 沒有光環，輸出 0 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Shadow` | S | 陰影內 1，陰影外 0；邊緣闊 0.04 個星球半徑 |

- 行為：由表面的點向太陽畫一條 ray，計算它穿過赤道平面的位置；位置在兩個半徑之間就是陰影。只是一次 ray 與平面的相交，沒有 shadow map。
- 限制：陰影不反映光環的環縫及透明度；整個光環的陰影深度相同。
- 原型對應：`planetRingShadow`。

### MF_AAStep

- 用途：有 anti-aliasing 的 step。
- `.ush`：`PlanetAAStep`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Value` | S |  | 要切割的數值，必須逐 pixel 變化 |
| `Edge` | S | 0.5 | 切割位置 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Mask` | S | 低於 `Edge` 為 0，高於為 1；過渡寬度約一個 pixel |

- 行為：`smoothstep(Edge - w, Edge + w, Value)`，`w = |ddx(Value)| + |ddy(Value)| + 0.001`。
- 限制：只可以在 pixel shader 使用。
- 備註：`MF_PlanetHeightRamp` 在 `.ush` 內直接呼叫 `PlanetAAStep`，沒有經過這個 MF。這個 MF 供 material graph 使用。

### MF_PlanetHeightRamp

- 用途：由一個高度值得出海及陸地的顏色、roughness、陸地 mask 及 relief 高度。
- `.ush`：`PlanetHeightRamp`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Height` | S |  | 表面高度 0 至 1 |
| `SeaLevel` | S | 0.5 | 低於這個高度是海。0 = 沒有海：`Land` 固定是 1，`ReliefHeight` 不設下限（隕石坑的坑底可以低於 0） |
| `Terrace` | S | 0 | 0：陸地顏色平滑過渡。1：三個平面色階 |
| `TerraceCuts` | V2 | (0.42, 0.6) | 兩個色階分界的陸地高度（海面以上 0 至 1） |
| `ShallowBandWidth` | S | 0.12 | 海面以下由深色過渡到淺色的高度範圍 |
| `DeepColor`、`ShallowColor` | V3 |  | 深海、淺海 |
| `LowColor`、`MidColor`、`HighColor` | V3 |  | 陸地三個色階 |
| `OceanRoughness` | S | 0.12 |  |
| `LandRoughness` | S | 0.7 |  |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Color` | V3 |  |
| `Roughness` | S |  |
| `Land` | S | 海 0，陸地 1，有 anti-aliasing |
| `ReliefHeight` | S | 供 normal 及 AO 使用的高度 |

- 行為：
  - `LandHeight = saturate((Height - SeaLevel) / (1 - SeaLevel))`。
  - `Terrace = 0`：`Low → Mid` 用 `smoothstep(0, 0.5)`，`Mid → High` 用 `smoothstep(0.5, 1)`。
  - `Terrace = 1`：在 `TerraceCuts` 的兩個位置以 `PlanetAAStep` 切割。
  - `ReliefHeight`：`Terrace = 0` 時是 `max(Height, SeaLevel)`（海面是平的）；`Terrace = 1` 時是兩級軟階梯（每級 ±0.04）加 `Height × 0.3`。
- 原型對應：`PLANET_ALBEDO` 的「Ocean and land height ramps」。

### MF_PlanetPolarCap

- 用途：在兩極覆蓋冰冠，邊緣由 terrain 打散。
- `.ush`：`PlanetPolarCap`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Color` | V3 |  | 冰冠之下的顏色 |
| `Roughness` | S |  | 冰冠之下的 roughness |
| `Latitude` | S |  | 來自 `MF_PlanetCoords` |
| `Terrain` | S | 0.5 | 0 至 1 的 noise；0.5 = 邊緣是直線 |
| `Amount` | S | 0.18 | 冰冠沿極軸的大小。0 = 沒有冰冠 |
| `CapColor` | V3 | (0.9, 0.95, 1) |  |
| `CapRoughness` | S | 0.35 |  |
| `EdgeNoise` | S | 0.3 | `Terrain` 移動邊緣的幅度 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Color` | V3 |  |
| `Roughness` | S |  |
| `ReliefMask` | S | 冰冠外 1，冰冠上 0.3 |
| `Ice` | S | 冰冠外 0，冰冠上 1 |

- 行為：`Ice = smoothstep(1 - Amount, 1.04 - Amount, |Latitude| + (Terrain - 0.5) × EdgeNoise)`。
- 原型對應：`PLANET_ALBEDO` 的「Polar ice caps」。原型的 `CapRoughness` 及 `EdgeNoise` 是固定值，這裏改為輸入。

### MF_HeightToNormal

- 用途：以高度值傾斜 world-space normal，不需要 normal map。
- `.ush`：`PlanetHeightToNormal`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Height` | S |  | Relief 高度 0 至 1。`Bump = 1` 時整個範圍是星球半徑的 5% |
| `Bump` | S | 1 | 起伏強度。傳入前先乘以 relief mask |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Normal` | V3 | World space |

- 行為：以 `ddx`／`ddy` 計算 surface gradient（Mikkelsen），不需要額外取樣高度。MF 內部讀取 camera-relative World Position、`VertexNormalWS` 及 `ObjectRadius`。傾斜量的長度上限是 1.5。
- 限制：
  - 只可以在 pixel shader 使用。
  - Material 的 `Tangent Space Normal` 必須關閉。
  - 以 2×2 pixel 為單位計算，貼近時可能有方塊感。
- 原型對應：`PLANET_NORMAL`。

### MF_HeightAO

- 用途：由 relief 高度得出 ambient occlusion：低處較暗。
- `.ush`：`PlanetHeightAO`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `ReliefHeight` | S |  | 來自 `MF_PlanetHeightRamp` |
| `ReliefMask` | S | 1 | 沒有起伏的位置為 0 |
| `Strength` | S | 0.75 | 0 = 關閉 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `AmbientOcclusion` | S | 1 = 沒有遮蔽 |

- 行為：`lerp(1, saturate(0.3 + ReliefHeight × 1.3), Strength × ReliefMask)`。
- 限制：Material 的 Ambient Occlusion 只影響間接光（Sky Light、Lumen），不影響 directional light。

### MF_SunDir

- 用途：提供星球的太陽方向及照度。所有需要光源方向的 MF 由這裏取得，改變來源時只需要修改這個 MF。

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Direction` | V3 | World space，由星球指向太陽，長度 1 |
| `Illuminance` | V3 | 光源顏色 × 強度 |

- 行為：
  - 讀取 Custom Primitive Data（由 `APlanet::ApplySunLight` 寫入星球表面及大氣外殼，兩者使用相同的 slot）：

    | Slot | Parameter | 內容 |
    |---|---|---|
    | 4–6 | `SunDirection` | 太陽方向，world space |
    | 8–10 | `SunIlluminance` | 星系內各恆星的 `Light.Color × Light.Intensity` 的總和 |

  - `SunDirection` 的長度平方小於 0.5 時（Material Editor 的 preview、不屬於星系的星球、沒有恆星的星系），改用 level 的 directional light：`SkyAtmosphereLightDirection` 及 `SkyAtmosphereLightIlluminanceOnGround`。
- 限制：
  - Material 只處理一個太陽。星系有多於一顆恆星時，方向是各恆星方向按亮度加權的總和（`StarLightMath::CombinedSunLight`）。
  - 方向以星球中心計算，整個星球相同。
  - 照度不包括 Point Light 的距離衰減（見第 5 節）。在最內的軌道差異少於 1%；在最外的軌道，material 自行計算的部分比 Point Light 的實際亮度高最多 23%。
  - Fallback 只讀取一個光源：`Atmosphere Sun Light` 開啟（預設）而且最亮的 directional light。

### MF_PlanetClouds

- 用途：在表面之上加一層漂移的雲，並在雲之下的地面加軟陰影。
- `.ush`：`PlanetApplyClouds`、`PlanetCloudCoverage`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Color` | V3 |  | 雲之下的顏色 |
| `Roughness` | S |  |  |
| `ReliefMask` | S | 1 |  |
| `UnitPosition` | V3 |  | 來自 `MF_PlanetCoords` |
| `PoleAxis` | V3 |  | 來自 `MF_PlanetCoords`；雲繞這個軸漂移 |
| `SunDirection` | V3 |  | World space，來自 `MF_SunDir` |
| `Seed` | S | 0 |  |
| `Octaves` | S | 3 | 上限 4；陰影固定用 1 |
| `Cover` | S | 0.4 | 0 = 沒有雲，1 = 全部覆蓋 |
| `Softness` | S | 0.08 | 雲邊緣的寬度；數值小 = 卡通式硬邊 |
| `Scale` | S | 2.5 | 數值大 = 雲較細 |
| `SpeedDegPerSec` | S | 3 | 相對地面的漂移速度 |
| `CloudColor` | V3 | (1, 1, 1) |  |
| `Shadow` | S | 0.5 | 雲影的深度；0 = 不計算雲影 |
| `ShadowOffset` | S | 0.06 | 雲影與雲的距離（星球半徑） |
| `Billow` | S | 0 | 約 -1 至 1；扭曲雲的形狀。`M_Planet_Terrain` 連接 `MF_DomainWarp` 的 `Warp.R`，不需要額外的 noise 取樣。0 = 不扭曲 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Color` | V3 |  |
| `Roughness` | S | 雲之下為 1 |
| `ReliefMask` | S | 輸入的 mask；雲之下為 0 |
| `Cloud` | S | 雲的覆蓋率 0 至 1 |

- 行為：
  - 雲的位置 = `UnitPosition` 繞 `PoleAxis` 旋轉 `Time × SpeedDegPerSec`，再乘以 `Scale`。
  - 覆蓋率 = `smoothstep(1 - Cover, 1 - Cover + Softness, fBM)`，fBM 的取樣位置偏移 `Billow × 0.5`。
  - `Billow` 來自地形的 warp，固定在地面上；雲在它之上漂移，所以雲的形狀會隨時間改變。`FlowSpeed` 不是 0 時它也跟隨地形流動。
  - 雲影 = 在 `UnitPosition + SunDirection × ShadowOffset` 再取樣一次覆蓋率（只用 1 個 octave，形狀比雲粗）；只在受光面出現；`Color × (1 - Shadow × 0.75 × 雲影 × (1 - Cloud))`。
  - MF 內部把 `SunDirection` 由 world space 轉為 mesh space。
- 成本：`Octaves = 3` 時 3 次 simplex；雲影再加 1 次。
- 原型對應：`planetClouds` 及 `PLANET_ALBEDO` 的雲段落。原型固定繞 Y 軸漂移，這裏改為繞 `PoleAxis`；`ShadowOffset` 在原型是固定值；原型的 billow 是獨立而且隨時間改變的 noise，雲影用 2 個 octave。

### MF_NPR_Stylized

- 用途：Default Lit 沒有的風格化光照：背光面的色調（shade）及輪廓光（rim）。
- `.ush`：`PlanetStylizeEmissive`（`PlanetSurface.ush`）。

| 輸入 | 類型 | 預設值 | 說明 |
|---|---|---|---|
| `Albedo` | V3 |  | 表面的 Base Color；shade 會乘以它 |
| `AmbientOcclusion` | S | 1 | 令低處的 shade 變暗 |
| `Normal` | V3 |  | World-space shading normal |
| `SunDirection` | V3 |  | 來自 `MF_SunDir` |
| `SunIlluminance` | V3 | (3, 3, 3) | 來自 `MF_SunDir`；只使用亮度 |
| `ShadeColor` | V3 |  | 背光面的色調 |
| `ShadeStrength` | S | 0.4 | 0 = 關閉 |
| `RimColor` | V3 |  |  |
| `RimIntensity` | S | 0.5 | 0 = 關閉 |
| `RimWidth` | S | 0.25 | Rim 由輪廓向內延伸的範圍，0 至 1 |
| `RimSoftness` | S | 0.1 | Rim 內側邊緣的寬度 |
| `RimLightSide` | S | 0.6 | 1 = 只在受光面，-1 = 只在背光面，0 = 整圈 |

| 輸出 | 類型 | 說明 |
|---|---|---|
| `Emissive` | V3 | 連接到 Emissive Color |

- 行為：
  - `Shade = Albedo × ShadeColor × ShadeStrength × AO × (1 - saturate(N·L))`。
  - `Rim = RimColor × RimIntensity × smoothstep(1 - RimWidth, 1 - RimWidth + RimSoftness, 1 - N·V)`，再按 `RimLightSide` 偏向受光面或背光面。
  - 結果乘以 `光源亮度 ÷ 3`。3 lux 是原型的光源強度；光源變亮或變暗時，shade 及 rim 與受光面保持比例。
- 限制：由 Emissive 輸出，所以不受 cast shadow 影響；其他星球的陰影不會令 shade 及 rim 變暗。
- 原型對應：`src/shaders/stylized.ts` 的 `STYLIZED_POST_LIGHTS`。toon、terminator、gradient、outline 未移植。

## 4. Materials

### M_Planet_Terrain

- 設定：Surface、Opaque、Default Lit、`Tangent Space Normal` 關閉。
- Static switch：`Craters`（預設關閉）。
- Static switch：`Clouds`（預設開啟）。Graph 內有三個同名的 switch node（Color、Roughness、ReliefMask），它們是同一個參數；Monolith `validate_material` 的 `duplicate_parameter_name` 警告是預期的。
- 輸出：Base Color、Roughness、Normal、Ambient Occlusion、Emissive Color。
- Custom Primitive Data（由 `APlanet::ApplySurfacePoleAxis` 寫入 `PrimaryMesh`）：

| Slot | 內容 |
|---|---|
| 0–2 | 極軸：已 normalise 的 `SpinAxis`，mesh space |
| 3 | 保留（vector parameter 佔用四個 slot） |
| 4–6、8–10 | 太陽方向及照度，見 `MF_SunDir` |

- 參數（括號內是 Kawaii Terra 的數值，亦是 material 的預設值）：

| Group | 參數 |
|---|---|
| 01 Noise | `Seed` (0)、`NoiseScale` (1.2)、`Warp` (0.25)、`Detail` (3)、`CloseDetail` (4)、`FlowSpeed` (0) |
| 02 Terrain | `SeaLevel` (0.52)、`Terrace` (1)、`TerraceCutLow` (0.42)、`TerraceCutHigh` (0.6)、`ShallowBandWidth` (0.12)、`Bump` (1)、`HeightAO` (0.75) |
| 03 Colors | `DeepColor` (#4a5cff)、`ShallowColor` (#6fe3ff)、`LowColor` (#8fe08a)、`MidColor` (#f7e08a)、`HighColor` (#ff9ec7) |
| 04 Surface | `OceanRoughness` (0.12)、`LandRoughness` (0.7) |
| 05 Polar Cap | `PolarCapAmount` (0.18)、`PolarCapColor` (#f4f8ff)、`PolarCapRoughness` (0.35)、`PolarCapEdgeNoise` (0.3) |
| 06 Clouds | `Clouds`（switch，開）、`CloudCover` (0.4)、`CloudSoftness` (0.08)、`CloudScale` (2.5)、`CloudSpeedDegPerSec` (3)、`CloudColor` (#ffffff)、`CloudShadow` (0.5)、`CloudShadowOffset` (0.06) |
| 07 Stylize | `ShadeColor` (#7b5cff)、`ShadeStrength` (0.4)、`RimColor` (#9fe8ff)、`RimIntensity` (0.5)、`RimWidth` (0.25)、`RimSoftness` (0.1)、`RimLightSide` (0.6) |
| 08 Craters | `Craters`（switch，關）、`CraterStrength` (1)、`CraterScale` (4)、`CraterDensity` (0.5) |

- `FlowSpeed` 是 0：地形是固定圖案，只有雲會移動。原型的 Kawaii Terra 是 0.03（地形緩慢流動），這裏刻意不跟隨。只在液態或氣態外觀的 MI 內提高這個數值。
- 顏色的 hex 是 sRGB；material 內儲存的是 linear 數值。
- `CloseDetail`：鏡頭接近時地形在 `Detail` 之上追加的 octave 數目上限，0 至 4（見 `MF_FBM3D`）。0 = 任何距離都是相同的圖案。它令海岸線及色階的邊界在近看時有細節；`Terrace` 0 的平滑漸層受影響較少，因為追加的 octave 振幅很小。
- 雲使用地形的 `Seed` 及 `Detail`，不使用 `CloseDetail`：雲影只用 1 個 octave，雲的細節太多時兩者不配合。
- 成本：`Detail = 3` 時每個 pixel 有 8 次 simplex 計算（warp 1、地形 3、雲 3、雲影 1）。`Clouds` 關閉時是 4 次。貼近時地形最多再加 `CloseDetail` 次。Pixel shader instructions：1003（`Clouds` 開啟、`Craters` 關閉；加入 `CloseDetail` 之前是 988）；`Clouds` 關閉、`Craters` 開啟（即 `MI_Planet_MochiMoon`）在加入 `CloseDetail` 之前是 708，之後未重新量度。
  - 一個星球佔滿 2560×1440 畫面時（RTX 3080），每次 simplex 約 0.09 ms；BasePass 約 1.0 至 1.3 ms。

### MI_Planet_KawaiiTerra

- Parent：`M_Planet_Terrain`。現在沒有 override：全部使用 parent 的預設值。

### MI_Planet_MochiMoon

- Parent：`M_Planet_Terrain`。用途：岩石星球（Mercury、Venus、Mars）的基礎外觀；各星球之後以它為 parent 建立 child MI。
- `DA_PlanetVisuals` 的 `visual-2`；`BP_Planet_MochiMoon` 選用它。
- Override（其餘使用 parent 的預設值）：

| Group | Override |
|---|---|
| 01 Noise | `NoiseScale` 1.5、`Warp` 0.2 |
| 02 Terrain | `SeaLevel` 0、`Terrace` 0、`Bump` 1.2 |
| 03 Colors | `LowColor` #c9b8d8、`MidColor` #e8dcef、`HighColor` #fff6fb |
| 04 Surface | `LandRoughness` 0.85 |
| 05 Polar Cap | `PolarCapAmount` 0 |
| 06 Clouds | `Clouds` 關 |
| 07 Stylize | `ShadeColor` #9b7bff、`RimColor` #ffffff、`RimIntensity` 0.6、`RimWidth` 0.3、`RimLightSide` 0 |
| 08 Craters | `Craters` 開、`CraterScale` 3、`CraterDensity` 0.75 |

- `CraterScale` 及 `CraterDensity` 與原型（4、0.55）不同：這裏的坑相對格子較細，所以用較少的格及較高的比例。
- 原型的描邊（inverted hull，2 px，#5a3a6b）不移植。輪廓的清晰度由 rim（`RimIntensity`、`RimWidth` 高於原型的 0.3、0.2；`RimLightSide` 0 令背光面亦有 rim）及大氣的 `Intensity` 提供。

### MI_Planet_Mercury、MI_Planet_Venus、MI_Planet_Mars

- Parent：`MI_Planet_MochiMoon`。沒有列出的參數沿用它：修改 `MI_Planet_MochiMoon` 會同時改變這三個星球。
- 數值是初始值，供之後在 MI 調整。原型沒有對應的 preset。

| MI | Visual | BP | Override |
|---|---|---|---|
| `MI_Planet_Mercury` | `visual-3` | `BP_Planet_Mercury` | `LowColor` #8f8a9c、`MidColor` #c4bfd0、`HighColor` #f0ecf5、`CraterScale` 4、`CraterDensity` 0.9 |
| `MI_Planet_Venus` | `visual-4` | `BP_Planet_Venus` | `LowColor` #d9a05a、`MidColor` #f2cf8a、`HighColor` #fff0c8、`Clouds` 開、`CloudCover` 0.6、`CloudSoftness` 0.3、`CloudColor` #ffe2a0、`CloudSpeedDegPerSec` 2、`Craters` 關 |
| `MI_Planet_Mars` | `visual-5` | `BP_Planet_Mars` | `LowColor` #b8553a、`MidColor` #e08a5c、`HighColor` #ffc9a8、`PolarCapAmount` 0.1、`CraterDensity` 0.4 |

- Venus 的 static switch 組合（`Clouds` 開、`Craters` 關）與 `M_Planet_Terrain` 的預設相同，所以與 Kawaii Terra 共用同一個 shader permutation（988 instructions），沒有新增 permutation。
- Mercury 及 Mars 與 `MI_Planet_MochiMoon` 共用 permutation（708 instructions）。
- Mercury 沒有大氣：`DA_PlanetVisuals` 的 `Atmosphere.Material` 留空。

### M_Planet_GasGiant

- 用途：氣體巨星（Jupiter、Saturn）的表面。由 `M_Planet_Terrain` 複製後移除海、雲及隕石坑，高度來源改為色帶。
- 設定、輸出及 Custom Primitive Data 與 `M_Planet_Terrain` 相同。沒有 static switch：只有一個 shader permutation。
- 資料流：

```
MF_PlanetCoords ─ UnitPosition, PoleAxis ─→ MF_PlanetGasSurface(Time, 01 Noise、02 Bands、06 Storm 的參數) ─→ Height, StormTint, Noise
Height ─→ MF_PlanetHeightRamp(SeaLevel = 0) ─→ Color, Roughness, ReliefHeight
   └→ MF_PlanetPolarCap(Terrain = Noise) ─→ Color ─→ lerp(·, StormColor, StormTint)
      ─→ × (1 − MF_PlanetRingShadow × RingShadow) ─→ Base Color
ReliefHeight ─→ MF_HeightToNormal、MF_HeightAO；Base Color ─→ MF_NPR_Stylized ─→ Emissive Color
```

- 參數（括號內是預設值，亦是 `MI_Planet_GasGiant` 的數值）：

| Group | 參數 |
|---|---|
| 01 Noise | `Seed` (0)、`NoiseScale` (1.5)、`Warp` (1)、`Detail` (3)、`CloseDetail` (4)、`FlowSpeed` (0.02) |
| 02 Bands | `BandFrequency` (6)、`BandTurbulence` (0.6)、`BandVariation` (0.5)、`BandSoftness` (0.3)、`BandStretch` (3)、`BandStreaks` (0.25)、`BandPolarTurbulence` (1)、`Terrace` (0)、`TerraceCutLow` (0.42)、`TerraceCutHigh` (0.6)、`Bump` (0.3)、`HeightAO` (0.3) |
| 03 Colors | `LowColor` (#b8704a)、`MidColor` (#e8c9a0)、`HighColor` (#fff3e0) |
| 04 Surface | `Roughness` (0.45) |
| 05 Polar Cap | `PolarCapAmount` (0，關閉)、`PolarCapColor`、`PolarCapRoughness`、`PolarCapEdgeNoise`：用來為兩極染色 |
| 06 Storm | `StormAmount` (0，關閉)、`StormLatitudeDeg` (-22)、`StormLongitudeDeg` (0)、`StormSizeEast` (0.25)、`StormSizeNorth` (0.12)、`StormColor` (#d9564a)、`StormTwist` (7)、`StormInfluence` (2)、`StormEdgeSoftness` (0.3)、`StormRimDarkness` (0.5)、`StormSpinDegPerSec` (10) |
| 07 Stylize | `ShadeColor` (#7a6fb8)、`ShadeStrength` (0.4)、`RimColor` (#ffe6f0)、`RimIntensity` (0.6)、`RimWidth` (0.3)、`RimSoftness` (0.1)、`RimLightSide` (0) |

| 08 Ring | `RingShadow` (0.7)：光環陰影的深度。光環的半徑不在 MI：由 `APlanet` 寫入 Custom Primitive Data slot 12（內）、13（外），沒有光環時是 0 |

- `FlowSpeed` 0.02：色帶的擾動緩慢變化。原型的差速自轉（赤道快、兩極慢）沒有移植：旋轉角度隨時間無限增加，圖案會被持續拉長成細線。
- `Terrace` 1 時 `MF_PlanetHeightRamp` 把顏色切成三個平面色階（原型 `Pastel Ring Giant` 的做法）。
- 成本：風暴範圍外 4 次 simplex，範圍內 8 次（見 `MF_PlanetGasSurface`）。貼近時每次 noise 最多再加 `CloseDetail` 次。Pixel shader instructions：1127（加入 `CloseDetail` 之前是 1109）；這個數字把分支的兩邊都計算在內，不是每個 pixel 實際執行的數目。GPU 時間未量度。
- `StormSpinDegPerSec` 10：約 11.5 秒完成一個週期（2 radians）。
- 原型的 fuzz、clear coat、anisotropy 沒有移植（需要 Default Lit 以外的 shading model）。

### MI_Planet_GasGiant

- Parent：`M_Planet_GasGiant`。沒有 override。用途：各氣體巨星的共用 parent。

### MI_Planet_Jupiter

- Parent：`MI_Planet_GasGiant`。`DA_PlanetVisuals` 的 `visual-6`；`BP_Planet_Jupiter` 選用它。
- Override：`BandFrequency` 7、`BandSoftness` 0.2、`StormAmount` 1、`StormLatitudeDeg` -22（與預設值相同）。
- 數值是初始值，供之後在 MI 調整。

### MI_Planet_Saturn

- Parent：`MI_Planet_GasGiant`。`DA_PlanetVisuals` 的 `visual-7`；`BP_Planet_Saturn` 選用它。
- Override：`BandFrequency` 9、`BandTurbulence` 0.3、`BandSoftness` 0.5、`BandStreaks` 0.15、`LowColor` #c9a86a、`MidColor` #ecd9a8、`HighColor` #fff6dc。沒有風暴。
- 數值是初始值，供之後在 MI 調整。

### MI_Planet_Uranus

- Parent：`MI_Planet_GasGiant`。`DA_PlanetVisuals` 的 `visual-8`；`BP_Planet_Uranus` 選用它。
- 外觀：平滑、低對比。色帶少而且邊緣完全混合，三個顏色接近，所以看到的是霧狀的漸層；兩極以 `PolarCap` 加一層淺色的霧。沒有風暴。
- Override：

| Group | Override |
|---|---|
| 01 Noise | `FlowSpeed` 0.005 |
| 02 Bands | `BandFrequency` 3、`BandTurbulence` 0.1、`BandVariation` 0.3、`BandSoftness` 0.5、`BandStreaks` 0.03 |
| 03 Colors | `LowColor` #8fd6d9、`MidColor` #a9e4e2、`HighColor` #c8f1ec |
| 05 Polar Cap | `PolarCapAmount` 0.3、`PolarCapColor` #dff7f2、`PolarCapEdgeNoise` 0.05 |
| 07 Stylize | `ShadeColor` #5f7fb8、`RimColor` #e6fffb |
| 08 Ring | `RingShadow` 0.1 |

### MI_Planet_Neptune

- Parent：`MI_Planet_GasGiant`。`DA_PlanetVisuals` 的 `visual-9`；`BP_Planet_Neptune` 選用它。
- 外觀：對比較高的條紋，擾動及流動比其他氣體巨星強。風暴用深色的 `StormColor`，成為大黑斑。
- Override：

| Group | Override |
|---|---|
| 01 Noise | `FlowSpeed` 0.06 |
| 02 Bands | `BandFrequency` 8、`BandTurbulence` 1.0、`BandSoftness` 0.2、`BandStreaks` 0.4 |
| 03 Colors | `LowColor` #1f3fae、`MidColor` #3f74e0、`HighColor` #9fd0ff |
| 06 Storm | `StormAmount` 1、`StormLatitudeDeg` -20、`StormSizeEast` 0.22、`StormSizeNorth` 0.14、`StormColor` #0d1b5e、`StormTwist` 8、`StormSpinDegPerSec` 20 |
| 07 Stylize | `ShadeColor` #3a2f9a、`RimColor` #bfe0ff |
| 08 Ring | `RingShadow` 0 |

- 兩個 MI 的數值是初始值，供之後在 MI 調整。

### MI_PlanetAtmosphere_Jupiter、MI_PlanetAtmosphere_Saturn、MI_PlanetAtmosphere_Uranus、MI_PlanetAtmosphere_Neptune

- Parent：`M_PlanetAtmosphere`。
- Jupiter：`Color` #ffd9b0、`Intensity` 0.8。
- Saturn：`Color` #f2e2bc、`Intensity` 0.8。
- Uranus：`Color` #a8ece8、`Intensity` 1.0、`Thickness` 0.13、`Density` 0.1、`SunsetColor` #d0f0ff、`Sunset` 0.3。`Thickness` 0.13 需要 `ShellExtent` 1.39，現在是 1.4。
- Neptune：`Color` #4f8cff、`Intensity` 1.0、`SunsetColor` #9a8cff。

### M_PlanetRing

- 用途：星球的光環。`APlanet::ApplyRing` 在 `DA_PlanetVisuals` 的 `Visuals[n].Ring.Material` 有設定時建立它；與 `Glow` 及 `Atmosphere` 互相獨立。
- 設定：Surface、Unlit、Translucent、`Disable Depth Test` 開啟，不是 Two Sided。
- `.ush`：`PlanetRingVolume`（`PlanetRing.ush`）。沒有獨立的 MF；光源來自 `MF_SunDir`。
- Mesh：引擎的 `/Engine/BasicShapes/Cylinder`，壓扁成薄圓柱。它只是 ray march 的範圍；material 按半徑把它裁成環形，所以不需要環形的 mesh。圓柱中央（星球所在的位置）是透明的，但仍然執行 shader。
- Component 的設定（由 C++ 設定）：
  - 大小：圓柱的半徑 = 星球半徑 × `Ring.OuterRadius`；高度 = 星球半徑 × `Ring.Thickness`。
  - 方向：圓柱的軸對準 `SpinAxis`，所以光環在赤道平面上。光環不跟隨自轉。
  - `SetReverseCulling(true)`：只畫背面。鏡頭在光環內部時，正面在鏡頭之後，背面仍然在畫面上。
  - `TranslucentSortPriority` 1：光環與大氣外殼的中心相同，engine 不能按距離排序；光環在大氣之後繪製，蓋過大氣的光。
  - 沒有 collision，不投射陰影。
- `DA_PlanetVisuals` 的欄位：

| 欄位 | 預設值 | 說明 |
|---|---|---|
| `Ring.Material` | 空 | 留空 = 沒有光環 |
| `Ring.InnerRadius` | 1.35 | 內半徑 ÷ 星球半徑 |
| `Ring.OuterRadius` | 2.15 | 外半徑 ÷ 星球半徑。不大於 `InnerRadius` 時不建立光環 |
| `Ring.Thickness` | 0.06 | 厚度（下表面至上表面）÷ 星球半徑 |

- Custom Primitive Data（由 `APlanet::ApplyScaleAndCollision` 及 `ApplySunLight` 寫入光環）：

| Slot | 內容 |
|---|---|
| 0 | 星球半徑（world units）。小於 1 時（Material Editor 的 preview）改用預設的光環：1.35 至 2.15，厚度 0.3 |
| 4–6、8–10 | 太陽方向及照度，見 `MF_SunDir` |
| 12、13 | 光環的內、外半徑（星球半徑）。同樣的數值亦寫入星球表面的 slot 12、13，供 `MF_PlanetRingShadow` 使用 |
| 14 | 光環的厚度（星球半徑） |

- 參數（括號內是預設值，亦是 `MI_PlanetRing_Saturn` 的數值）：

| Group | 參數 | 說明 |
|---|---|---|
| 01 Look | `InnerColor` (#f2e2bc)、`OuterColor` (#cdb48a) | 由內至外的顏色 |
| | `Opacity` (0.8) | 最密的位置的不透明度 |
| | `Seed` (0) | 移動疏密條紋的位置 |
| | `GapPosition` (0.62)、`GapWidth` (0.025) | 一條環縫的位置及半闊度，以光環闊度的比例計算 |
| | `PlanetShadow` (0.7) | 星球的陰影減去的光量 |
| 02 Ringlets | `RingletCount` (0) | 細環的數目。0 = 一個連續的光環（上面的疏密條紋）；1 或以上 = 多條細環，之間是空的 |
| | `RingletWidth` (0.25) | 細環的闊度佔一格（光環闊度 ÷ `RingletCount`）的比例 |
| | `RingletVariation` (0.6) | 每條細環的位置、闊度及亮度按 `Seed` 隨機變化的幅度。0 = 等距而且相同 |
| 03 Arcs | `ArcCount` (0) | 最外的細環上環弧的數目。0 = 該細環是完整的 |
| | `ArcLengthDeg` (8)、`ArcGapDeg` (4) | 每段環弧的長度，以及兩段之間的間隔（繞星球的角度）。各段相鄰排列，集中在圓周的一邊 |
| | `ArcFaintness` (0.3) | 最外的細環在環弧之外的不透明度，以環弧的比例計算 |
| | `ArcSpeedDegPerSec` (0) | 環弧繞星球移動的速度 |

- 行為（細環及環弧，`PlanetRingletOpacity`）：
  - 光環的闊度分成 `RingletCount` 格，每格一條細環。位置、闊度、亮度來自每格一次的整數 hash（`PlanetHashCell`）。
  - 細環模式沒有疏密條紋，亦沒有內外邊緣的淡出；`GapWidth` 應設為 0。
  - 取樣的過濾：每個取樣代表半徑方向的一段距離（這一步沿視線跨過的半徑變化，與一個 pixel 的大小，取較大者）。細環比這段距離窄時，輸出的是覆蓋的比例，不是隨機的有或無；這段距離達到一格時，輸出是細環的平均覆蓋率。所以遠距離及低視角時細環淡化成均勻的環，不會閃爍。
  - 環弧只影響最外的一條細環，而且該細環的亮度不受 `RingletVariation` 影響。角度以 `atan2` 在兩個垂直於光環軸的方向上量度；起點是任意但固定的方向。環弧兩端的過渡闊 1.5°（`PlanetRingArcEdgeDeg`）。
  - 環弧沒有按角度過濾：短於一個 pixel 的環弧會閃爍。

- 行為：
  - Ray march（`PlanetRingVolume`）：
    - `PlanetRingRaySpan` 計算視線在薄板（兩個表面之間）及外半徑之內的一段。
    - 這一段分為 16 步；每一步以 `PlanetRingMaterial` 取得該位置的顏色及密度，由近至遠累加。
    - `Opacity` 是垂直穿過整個厚度時的不透明度；每一步按它的長度佔厚度的比例取一份。所以由正上方看與沒有厚度時相同，視角愈低，穿過的路程愈長，光環愈不透明。
    - 每個 pixel 以 `InterleavedGradientNoise` 把取樣位置錯開，再由 TAA 平均；沒有它，側面的長路程會顯示取樣的條紋。
  - 遮擋：material 不做 depth test。取樣在 `SceneDepth`（不透明物件的深度）的距離停止，所以星球、飛船及其他不透明物件正確地遮擋光環。
  - 光環闊度方向的位置 `Across`（內緣 0，外緣 1）決定顏色、疏密（兩個 `sin` 相加）及環縫。
  - 光照：`albedo × 照度 ÷ π × (0.6 + 0.4 × |N·L|)`。兩面都受光，對比度低。
  - 星球的陰影：由取樣位置向太陽畫一條 ray，量度它與星球中心的最近距離；小於星球半徑就是在陰影內。
- 限制：
  - 光環內部沒有自身的陰影。
  - 其他 translucent 物件（特效）與光環之間沒有深度排序。
  - 光環投在星球上的陰影（`MF_PlanetRingShadow`）不考慮厚度。
  - 不受其他星球的陰影影響。
- 成本：380 個 pixel shader instructions（迴圈只計算一次；實際是 16 次 `PlanetRingMaterial`）；沒有 noise texture。細環及環弧是 dynamic parameter，不是 static switch：只有一個 shader permutation，`RingletCount` 0 時以分支跳過。
- 原型對應：`RING_FRAGMENT`。`GapPosition`、`GapWidth`、`PlanetShadow` 在原型是固定值；原型另外加的固定環境光沒有移植。厚度及 ray march 是原型沒有的。

### MI_PlanetRing_Saturn

- Parent：`M_PlanetRing`。沒有 override。`DA_PlanetVisuals` 的 `visual-7`：`InnerRadius` 1.35、`OuterRadius` 2.15、`Thickness` 0.06。

### MI_PlanetRing_Uranus

- Parent：`M_PlanetRing`。`DA_PlanetVisuals` 的 `visual-8`：`InnerRadius` 1.6、`OuterRadius` 2.0、`Thickness` 0.01。
- Override：`InnerColor` #9fb4b8、`OuterColor` #c8dcde、`Opacity` 0.6、`GapWidth` 0、`RingletCount` 13、`RingletWidth` 0.25、`RingletVariation` 0.6。

### MI_PlanetRing_Neptune

- Parent：`M_PlanetRing`。`DA_PlanetVisuals` 的 `visual-9`：`InnerRadius` 1.7、`OuterRadius` 2.5、`Thickness` 0.01。
- Override：`InnerColor` #5a6f9a、`OuterColor` #8fa8d0、`Opacity` 0.25、`GapWidth` 0、`RingletCount` 5、`RingletWidth` 0.2、`RingletVariation` 0.6、`ArcCount` 4、`ArcLengthDeg` 8、`ArcGapDeg` 4、`ArcFaintness` 0.3、`ArcSpeedDegPerSec` 2。
- 光環暗淡是刻意的；環弧在正常曝光下只比其餘部分稍亮。要令環弧明顯，降低 `ArcFaintness`。

### M_PlanetAtmosphere

- 用途：畫在星球之外的大氣外殼。外殼由 `APlanet::ApplyAtmosphere` 建立：`DA_PlanetVisuals` 的 `Visuals[n].Atmosphere.Material` 有設定時才出現，大小是星球的 `ShellExtent` 倍。它與舊的 `Glow` 外殼互相獨立。
- 設定：Surface、Unlit、Additive、`Disable Depth Test` 開啟。
- `.ush`：`PlanetAtmosphereScattering`（`PlanetAtmosphere.ush`）。沒有獨立的 MF；光源來自 `MF_SunDir`。
- 外殼的 component 設定（由 C++ 設定，不在 material 內）：
  - Reverse culling：只畫外殼的背面，所以鏡頭進入外殼之後大氣仍然可見。
  - 因為背面在星球之後，material 不做 depth test，遮擋由 shader 自己處理（見「行為」）。
- Custom Primitive Data（由 `APlanet::ApplyScaleAndCollision` 寫入外殼）：

| Slot | 內容 |
|---|---|
| 0 | 星球半徑（world units）。讀到小於 1 時（例如 Material Editor 的 preview）改用 `ObjectRadius × 0.714`，即假設外殼是星球的 1.4 倍 |
| 4–6、8–10 | 太陽方向及照度，見 `MF_SunDir` |

- 參數（括號內是 Kawaii Terra 的數值，亦是 material 的預設值）：

| Group | 參數 | 說明 |
|---|---|---|
| 01 Look | `Color` (#7fd8ff) | 日間一側的散射顏色 |
| | `Intensity` (1.2) | 光學厚度飽和時的亮度，以 3 lux 的光源為基準 |
| | `Thickness` (0.12) | 大氣在表面之上的可見厚度（星球半徑）。`ShellExtent` 要大於 `1 + 3 × Thickness` |
| | `Density` (0.06) | 霧氣飽和的速度：數值大 = 正面看的霧較亮 |
| | `ScaleHeightRatio` (0.35) | 密度下降的高度 ÷ `Thickness`：數值小 = 大氣較貼近表面 |
| 02 Sunset | `SunsetColor` (#ff8a5a) | 晨昏線及逆光光環的顏色 |
| | `Sunset` (1) | 0 = 關閉晨昏色帶及光環 |
| | `TwilightWidth` (0.2) | 晨昏色帶的寬度 |
| | `ForwardScatterPower` (6) | 逆光光環的集中程度 |
| | `ForwardScatterStrength` (0.5) | 逆光光環的強度 |

- 行為：
  - 所有長度以星球半徑為單位，位置以球心為原點（`ObjectPosition`）。Ray 由鏡頭出發，方向是 `-CameraVector`。
  - Ray 的範圍：進入外殼的位置，至以下三者最近的一個：離開外殼、碰到星球本體（單位球的解析式，邊緣沒有鋸齒）、scene depth（飛船等不透明物件）。
  - 沿 ray 最多 24 步。步長是 `max(高度 × 0.5, 0.8 × scale height)`，越接近表面越短。起點以 pixel 位置的 noise 偏移，把分層變成細微雜訊。
  - 每一步：密度 `exp(-高度 ÷ scale height)`；受光程度 `smoothstep(-0.25, 0.15, N·L)`；在晨昏線附近由 `Color` 過渡到 `SunsetColor`。
  - 逆光：`SunsetColor × 光學厚度 × pow(saturate(ray·L), ForwardScatterPower)`。
  - 亮度 = `(1 - exp(-光學厚度 × Density)) × Intensity × 光源亮度 ÷ 3`。
- 限制：
  - 只支援球體，星球必須以 pivot 為中心。
  - 不受其他星球的陰影影響。
  - 半透明物件與大氣之間沒有排序處理。
- 成本：248 個 pixel shader instructions（迴圈以一次計算）；只有掠過星球邊緣的 ray 會用盡 24 步。
- 原型對應：`ATMOSPHERE_FRAGMENT`。原型以 SDF 及最多 64 步支援任何形狀，這裏只支援球體，改用解析式相交。`TwilightWidth`、`ScaleHeightRatio`、`Density`、`ForwardScatter*` 在原型是固定值。

### MI_PlanetAtmosphere_KawaiiTerra

- Parent：`M_PlanetAtmosphere`。現在沒有 override。

### MI_PlanetAtmosphere_MochiMoon

- Parent：`M_PlanetAtmosphere`。Override：`Color` #ffd6f0、`Intensity` 0.6、`Sunset` 0.5。

### MI_PlanetAtmosphere_Venus、MI_PlanetAtmosphere_Mars

- Parent：`M_PlanetAtmosphere`。
- Venus：`Color` #ffd98a、`Intensity` 1.4。
- Mars：`Color` #ffb8a8、`Intensity` 0.8。
- 要提高 `Thickness` 時，先檢查 `DA_PlanetVisuals` 的 `ShellExtent`（1.4）：`Thickness` 0.12 需要 1.36，0.14 以上會在外殼的邊緣被切斷。

## 5. 光源

- 光源是恆星：每個 `AStar` 有一個 Point Light（`LightSource`，Movable）。數值在星系 DataAsset 的 `Stars[n].Light`：

  | 欄位 | 說明 |
  |---|---|
  | `Color` | 光的顏色 |
  | `Intensity` | 在恆星位置、面向恆星的表面的亮度。3 相當於 3 lux 的 directional light |
  | `AttenuationRadius` | 超出這個距離（cm）完全不受光。最遠的軌道應在半徑的 55% 以內（該處仍有約 70% 以上的亮度） |
  | `bCastShadows` | Point Light 的陰影要畫六個方向；關閉可節省成本 |

- 光度不使用平方反比：亮度是 `Intensity × (1 − (距離 ÷ AttenuationRadius)²)`（`Star.cpp` 的 `FalloffExponent` = 1）。原因：固定曝光之下，平方反比令內圈與外圈的星球相差數十倍。
- 相鄰星系的半徑互相重疊 20,000–50,000 cm，令星系之間的航線有光；三個半徑沒有共同的重疊區。兩個光源在重疊區相加後仍然低於星系內的亮度。

  | 星系 | `Intensity` | `AttenuationRadius` (cm) | 最外軌道的亮度 |
  |---|---|---|---|
  | Home | 3.0 | 170,000 | 86% |
  | Dense（2 顆） | 各 1.5 | 各 115,000 | 92% |
  | Sparse | 3.5 | 230,000 | 77% |

  - 航線上最暗的位置（計算值）：Home–Dense 0.76、Home–Sparse 1.33、Dense–Sparse 0.86。
  - 修改半徑或星系位置後要重新計算：重疊的寬度是兩個半徑的總和減去星系之間的距離。
- 恆星自己的 mesh 不投射陰影，否則會擋住在中心的光源。
- Default Lit 的部分（表面的 diffuse 及 specular、飛船、貨物）由引擎以 Point Light 計算。
- 雲影、stylize 及大氣需要太陽方向及照度，由 `MF_SunDir` 提供（見第 3 節）。`APlanet` 在 construction 及每次沿軌道移動後寫入 Custom Primitive Data。沒有 Material Parameter Collection。
- Level 的 `DirectionalLight_0` 保留為 0.2 lux 的補光；在所有恆星的半徑之外只有它及 Sky Light。
- Stylize 及大氣的強度以照度 3 為基準（`PlanetSurface.ush` 的 `PlanetStylizeReferenceIlluminance`、`PlanetAtmosphere.ush` 的 `PlanetAtmosphereReferenceIlluminance`）。兩個數值要保持相同。
