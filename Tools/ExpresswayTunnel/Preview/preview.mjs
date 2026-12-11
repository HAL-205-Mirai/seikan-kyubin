// Look preview for the expressway tunnel wall. The fragment shader is the draft of Shaders/ExpresswayTunnel.ush:
// it uses the Unreal material's parameter names and only functions that HLSL has too.

import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import GUI from 'three/addons/libs/lil-gui.module.min.js';

const TUBE_RADIUS_M = 30;
const TUBE_LENGTH_M = 2000;
const SHIP_VERTICAL_FOV_DEG = 59;

const look = {
  ColorA: '#1a8cff',
  ColorB: '#ff668c',
  Opacity: 0.3,
  Glow: 1.2,
  StreakDensity: 0.3,
  SparkleDensity: 1.0,
};

// Fixed thick lines, rings and a textured haze, at the strengths the user chose on 2026-12-10.
// The engine uses HazeStrengthInside 0.25 (Shaders/ExpresswayTunnel.ush): over the project's scene and bloom 0.45 greys the gaps.
const THICK_LINES_RINGS_AND_HAZE = {
  ThickLineStrength: 0.3,
  RingStrength: 0.5,
  HazeStrengthInside: 0.45,
  HazeStrengthOutside: 0.1,
};

const tuning = {
  SecondaryRatio: 3,
  StreakWidth: 0.07,
  StreakLengthM: 300,
  FlowSpeedMps: 30,
  CoreStrength: 1.5,
  RailStrength: 0.5,
  OutsideBoost: 2.5,
  EndFadeM: 80,
  GrazeFadeStart: 0.03,
  GrazeFadeEnd: 0.2,
  ThickLineCount: 4,
  ThickLineWidth: 0.003,
  ThickLineSpreadDeg: 30,
  RingSpacingM: 200,
  RingWidthM: 0.5,
  RingFadeM: 25,
  ...THICK_LINES_RINGS_AND_HAZE,
  // Variation amounts from the 2026-12-10 review, at the values the user accepted. 0 removes each one.
  NearCoreTint: 0.8,
  ColourAlongLength: 1,
  ThickLinePinch: 0.8,
  RingSpacingVariation: 0.4,
  RingSizeVariation: 1,
  BloomStrength: 0.7,
  FlySpeedMps: 372,
};

// A capture can pin any number from the address, for example ?view=near&RailStrength=0.
const pageParameters = new URLSearchParams(location.search);
for (const values of [look, tuning]) {
  for (const name of Object.keys(values)) {
    if (typeof values[name] === 'number' && pageParameters.has(name)) {
      values[name] = Number(pageParameters.get(name));
    }
  }
}

const vertexShader = /* glsl */ `
  varying vec3 WorldPositionCm;
  void main() {
    vec4 WorldPosition = modelMatrix * vec4(position, 1.0);
    WorldPositionCm = WorldPosition.xyz * 100.0;
    gl_Position = projectionMatrix * viewMatrix * WorldPosition;
  }
`;

const fragmentShader = /* glsl */ `
  uniform vec3 GateACm;
  uniform vec3 AxisDir;
  uniform vec3 SideDir;
  uniform vec3 ColorA;
  uniform vec3 ColorB;
  uniform float LengthM;
  uniform float Opacity;
  uniform float Glow;
  uniform float StreakDensity;
  uniform float SparkleDensity;

  uniform float TimeS;
  uniform float SecondaryRatio;
  uniform float StreakWidth;
  uniform float StreakLengthM;
  uniform float FlowSpeedMps;
  uniform float CoreStrength;
  uniform float RailStrength;
  uniform float OutsideBoost;
  uniform float EndFadeM;
  uniform float ThickLineStrength;
  uniform float ThickLineCount;
  uniform float ThickLineWidth;
  uniform float ThickLineSpreadDeg;
  uniform float RingStrength;
  uniform float RingSpacingM;
  uniform float RingWidthM;
  uniform float RingFadeM;
  uniform float HazeStrengthInside;
  uniform float HazeStrengthOutside;
  uniform float NearCoreTint;
  uniform float ColourAlongLength;
  uniform float ThickLinePinch;
  uniform float RingSpacingVariation;
  uniform float RingSizeVariation;
  uniform float GrazeFadeStart;
  uniform float GrazeFadeEnd;

  varying vec3 WorldPositionCm;

  float Hash(vec2 Seed) {
    return fract(sin(dot(Seed, vec2(127.1, 311.7))) * 43758.5453);
  }

  // Every line takes one of the two colours. ColourAlongLength shifts the share from gate A to gate B: at 1 about
  // 85 % of the lines are ColorA at gate A and 85 % are ColorB at gate B; the middle stays half and half.
  float ColourShift(float AlongM) {
    return (AlongM / LengthM - 0.5) * 0.7 * ColourAlongLength;
  }

  vec3 LineColour(float Pick, float AlongM) {
    return mix(ColorA, ColorB, smoothstep(0.3, 0.7, Pick + ColourShift(AlongM)));
  }

  // rgb: emissive of the layer; a: how much of the pixel the streak covers.
  // CoreTint: how far the white core takes the streak's own colour (0 = white).
  vec4 StreakLayer(float AngleTurns, float AnglePerPixelTurns, float AlongM, float CellCount, float LayerSeed,
                   float WidthScale, float CoreTint) {
    float AngleInCells = AngleTurns * CellCount;
    vec2 CellId = vec2(floor(AngleInCells), LayerSeed);

    float CentreInCell = 0.5 + (Hash(CellId + 0.11) - 0.5) * 0.5;
    float Brightness = mix(0.15, 1.0, pow(Hash(CellId + 0.23), 2.0));
    float Width = WidthScale * StreakWidth * mix(0.4, 1.6, Hash(CellId + 0.37));
    float PeriodM = StreakLengthM * mix(0.6, 2.2, Hash(CellId + 0.41));
    float SpeedMps = FlowSpeedMps * mix(0.5, 1.5, Hash(CellId + 0.53));
    float FilledPart = mix(0.7, 1.0, Hash(CellId + 0.71));

    // Half the streaks travel toward gate A and half toward gate B, so the tunnel reads the same flown either way.
    // The pattern moves toward lower TravelM, so the low-phase end leads: that end is the comet's head.
    float TravelM = AlongM * (step(0.5, Hash(CellId + 0.97)) * 2.0 - 1.0);
    float Periods = (TravelM + SpeedMps * TimeS) / PeriodM + Hash(CellId + 0.67);
    float PhaseInPeriod = fract(Periods);

    // Each period along one line is its own comet: some periods stay empty and the lengths differ. Identical comets
    // nose to tail would show, far down the tube, as an even row of bright heads on one line.
    vec2 CometId = CellId + vec2(floor(Periods) * 0.137, 0.5);
    Brightness *= step(0.3, Hash(CometId + 0.19)) * mix(0.5, 1.0, Hash(CometId + 0.29));
    FilledPart *= mix(0.45, 1.0, Hash(CometId + 0.31));
    float HeadToTail = min(PhaseInPeriod / FilledPart, 1.0);
    float TailFade = pow(1.0 - HeadToTail, 1.4);
    float HeadFlare = 1.0 + 2.0 * exp(-HeadToTail * 25.0);
    float Envelope = smoothstep(0.0, 0.02, HeadToTail) * TailFade * HeadFlare;
    Width *= mix(0.2, 1.0, TailFade);

    // A core or glow thinner than a pixel is drawn one pixel wide and dimmed by the same factor. Without this the
    // pixel centres miss the core along most of a streak and it breaks into a row of dots.
    float PixelWidth = AnglePerPixelTurns * CellCount;
    float CoreWidth = max(Width * 0.3, PixelWidth);
    float GlowWidth = max(Width * 2.5, PixelWidth);
    float Shown = Brightness * Envelope;

    float Across = abs(fract(AngleInCells) - CentreInCell);
    float GlowShape = 1.0 - smoothstep(0.0, GlowWidth, Across);
    GlowShape *= GlowShape * (Width * 2.5 / GlowWidth);
    float CoreShape = (1.0 - smoothstep(0.0, CoreWidth, Across)) * (Width * 0.3 / CoreWidth);

    // Most streaks take one of the two colours; few sit in between, which keeps them saturated.
    vec3 Colour = LineColour(Hash(CellId + 0.83), AlongM);
    vec3 CoreColour = mix(vec3(1.0), Colour, CoreTint);
    return vec4(Colour * (2.0 * GlowShape * Shown) + CoreColour * (CoreStrength * CoreShape * Shown), GlowShape * Shown);
  }

  // Faint unbroken lines along the whole tunnel. The comets are short and sparse, so these lines are what shows
  // the tube's surface, mostly from outside.
  vec4 RailLayer(float AngleTurns, float AnglePerPixelTurns, float AlongM, float CellCount) {
    float AngleInCells = AngleTurns * CellCount;
    vec2 CellId = vec2(floor(AngleInCells), 3.0);

    float CentreInCell = 0.5 + (Hash(CellId + 0.11) - 0.5) * 0.6;
    float Width = 0.04 * mix(0.5, 1.5, Hash(CellId + 0.37));
    float DrawnWidth = max(Width, AnglePerPixelTurns * CellCount);
    float Across = abs(fract(AngleInCells) - CentreInCell);
    float Line = (1.0 - smoothstep(0.0, DrawnWidth, Across)) * (Width / DrawnWidth);

    float WavesPerM = 0.01 * mix(0.5, 2.0, Hash(CellId + 0.41));
    float Swell = 0.6 + 0.4 * sin(AlongM * WavesPerM + Hash(CellId + 0.67) * 6.2831853);
    float Shown = RailStrength * mix(0.2, 1.0, Hash(CellId + 0.23)) * Swell * Line;

    vec3 Colour = LineColour(Hash(CellId + 0.83), AlongM);
    return vec4(Colour * Shown, Shown);
  }

  // Experiment: a few thick, bright lines that stay in place along the whole tunnel.
  // The lines sit only on the two sides of the tunnel (along SideDir and against it): each side's lines are spaced
  // evenly from -ThickLineSpreadDeg to +ThickLineSpreadDeg around it. The colour differs per line. With
  // ThickLinePinch each line also swells and thins slowly along the tunnel, out of step with the others, so no two
  // lines match at one place while the average width and the layout stay the same.
  vec4 ThickLineLayer(float AngleTurns, float AnglePerPixelTurns, float AlongM, float CoreTint) {
    const int MaxThickLines = 12;
    float LinesPerSide = ceil(ThickLineCount * 0.5);

    vec4 Lines = vec4(0.0);
    for (int Index = 0; Index < MaxThickLines; Index++) {
      float LineNumber = float(Index);
      if (LineNumber >= ThickLineCount) {
        break;
      }
      float SideTurns = mod(LineNumber, 2.0) * 0.5;
      float PlaceOnSide = LinesPerSide > 1.0 ? floor(LineNumber * 0.5) / (LinesPerSide - 1.0) * 2.0 - 1.0 : 0.0;
      float CentreTurns = SideTurns + PlaceOnSide * ThickLineSpreadDeg / 360.0;
      float Across = abs(fract(AngleTurns - CentreTurns + 0.5) - 0.5);

      // Two waves of unrelated length, so the swell does not repeat within sight. Stays within 0.5 to 1.5.
      vec2 LineId = vec2(LineNumber, 4.0);
      float Wave = 0.6 * sin(AlongM * 0.0105 * mix(0.7, 1.3, Hash(LineId + 0.41)) + Hash(LineId + 0.67) * 6.2831853)
                 + 0.4 * sin(AlongM * 0.0283 + Hash(LineId + 0.29) * 6.2831853);
      float Swell = 1.0 + 0.5 * ThickLinePinch * Wave;
      float Width = ThickLineWidth * Swell;
      float CoreWidth = max(Width, AnglePerPixelTurns);
      float GlowWidth = max(Width * 4.0, AnglePerPixelTurns);

      float CoreShape = (1.0 - smoothstep(0.0, CoreWidth, Across)) * (Width / CoreWidth);
      float GlowShape = 1.0 - smoothstep(0.0, GlowWidth, Across);
      GlowShape *= GlowShape * (Width * 4.0 / GlowWidth);

      vec3 Colour = LineColour(Hash(vec2(LineNumber, 4.83)), AlongM);
      vec3 CoreColour = mix(vec3(1.0), Colour, CoreTint);
      float Shown = ThickLineStrength * Swell;
      Lines += vec4((Colour * GlowShape + CoreColour * (2.0 * CoreShape)) * Shown, GlowShape * Shown);
    }
    return Lines;
  }

  // Experiment: rings of light around the tunnel at an even spacing. The ship flies through them. A ring has no
  // edge: a thin bright middle and a glow that fades out over RingFadeM to each side, so it melts into the tunnel.
  // RingSpacingVariation moves each ring off its even place by up to that share of half the spacing (0.4: gaps of
  // 0.6 to 1.4 spacings). RingSizeVariation makes three sizes: most rings as set, some thin and dim, a few wide and
  // bright. Every ring stays a whole, even circle.
  vec4 RingAt(float AlongM, float RingNumber) {
    vec2 RingId = vec2(RingNumber, 8.0);
    float PlaceM = (RingNumber + (Hash(RingId + 0.47) - 0.5) * RingSpacingVariation) * RingSpacingM;
    float AcrossM = abs(AlongM - PlaceM);

    float SizeDraw = Hash(RingId + 0.59);
    float Size = mix(1.0, SizeDraw < 0.6 ? 1.0 : (SizeDraw < 0.9 ? 0.5 : 1.6), RingSizeVariation);
    float WidthM = RingWidthM * Size;

    float PixelM = fwidth(AlongM);
    float CoreWidthM = max(WidthM, PixelM);
    float CoreShape = (1.0 - smoothstep(0.0, CoreWidthM, AcrossM)) * (WidthM / CoreWidthM);
    float GlowShape = 1.0 - smoothstep(0.0, max(RingFadeM * Size, PixelM), AcrossM);
    GlowShape *= GlowShape * GlowShape;

    float Shown = RingStrength * mix(0.5, 1.0, Hash(RingId + 0.23)) * mix(1.0, 0.4 + 0.6 * Size, RingSizeVariation);
    vec3 Colour = LineColour(Hash(RingId + 0.83), AlongM);
    return vec4((Colour * GlowShape + vec3(0.5 * CoreShape)) * Shown, GlowShape * Shown);
  }

  vec4 RingLayer(float AlongM) {
    float RingBefore = floor(AlongM / RingSpacingM);
    return RingAt(AlongM, RingBefore) + RingAt(AlongM, RingBefore + 1.0);
  }

  float SmoothCellNoise(float AngleTurns, float CellCount, float Seed) {
    float AngleInCells = AngleTurns * CellCount;
    float Cell = floor(AngleInCells);
    float Blend = smoothstep(0.0, 1.0, fract(AngleInCells));
    return mix(Hash(vec2(Cell, Seed)), Hash(vec2(mod(Cell + 1.0, CellCount), Seed)), Blend);
  }

  // Experiment: a haze with a grain of fine lines along the tunnel and patches of the two colours, brighter where the
  // wall is seen at a slant. A flat haze shows the cylinder mesh; this one is uneven everywhere.
  // rgb: colour; a: amount.
  vec4 Haze(float AngleTurns, float AnglePerPixelTurns, float AlongM, float FacingWall) {
    const float GrainCells = 400.0;
    float Grain = SmoothCellNoise(AngleTurns, GrainCells, 5.0);
    Grain = mix(0.5, Grain, clamp(1.0 - AnglePerPixelTurns * GrainCells, 0.0, 1.0));
    float AlongSwell = 0.7 + 0.3 * sin(AlongM * 0.015 + SmoothCellNoise(AngleTurns, 12.0, 6.0) * 6.2831853);
    float Slant = 1.0 - FacingWall;
    float Amount = (0.3 + 0.7 * Grain) * AlongSwell * (0.25 + 0.75 * Slant * Slant);
    vec3 Colour = mix(ColorA, ColorB, clamp(SmoothCellNoise(AngleTurns, 5.0, 7.0) + ColourShift(AlongM), 0.0, 1.0));
    return vec4(Colour, Amount);
  }

  float Sparkles(float AngleTurns, float AlongM) {
    vec2 Grid = vec2(AngleTurns * 90.0, AlongM * 0.5);
    vec2 GridId = floor(Grid);
    float Present = step(0.99, Hash(GridId));
    float Dot = 1.0 - smoothstep(0.0, 0.15, length(fract(Grid) - 0.5));
    float Twinkle = 0.5 + 0.5 * sin(TimeS * 6.0 + Hash(GridId + 0.5) * 6.2831853);
    return SparkleDensity * Present * Dot * Twinkle;
  }

  void main() {
    vec3 FromGateM = (WorldPositionCm - GateACm) * 0.01;
    float AlongM = dot(FromGateM, AxisDir);
    vec3 Radial = FromGateM - AxisDir * AlongM;
    vec3 UpDir = cross(AxisDir, SideDir);
    vec2 OnCircle = normalize(vec2(dot(Radial, SideDir), dot(Radial, UpDir)));
    float AngleTurns = atan(OnCircle.y, OnCircle.x) * 0.15915494 + 0.5;
    // From the circle point, not from the angle: the angle jumps at the seam and its derivative would draw a line.
    float AnglePerPixelTurns = length(fwidth(OnCircle)) * 0.15915494;

    // The wall far down the tube is seen at a grazing angle; fading it there leaves the vanishing point dark.
    vec3 ViewDir = normalize(cameraPosition * 100.0 - WorldPositionCm);
    float FacingWall = abs(dot(ViewDir, normalize(Radial)));

    // A camera further from the axis than the wall it looks at is outside: there the lines are thin and far away,
    // so they are not faded at the tube's edges and are drawn brighter.
    vec3 CameraFromGateM = (cameraPosition * 100.0 - GateACm) * 0.01;
    float CameraRadialM = length(CameraFromGateM - AxisDir * dot(CameraFromGateM, AxisDir));
    float SeenFromOutside = smoothstep(1.0, 1.5, CameraRadialM / length(Radial));
    float GrazeFade = mix(smoothstep(GrazeFadeStart, GrazeFadeEnd, FacingWall), 1.0, SeenFromOutside);

    // The mesh ends in a hard circle; fading the lines out before it leaves no edge of the mesh to see.
    float EndFade = smoothstep(0.0, EndFadeM, AlongM) * smoothstep(0.0, EndFadeM, LengthM - AlongM);
    float Shown = GrazeFade * EndFade * mix(1.0, OutsideBoost, SeenFromOutside);

    // Seen from inside, the wall beside the camera fills the frame's edges and its white cores add up to white
    // there. NearCoreTint gives those cores the line's colour; far down the tube the cores stay white.
    float CoreTint = NearCoreTint * smoothstep(0.1, 0.6, FacingWall) * (1.0 - SeenFromOutside);

    float PrimaryCount = max(1.0, floor(120.0 * StreakDensity + 0.5));
    vec4 Streaks = StreakLayer(AngleTurns, AnglePerPixelTurns, AlongM, PrimaryCount, 1.0, 1.0, CoreTint)
                 + 0.7 * StreakLayer(AngleTurns, AnglePerPixelTurns, AlongM, PrimaryCount * SecondaryRatio, 2.0, 0.8,
                                     CoreTint)
                 + RailLayer(AngleTurns, AnglePerPixelTurns, AlongM, PrimaryCount * 2.0);
    float Sparkle = Sparkles(AngleTurns, AlongM);

    // The experiment's layers keep going into the distance: they are not faded at a grazing angle.
    vec4 ThickLines = EndFade * (ThickLineLayer(AngleTurns, AnglePerPixelTurns, AlongM, CoreTint) + RingLayer(AlongM));
    vec4 HazeLight = Haze(AngleTurns, AnglePerPixelTurns, AlongM, FacingWall);
    HazeLight.a *= EndFade * mix(HazeStrengthInside, HazeStrengthOutside, SeenFromOutside);

    vec3 Light = Glow * (Shown * (Streaks.rgb + vec3(Sparkle)) + ThickLines.rgb + HazeLight.rgb * HazeLight.a);
    float Alpha = clamp(Opacity * (Shown * (3.3 * Streaks.a + Sparkle) + 3.3 * ThickLines.a + HazeLight.a), 0.0, 1.0);

    // Same as Unreal's Translucent unlit: the frame gets Emissive * Opacity + Scene * (1 - Opacity). Dividing by the
    // opacity first puts Light on the frame as it is; without it a faint line is dimmed twice and disappears.
    gl_FragColor = vec4(Light / max(Alpha, 0.001), Alpha);
  }
`;

const canvas = document.getElementById('viewport');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true });
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.setClearColor(0x010310);

const scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(SHIP_VERTICAL_FOV_DEG, 1, 1, 400000);

const uniforms = {
  GateACm: { value: new THREE.Vector3(0, 0, 0) },
  AxisDir: { value: new THREE.Vector3(1, 0, 0) },
  SideDir: { value: new THREE.Vector3(0, 0, 1) },
  ColorA: { value: new THREE.Color() },
  ColorB: { value: new THREE.Color() },
  LengthM: { value: TUBE_LENGTH_M },
  TimeS: { value: 0 },
};
for (const name of ['Opacity', 'Glow', 'StreakDensity', 'SparkleDensity']) {
  uniforms[name] = { value: look[name] };
}
for (const name of Object.keys(tuning).filter((key) => key !== 'BloomStrength' && key !== 'FlySpeedMps')) {
  uniforms[name] = { value: tuning[name] };
}

const tubeGeometry = new THREE.CylinderGeometry(TUBE_RADIUS_M, TUBE_RADIUS_M, TUBE_LENGTH_M, 128, 1, true);
tubeGeometry.rotateZ(-Math.PI / 2);
tubeGeometry.translate(TUBE_LENGTH_M / 2, 0, 0);
const tube = new THREE.Mesh(tubeGeometry, new THREE.ShaderMaterial({
  uniforms,
  vertexShader,
  fragmentShader,
  transparent: true,
  depthWrite: false,
  side: THREE.DoubleSide,
}));
scene.add(tube);

function makeStarfield() {
  const STAR_COUNT = 4000;
  const STAR_DISTANCE_M = 100000;
  const positions = new Float32Array(STAR_COUNT * 3);
  for (let index = 0; index < STAR_COUNT; index += 1) {
    const direction = new THREE.Vector3().randomDirection().multiplyScalar(STAR_DISTANCE_M);
    direction.toArray(positions, index * 3);
  }
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
  const material = new THREE.PointsMaterial({ color: 0xbfd0ff, size: 1.6, sizeAttenuation: false });
  return new THREE.Points(geometry, material);
}
scene.add(makeStarfield());

const composer = new EffectComposer(renderer);
composer.addPass(new RenderPass(scene, camera));
const bloom = new UnrealBloomPass(new THREE.Vector2(1, 1), tuning.BloomStrength, 0.5, 0.85);
composer.addPass(bloom);
composer.addPass(new OutputPass());

const controls = new OrbitControls(camera, canvas);

const OUTSIDE_VIEWS = {
  far: { position: [1000, 350, 1500], target: [1000, 0, 0] },
  near: { position: [-160, 45, 130], target: [250, 0, 0] },
};
let view = pageParameters.get('view') ?? 'inside';

function showView(name) {
  view = name;
  controls.enabled = name !== 'inside';
  if (name !== 'inside') {
    camera.position.fromArray(OUTSIDE_VIEWS[name].position);
    controls.target.fromArray(OUTSIDE_VIEWS[name].target);
    controls.update();
  }
}
for (const button of document.querySelectorAll('#views button')) {
  button.addEventListener('click', () => showView(button.dataset.view));
}

function applyLook() {
  uniforms.ColorA.value.set(look.ColorA);
  uniforms.ColorB.value.set(look.ColorB);
  for (const name of ['Opacity', 'Glow', 'StreakDensity', 'SparkleDensity']) {
    uniforms[name].value = look[name];
  }
  for (const name of Object.keys(tuning)) {
    if (uniforms[name]) {
      uniforms[name].value = tuning[name];
    }
  }
  bloom.strength = tuning.BloomStrength;
}

const gui = new GUI({ title: 'Expressway tunnel' });
const lookFolder = gui.addFolder('Look (actor values)');
lookFolder.addColor(look, 'ColorA');
lookFolder.addColor(look, 'ColorB');
lookFolder.add(look, 'Opacity', 0, 1, 0.01);
lookFolder.add(look, 'Glow', 0, 6, 0.05);
lookFolder.add(look, 'StreakDensity', 0.05, 1, 0.01);
lookFolder.add(look, 'SparkleDensity', 0, 3, 0.05);
const tuningFolder = gui.addFolder('Shader constants');
tuningFolder.add(tuning, 'SecondaryRatio', 1, 6, 1);
tuningFolder.add(tuning, 'StreakWidth', 0.01, 0.12, 0.005);
tuningFolder.add(tuning, 'StreakLengthM', 50, 2000, 10);
tuningFolder.add(tuning, 'FlowSpeedMps', 0, 1500, 10);
tuningFolder.add(tuning, 'CoreStrength', 0, 12, 0.1);
tuningFolder.add(tuning, 'RailStrength', 0, 2, 0.05);
tuningFolder.add(tuning, 'OutsideBoost', 1, 6, 0.1);
tuningFolder.add(tuning, 'EndFadeM', 0, 300, 5);
tuningFolder.add(tuning, 'GrazeFadeStart', 0, 0.3, 0.005);
tuningFolder.add(tuning, 'GrazeFadeEnd', 0.01, 0.6, 0.005);
const experimentFolder = gui.addFolder('Experiment: thick lines, rings and haze');
experimentFolder.add(tuning, 'ThickLineStrength', 0, 4, 0.05);
experimentFolder.add(tuning, 'ThickLineCount', 1, 12, 1);
experimentFolder.add(tuning, 'ThickLineWidth', 0.0005, 0.01, 0.0005);
experimentFolder.add(tuning, 'ThickLineSpreadDeg', 0, 90, 1);
experimentFolder.add(tuning, 'RingStrength', 0, 4, 0.05);
experimentFolder.add(tuning, 'RingSpacingM', 30, 600, 10);
experimentFolder.add(tuning, 'RingWidthM', 0, 3, 0.05);
experimentFolder.add(tuning, 'RingFadeM', 1, 80, 1);
experimentFolder.add(tuning, 'HazeStrengthInside', 0, 1.5, 0.01);
experimentFolder.add(tuning, 'HazeStrengthOutside', 0, 1.5, 0.01);
const variationFolder = gui.addFolder('Variation (0 = none)');
variationFolder.add(tuning, 'NearCoreTint', 0, 1, 0.05);
variationFolder.add(tuning, 'ColourAlongLength', 0, 1, 0.05);
variationFolder.add(tuning, 'ThickLinePinch', 0, 1, 0.05);
variationFolder.add(tuning, 'RingSpacingVariation', 0, 0.4, 0.05);
variationFolder.add(tuning, 'RingSizeVariation', 0, 1, 0.05);
function setExperiment(values) {
  Object.assign(tuning, values);
  experimentFolder.controllers.forEach((controller) => controller.updateDisplay());
  applyLook();
}
experimentFolder.add({ On: () => setExperiment(THICK_LINES_RINGS_AND_HAZE) }, 'On');
const allOff = Object.fromEntries(Object.keys(THICK_LINES_RINGS_AND_HAZE).map((name) => [name, 0]));
experimentFolder.add({ Off: () => setExperiment(allOff) }, 'Off');
const demoFolder = gui.addFolder('Demo only');
demoFolder.add(tuning, 'BloomStrength', 0, 2, 0.05);
demoFolder.add(tuning, 'FlySpeedMps', 0, 800, 1);
gui.onChange(applyLook);

function resize() {
  const width = canvas.clientWidth;
  const height = canvas.clientHeight;
  renderer.setPixelRatio(window.devicePixelRatio);
  renderer.setSize(width, height, false);
  composer.setSize(width, height);
  camera.aspect = width / height;
  camera.updateProjectionMatrix();
}
window.addEventListener('resize', resize);

const clock = new THREE.Clock();
const FLY_MARGIN_M = 100;
let flownM = 0;

function frame() {
  const deltaS = clock.getDelta();
  uniforms.TimeS.value += deltaS;
  if (view === 'inside') {
    flownM = (flownM + tuning.FlySpeedMps * deltaS) % (TUBE_LENGTH_M - 2 * FLY_MARGIN_M);
    camera.position.set(FLY_MARGIN_M + flownM, 0, 0);
    camera.lookAt(camera.position.x + 1, 0, 0);
  }
  composer.render();
  requestAnimationFrame(frame);
}

applyLook();
resize();
showView(view);
frame();
