/**
 * Live preview of the neon star gate: the mesh comes straight from NeonStarGateMesh.mjs and each slot is drawn
 * with v0.5's M_NeonGate3D (Unlit, Additive, two-sided; the asset is removed, its look is ported here) plus every part of the Hong Kong neon look; the parts in use
 * are ported to M_NeonStarGateHK (Shaders/NeonStarGateHK.ush). Each part has an on/off toggle; off sends its neutral
 * value, so all parts off is the v0.5 gate. NeonGateLook.json is the Unreal state: "Hold: UE today" and the reset
 * show it.
 * The panel is grouped by part and edits the selected slots together; "Advanced" holds the raw per-slot values.
 * The tuning is kept in the browser's local storage. "Show JSON" / "Copy JSON" print the material overrides
 * against the parent, the star sizes, the toggles and the preview-only halo.
 */
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import GUI from 'three/addons/libs/lil-gui.module.min.js';
import {
  STAR, TUBES, buildMesh, meshOptionsFromLook, tipCornerLegCm, clearOpeningRadius, starDimensions, toGltfDirection, toGltfPosition, toGltfUv,
} from '../NeonStarGateMesh.mjs';

const STORAGE_KEY = 'neon-gate-preview/v5';

// Halo off: chosen so the first frame looks like gate A in PIE (1280x720); not a copy of the game's post process.
const HALO_OFF = { exposure: 0.35, strength: 0.35, radius: 0.2, threshold: 1 };
// Halo on: faint and wide, so the tubes stay crisp (stronger values fill the star with haze).
const HALO_START = { exposure: 0.35, strength: 0.3, radius: 0.8, threshold: 1, background: '#0b1730' };

// v0.5's M_NeonGate3D parameters: the base colour gradient that every part starts from.
const V05_PARENT_DEFAULTS = {
  NeonGain: 3.2, Intensity: 2, Opacity: 1, PulseAmount: 0.06, PulseHz: 0.45, UseActorColor: 0,
  Pink: [0.9, 0.025, 0.65], Gold: [1, 0.48, 0.045], Blue: [0.08, 0.35, 1], Color: [1, 1, 1],
};
// Every part's parameter at its neutral value: these change nothing on the v0.5 look.
const NEW_PARENT_DEFAULTS = {
  EdgeSaturation: 0, GasColorMix: 0, GasColorA: [1, 1, 1], GasColorB: [1, 1, 1], PlanarColorMix: 0,
  PathColorMix: 0, PathColorRepeat: 1, PathColorSoftness: 1, PathColorOffset: 0,
  ChaseAmount: 0, ChaseMode: 0, ChaseWidth: 0.22, ChaseLoopSeconds: 6, ChaseSteps: 0, ChaseFlash: 0,
  ProgramSweepBoost: 0, ProgramFlashBoost: 0,
  ProgramStepSeconds: 0.5, ProgramHoldSeconds: 3, ProgramBlinkCount: 2, ProgramBlinkSeconds: 0.6,
  ProgramGapSeconds: 3, ProgramLagSteps: 0, ProgramAttackSeconds: 0.15, ProgramAfterglowSeconds: 0.4,
  FlickerAmount: 0, FlickerWidth: 0.05, FlickerStyle: 0, FlickerBurstSeconds: 7,
  Unevenness: 0, UnevennessScale: 3, Breathing: 0, ScanAmount: 0, ScanSeconds: 4, GlitchAmount: 0,
  RibAmount: 0, RibCount: 4, RibWidthCm: 6, RibColorMix: 0, RibColorA: [1, 1, 1], RibColorB: [1, 1, 1],
};
const COLORS = ['Pink', 'Gold', 'Blue', 'Color', 'GasColorA', 'GasColorB', 'RibColorA', 'RibColorB'];
const SCALARS = ['NeonGain', 'Intensity', 'Opacity', 'PulseAmount', 'PulseHz', 'UseActorColor',
  ...Object.keys(NEW_PARENT_DEFAULTS).filter((name) => !COLORS.includes(name))];
const ADVANCED_RANGES = {
  NeonGain: [0, 10, 0.01], Intensity: [0, 10, 0.01], Opacity: [0, 1, 0.01], PulseAmount: [0, 1, 0.01],
  PulseHz: [0, 5, 0.01], UseActorColor: [0, 1, 0.01],
};

// Each part's neutral values: what the shader gets while the part is off. size and halo are not material parts.
const PARTS = {
  size: null, thickness: null, depth: null, handBend: null, tipRounding: null, edge: { EdgeSaturation: 0 }, gas: { GasColorMix: 0 }, path: { PathColorMix: 0 },
  chase: { ChaseAmount: 0, ChaseFlash: 0, ProgramSweepBoost: 0, ProgramFlashBoost: 0 }, flicker: { FlickerAmount: 0 }, oldTube: { Unevenness: 0, Breathing: 0 },
  cyber: { ScanAmount: 0, GlitchAmount: 0 }, ribs: { RibAmount: 0, RibColorMix: 0 }, halo: null,
};

// sRGB swatches; THREE.Color converts them to the linear values the material uses.
const PALETTE = { 'Neon red': '#FF3B1F', Pink: '#FF2FA8', Aqua: '#2FE6FF', Gold: '#FFB020', 'Cool white': '#E8F4FF' };
const linearOf = (paletteName) => { const c = new THREE.Color(PALETTE[paletteName]); return [c.r, c.g, c.b]; };

// Where each part starts when it is switched on; the mock's values where it had them.
const TUNING_START = {
  all: {
    EdgeSaturation: 0.6, GasColorMix: 1, PathColorMix: 1, ChaseAmount: 0.58, ChaseMode: 1,
    ProgramSweepBoost: 0.15, ProgramFlashBoost: 0.35, FlickerAmount: 0.32,
    FlickerStyle: 2, Unevenness: 0.04, Breathing: 0.015, ScanAmount: 0.25, GlitchAmount: 0.5,
  },
  FrameGlass: { GasColorA: linearOf('Cool white'), GasColorB: linearOf('Cool white'),
    RibAmount: 6, RibColorMix: 1, RibColorA: linearOf('Pink'), RibColorB: linearOf('Aqua') },
  Energy: { GasColorA: linearOf('Pink'), GasColorB: linearOf('Pink') },
  Accent: { GasColorA: linearOf('Aqua'), GasColorB: linearOf('Gold'), ProgramLagSteps: 1 },
};

const HK_NEON = {
  parts: ['edge', 'gas', 'chase', 'flicker', 'oldTube', 'halo'],
  all: { ChaseMode: 1, FlickerAmount: 0.35, FlickerStyle: 2, FlickerBurstSeconds: 15 },
  FrameGlass: { NeonGain: 0.2 }, Energy: { NeonGain: 1 }, Accent: { NeonGain: 1.6 },
};
const PRESETS = {
  'v0.5 (all parts off)': { parts: [] },
  'HK neon': HK_NEON,
  'HK neon + cyber': { ...HK_NEON, parts: [...HK_NEON.parts, 'cyber'] },
};

const vertexShader = /* glsl */ `
  attribute vec2 pathCS;
  attribute float flickerAt;
  attribute float tubeIndex;
  attribute vec2 centreLine;
  varying vec2 vCentreLine;
  varying vec2 vUv;
  varying vec2 vPathCS;
  varying float vFlickerAt;
  varying float vTubeIndex;
  varying vec3 vNormalView;
  varying vec3 vViewPosition;
  void main() {
    vUv = uv;
    vPathCS = pathCS;
    vFlickerAt = flickerAt;
    vTubeIndex = tubeIndex;
    vCentreLine = centreLine;
    vec4 viewPosition = modelViewMatrix * vec4(position, 1.0);
    vViewPosition = viewPosition.xyz;
    vNormalView = normalize(normalMatrix * normal);
    gl_Position = projectionMatrix * viewPosition;
  }
`;

// M_NeonGate3D's Custom node line for line, then the planned parts. Additive output is emissive * Opacity.
// Wrapping uses x - floor(x): HLSL's frac() of a negative number is not GLSL's fract(), so Unreal needs the same form.
// Unreal inputs for the varyings: UV1 (pathCS), UV2 (flickerAt, tubeIndex), UV3 (centreLine), PixelNormalWS and CameraVector.
const fragmentShader = /* glsl */ `
  uniform vec3 Pink, Gold, Blue, Color, GasColorA, GasColorB, RibColorA, RibColorB;
  uniform float NeonGain, Intensity, Opacity, PulseAmount, PulseHz, UseActorColor, Seconds;
  uniform float EdgeSaturation, GasColorMix, PlanarColorMix, PathColorMix, PathColorRepeat, PathColorSoftness, PathColorOffset;
  uniform float ChaseAmount, ChaseMode, ChaseWidth, ChaseLoopSeconds, ChaseSteps, ChaseFlash;
  uniform float ProgramStepSeconds, ProgramHoldSeconds, ProgramBlinkCount, ProgramBlinkSeconds, ProgramGapSeconds;
  uniform float ProgramLagSteps, ProgramAttackSeconds, ProgramAfterglowSeconds, ProgramSweepBoost, ProgramFlashBoost;
  uniform float FlickerAmount, FlickerWidth, FlickerStyle, FlickerBurstSeconds;
  uniform float Unevenness, UnevennessScale, Breathing, ScanAmount, ScanSeconds, GlitchAmount;
  uniform float RibAmount, RibCount, RibWidthCm, RibColorMix;
  varying vec2 vCentreLine;
  varying vec2 vUv;
  varying vec2 vPathCS;
  varying float vFlickerAt;
  varying float vTubeIndex;
  varying vec3 vNormalView;
  varying vec3 vViewPosition;

  const float TAU = 6.2831853;
  float wrap01(float x) { return x - floor(x); }
  float pathDistance(float a, float b) { return abs(wrap01(a - b + 0.5) - 0.5); }
  // Hash without sin(): fract(sin(x) * 43758) depends on the GPU's sin precision, so GLSL, HLSL and a JS copy disagree.
  float hash11(float x) { x = wrap01(x * 0.1031); x *= x + 33.33; x *= x + x; return wrap01(x); }
  vec3 pathColor(float index) { return index < 0.5 ? Pink : (index < 1.5 ? Gold : Blue); }

  // Sign program, one controller for the gate. It only adds light; the normal light is the floor.
  // x = sweep: segments brighten one by one in path order, stay bright through the hold, then ease back.
  // y = flash: each blink is normal -> brighter -> normal. Then normal light until the loop restarts.
  // On ramps in over the attack, off decays over the afterglow.
  const float PROGRAM_SEGMENTS = 10.0; // STAR.points * 2 in NeonStarGateMesh.mjs
  vec2 signProgramLevel(float segment, float seconds) {
    float stepSeconds = max(ProgramStepSeconds, 0.01);
    float holdEnd = PROGRAM_SEGMENTS * stepSeconds + max(ProgramHoldSeconds, 0.0);
    float blinkSeconds = max(ProgramBlinkSeconds, 0.02);
    float blinkCount = floor(ProgramBlinkCount + 0.5);
    float blinkEnd = holdEnd + blinkCount * blinkSeconds;
    float loopSeconds = blinkEnd + max(ProgramGapSeconds, 0.0);
    float u = loopSeconds * wrap01((seconds - ProgramLagSteps * stepSeconds) / loopSeconds);
    float attack = max(ProgramAttackSeconds, 0.001);
    float afterglow = max(ProgramAfterglowSeconds, 0.001);

    float segmentOn = segment * stepSeconds;
    float sweep = u < segmentOn ? 1.0 - smoothstep(0.0, afterglow, u + loopSeconds - holdEnd)
                : (u < holdEnd ? smoothstep(0.0, attack, u - segmentOn) : 1.0 - smoothstep(0.0, afterglow, u - holdEnd));

    float flash = 0.0;
    float flashOn = 0.5 * blinkSeconds;
    if (blinkCount >= 1.0 && u >= holdEnd) {
      if (u < blinkEnd) {
        float w = mod(u - holdEnd, blinkSeconds);
        float residue = u - holdEnd >= blinkSeconds ? 1.0 - smoothstep(0.0, afterglow, w + blinkSeconds - flashOn) : 0.0;
        flash = w < flashOn ? max(smoothstep(0.0, attack, w), residue) : 1.0 - smoothstep(0.0, afterglow, w - flashOn);
      } else {
        flash = 1.0 - smoothstep(0.0, afterglow, u - (blinkEnd - blinkSeconds + flashOn));
      }
    }
    return vec2(sweep, flash);
  }

  // Failing tube: brightness strings sampled at 12 Hz and interpolated (Quake / Valve light styles, smoothed).
  const float STUTTER[7] = float[7](1.0, 0.45, 0.95, 0.6, 1.0, 0.3, 1.0);
  const float RESTRIKE[9] = float[9](1.0, 0.1, 0.05, 0.08, 0.5, 0.1, 0.7, 0.2, 1.0);
  const float SAG[3] = float[3](1.0, 0.55, 1.0);
  float patternSample(float pattern, float index) {
    int i = int(index);
    return pattern < 0.5 ? STUTTER[i] : (pattern < 1.5 ? RESTRIKE[i] : SAG[i]);
  }
  // One possible episode per window of FlickerBurstSeconds at a random start, about one window in four quiet,
  // so the gaps between episodes are irregular. Returns the tube's brightness (1 = normal).
  float failingTubeLevel(float seconds, float seed) {
    float window = max(FlickerBurstSeconds, 1.0);
    float cell = floor(seconds / window);
    if (hash11(cell * 1.31 + seed * 17.0) < 0.25) return 1.0;
    float pattern = floor(hash11(cell * 2.17 + seed * 29.0) * 3.0);
    float lastIndex = pattern < 0.5 ? 6.0 : (pattern < 1.5 ? 8.0 : 2.0);
    float start = hash11(cell + seed * 13.0) * (window - lastIndex / 12.0);
    float x = (seconds - cell * window - start) * 12.0;
    if (x < 0.0 || x > lastIndex) return 1.0;
    float i = floor(x);
    return mix(patternSample(pattern, i), patternSample(pattern, min(i + 1.0, lastIndex)), x - i);
  }

  void main() {
    float pathT = wrap01(atan(vPathCS.y, vPathCS.x) / TAU);
    float tubeSeed = vTubeIndex * 0.37 + max(vFlickerAt, 0.0);

    float warm = smoothstep(0.25, 0.72, vUv.x);
    vec3 tint = mix(Pink, Gold, warm);
    float d = (vUv.y - 0.47) / 0.11;
    float blue = exp(-d * d) * smoothstep(0.65, 0.95, vUv.x) * 0.38;
    tint = mix(tint, Blue, blue);

    // Gas colour: one colour per tube, or (PlanarColorMix 1) colour A to B from left to right across the gate's front.
    vec3 gas = mix(vTubeIndex < 0.5 ? GasColorA : GasColorB, mix(GasColorA, GasColorB, warm), PlanarColorMix);
    tint = mix(tint, gas, GasColorMix);

    // Colour along the path: softness 0 switches hard at each third, 1 blends across the whole third.
    float c = wrap01(pathT * PathColorRepeat + PathColorOffset) * 3.0;
    float third = floor(c);
    float blend = clamp((c - third - (1.0 - PathColorSoftness)) / max(PathColorSoftness, 0.0001), 0.0, 1.0);
    tint = mix(tint, mix(pathColor(third), pathColor(mod(third + 1.0, 3.0)), blend), PathColorMix);

    // Burst timing (flicker style 1 and the glitch): one 0.35 s burst of three dips per cycle, per tube.
    float cycle = max(FlickerBurstSeconds, 0.5);
    float localSeconds = Seconds + tubeSeed * 37.0;
    float cell = floor(localSeconds / cycle);
    float burstT = (localSeconds - cell * cycle - hash11(cell + tubeSeed * 13.0) * (cycle - 0.4)) / 0.35;
    float inBurst = step(0.0, burstT) * step(burstT, 1.0);
    tint = mix(tint, tint.brg, GlitchAmount * inBurst);

    tint = mix(tint, Color, clamp(UseActorColor, 0.0, 1.0));

    // Saturated edge: towards the silhouette, a darker and more saturated version of the same colour.
    float facing = abs(dot(normalize(vNormalView), normalize(-vViewPosition)));
    float luminance = dot(tint, vec3(0.2126, 0.7152, 0.0722));
    vec3 deep = max(mix(vec3(luminance), tint, 1.6), 0.0) * 0.45;
    tint = mix(tint, deep, EdgeSaturation * (1.0 - facing));

    float pulse = 1.0 - PulseAmount * 0.5 + PulseAmount * 0.5 * sin(Seconds * TAU * PulseHz);

    // Chase: the sign program, or a smooth band (with steps >= 1 it jumps segment by segment; flash at the loop end).
    float brightness;
    if (ChaseMode > 0.5) {
      // The 10 segments are equal joint to joint, so the segment comes from the path position (Unreal has no flat UVs).
      vec2 program = signProgramLevel(floor(wrap01(pathT - vCentreLine.x) * PROGRAM_SEGMENTS), Seconds);
      brightness = 1.0 + ProgramSweepBoost * program.x + ProgramFlashBoost * program.y;
    } else {
    float steps = floor(ChaseSteps + 0.5);
    float phase = wrap01(Seconds / max(ChaseLoopSeconds, 0.01));
    float chaseT = steps >= 1.0 ? (floor(pathT * steps) + 0.5) / steps : pathT;
    float head = steps >= 1.0 ? (floor(phase * steps) + 0.5) / steps : phase;
    float chaseDistance = pathDistance(chaseT, head);
    float band = chaseDistance < ChaseWidth * 0.5 ? 0.5 + 0.5 * cos(TAU * chaseDistance / ChaseWidth) : 0.0;
    brightness = 1.0 - ChaseAmount * (1.0 - band);
    brightness = mix(brightness, 1.0, ChaseFlash * step(0.92, phase));
    }

    if (vFlickerAt >= 0.0) {
      float envelope = 1.0 - smoothstep(0.0, FlickerWidth * 0.5, pathDistance(pathT, vFlickerAt));
      float smoothWobble = clamp(0.5 + 0.5 * sin(Seconds * (7.0 + 11.0 * vFlickerAt)) * sin(Seconds * (2.3 + 5.0 * vFlickerAt) + vFlickerAt * TAU), 0.0, 1.0);
      float burstDip = inBurst * step(0.5, wrap01(burstT * 3.0));
      float failingDip = 1.0 - failingTubeLevel(Seconds + tubeSeed * 37.0, tubeSeed);
      float dip = FlickerStyle < 0.5 ? smoothWobble : (FlickerStyle < 1.5 ? burstDip : failingDip);
      brightness *= 1.0 - FlickerAmount * envelope * dip;
    }

    // Old tube: uneven brightness along the tube (whole waves, so no seam) and a slow breathing per tube.
    float waves = floor(UnevennessScale + 0.5);
    float uneven = 0.5 + 0.3 * sin(TAU * pathT * waves + tubeSeed * 11.0) + 0.2 * sin(TAU * pathT * (2.0 * waves + 1.0) + tubeSeed * 5.0);
    brightness *= 1.0 - Unevenness * uneven;
    brightness *= 1.0 - Breathing * (0.5 + 0.3 * sin(TAU * 0.2 * Seconds + tubeSeed * 7.0) + 0.2 * sin(TAU * 0.53 * Seconds + tubeSeed * 3.0));

    // Shell lines (直紋): rings around the shell's cross-section at fixed places on the path, so they run from
    // the front face to the rear face. RibCount per star edge, one at every segment joint (vCentreLine.x);
    // width in cm of the centre line. The edge is one screen pixel wide (fwidth of the seamless pathCS).
    float ribLines = PROGRAM_SEGMENTS * max(floor(RibCount + 0.5), 1.0);
    float ribU = (pathT - vCentreLine.x) * ribLines;
    float ribDistance = abs(ribU - floor(ribU + 0.5)) / ribLines * vCentreLine.y;
    float ribEdge = length(fwidth(vPathCS)) / TAU * vCentreLine.y;
    float rib = 1.0 - smoothstep(RibWidthCm * 0.5 - ribEdge, RibWidthCm * 0.5 + ribEdge, ribDistance);
    brightness *= 1.0 + RibAmount * rib;
    // Line colours alternate A, B along the path; the line count is always even (10 per line per edge), so no seam.
    float ribIndex = floor(ribU + 0.5);
    vec3 ribColor = ribIndex - 2.0 * floor(ribIndex * 0.5) < 0.5 ? RibColorA : RibColorB;
    tint = mix(tint, ribColor, RibColorMix * rib);

    // Cyber scan: a faint band sweeping the gate from top to bottom in the front projection.
    float scanV = mix(0.97, 0.03, wrap01(Seconds / max(ScanSeconds, 0.1)));
    float scanD = (vUv.y - scanV) / 0.025;
    brightness += ScanAmount * exp(-scanD * scanD);

    gl_FragColor = vec4(tint * Intensity * NeonGain * pulse * brightness * Opacity, 1.0);
  }
`;

const look = await (await fetch('../NeonGateLook.json', { cache: 'no-store' })).json();
// Unreal's values: v0.5 base, neutral parts, the values the HK material hard-codes, then its parameter defaults.
const parentDefaults = { ...V05_PARENT_DEFAULTS, ...NEW_PARENT_DEFAULTS, ...look.hardCoded, ...look.parentDefaults };
const SLOTS = Object.keys(look.instances);
const ueValuesOf = (slot) => ({ ...parentDefaults, ...look.instances[slot].overrides });
const toRgb = ([r, g, b]) => ({ r, g, b });

const values = {};
const starScale = {};
const thickness = {}; // all: every tube; per tube name: that tube
const depth = { Depth: 1 };
const HAND_BEND_START = { amountCm: 1.5, waves: 1, seed: 1 };
const handBend = { ...HAND_BEND_START };
const tipRounding = { Tip: STAR.cornerFraction };
const parts = {};
const halo = {};
const view = { compare: false };

function resetState() {
  for (const slot of SLOTS) {
    const merged = { ...parentDefaults, ...TUNING_START.all, ...TUNING_START[slot], ...look.hardCoded, ...look.instances[slot].overrides };
    values[slot] ??= {};
    for (const name of SCALARS) values[slot][name] = merged[name];
    // Colours are {r, g, b} objects that the panel edits in place; linear values, as in the material.
    for (const name of COLORS) values[slot][name] = Object.assign(values[slot][name] ?? {}, toRgb(merged[name]));
  }
  for (const tube of TUBES) starScale[tube.name] = look.mesh.starScale?.[tube.name] ?? tube.starScale;
  thickness.all = look.mesh.thickness?.all ?? 1;
  for (const tube of TUBES) thickness[tube.name] = look.mesh.thickness?.[tube.name] ?? tube.thickness;
  depth.Depth = look.mesh.depth ?? 1;
  Object.assign(handBend, HAND_BEND_START, look.mesh.handBend);
  tipRounding.Tip = look.mesh.tipRounding ?? STAR.cornerFraction;
  for (const part of Object.keys(PARTS)) parts[part] = look.parts.includes(part);
  Object.assign(halo, HALO_START);
}

function loadSavedState() {
  let saved;
  try {
    saved = JSON.parse(localStorage.getItem(STORAGE_KEY));
  } catch {
    return;
  }
  if (!saved) return;
  for (const slot of SLOTS) {
    for (const name of SCALARS) if (typeof saved.values?.[slot]?.[name] === 'number') values[slot][name] = saved.values[slot][name];
    for (const name of COLORS) if (saved.values?.[slot]?.[name]) Object.assign(values[slot][name], saved.values[slot][name]);
  }
  for (const name of Object.keys(starScale)) if (typeof saved.starScale?.[name] === 'number') starScale[name] = saved.starScale[name];
  for (const name of Object.keys(thickness)) if (typeof saved.thickness?.[name] === 'number') thickness[name] = saved.thickness[name];
  if (typeof saved.depth?.Depth === 'number') depth.Depth = saved.depth.Depth;
  for (const name of Object.keys(handBend)) if (typeof saved.handBend?.[name] === 'number') handBend[name] = saved.handBend[name];
  if (typeof saved.tipRounding?.Tip === 'number') tipRounding.Tip = saved.tipRounding.Tip;
  for (const part of Object.keys(parts)) if (typeof saved.parts?.[part] === 'boolean') parts[part] = saved.parts[part];
  Object.assign(halo, saved.halo);
}

const saveState = () => localStorage.setItem(STORAGE_KEY, JSON.stringify({ values, starScale, thickness, depth, handBend, tipRounding, parts, halo }));

/** The values the shader gets: UE today while comparing, otherwise the tuning with every part that is off neutral. */
function shaderValuesOf(slot) {
  if (view.compare) return ueValuesOf(slot);
  const result = { ...values[slot] };
  for (const [part, neutral] of Object.entries(PARTS)) if (neutral && !parts[part]) Object.assign(result, neutral);
  return result;
}

/** buildMesh options: the tuning of each mesh part that is on; UE today while comparing. */
function meshOptions() {
  if (view.compare) return meshOptionsFromLook(look.mesh);
  const own = (key) => Object.fromEntries(TUBES.map((tube) => [tube.name, tube[key]]));
  const thicknessOn = parts.thickness && !view.compare;
  const { all, ...perTube } = thickness;
  return {
    starScale: parts.size && !view.compare ? starScale : own('starScale'),
    thickness: thicknessOn ? perTube : own('thickness'),
    thicknessAll: thicknessOn ? all : 1,
    depth: parts.depth && !view.compare ? depth.Depth : 1,
    handBend: parts.handBend && !view.compare ? handBend : { amountCm: 0, waves: 1, seed: 0 },
    tipRounding: parts.tipRounding && !view.compare ? tipRounding.Tip : STAR.cornerFraction,
  };
}

const activeHalo = () => (view.compare || !parts.halo ? HALO_OFF : halo);

function lookJson() {
  const round = (v) => Math.round(v * 10000) / 10000;
  const asArray = (v) => (Array.isArray(v) ? v : [v.r, v.g, v.b]);
  const instances = {};
  for (const slot of SLOTS) {
    const shaderValues = shaderValuesOf(slot);
    const overrides = {};
    for (const name of SCALARS) {
      if (round(shaderValues[name]) !== round(parentDefaults[name])) overrides[name] = round(shaderValues[name]);
    }
    for (const name of COLORS) {
      const value = asArray(shaderValues[name]).map(round);
      if (value.some((x, i) => x !== round(parentDefaults[name][i]))) overrides[name] = value;
    }
    instances[slot] = { asset: look.instances[slot].asset, overrides };
  }
  const options = meshOptions();
  const roundAll = (object) => Object.fromEntries(Object.entries(object).map(([name, v]) => [name, round(v)]));
  const mesh = { starScale: roundAll(options.starScale), thickness: roundAll({ all: options.thicknessAll, ...options.thickness }), depth: round(options.depth), handBend: roundAll(options.handBend), tipRounding: round(options.tipRounding) };
  const preview = { ...activeHalo(), background: halo.background };
  return JSON.stringify({ material: look.material, parentDefaults, instances, mesh, parts, preview }, null, 2);
}

resetState();
loadSavedState();

const canvas = document.getElementById('viewport');
const statusLine = document.getElementById('status');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true });
renderer.setPixelRatio(window.devicePixelRatio);
renderer.toneMapping = THREE.ACESFilmicToneMapping;

const scene = new THREE.Scene();
scene.background = new THREE.Color(halo.background);
// The ship camera: 90 deg horizontal field of view; the distance gives gate A the size it has in the PIE frame.
const SHIP_CAMERA_HORIZONTAL_FOV_DEG = 90;
const VIEW_DISTANCE_M = 14.5;
const camera = new THREE.PerspectiveCamera(60, 1, 0.05, 500);
const controls = new OrbitControls(camera, canvas);
controls.enableDamping = true;

const materials = {};
for (const slot of SLOTS) {
  const uniforms = { Seconds: { value: 0 } };
  for (const name of SCALARS) uniforms[name] = { value: 0 };
  for (const name of COLORS) uniforms[name] = { value: new THREE.Vector3() };
  materials[slot] = new THREE.ShaderMaterial({
    uniforms, vertexShader, fragmentShader,
    blending: THREE.AdditiveBlending, transparent: true, depthWrite: false, side: THREE.DoubleSide,
  });
}

function pushUniforms() {
  for (const slot of SLOTS) {
    const shaderValues = shaderValuesOf(slot);
    const { uniforms } = materials[slot];
    for (const name of SCALARS) uniforms[name].value = shaderValues[name];
    for (const name of COLORS) {
      const c = shaderValues[name];
      if (Array.isArray(c)) uniforms[name].value.fromArray(c);
      else uniforms[name].value.set(c.r, c.g, c.b);
    }
  }
}

const composer = new EffectComposer(renderer, new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType }));
composer.addPass(new RenderPass(scene, camera));
const bloom = new UnrealBloomPass(new THREE.Vector2(1, 1), HALO_OFF.strength, HALO_OFF.radius, HALO_OFF.threshold);
composer.addPass(bloom);
composer.addPass(new OutputPass());

function applyHalo() {
  const active = activeHalo();
  renderer.toneMappingExposure = active.exposure;
  bloom.strength = active.strength;
  bloom.radius = active.radius;
  bloom.threshold = active.threshold;
  scene.background.set(halo.background);
}

const meshes = [];
function rebuildMesh() {
  for (const mesh of meshes.splice(0)) {
    scene.remove(mesh);
    mesh.geometry.dispose();
  }
  const options = meshOptions();
  const sections = buildMesh(options);
  for (const section of sections) {
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.Float32BufferAttribute(section.positions.flatMap(toGltfPosition), 3));
    geometry.setAttribute('normal', new THREE.Float32BufferAttribute(section.normals.flatMap(toGltfDirection), 3));
    geometry.setAttribute('uv', new THREE.Float32BufferAttribute(section.uvs.flatMap(toGltfUv), 2));
    geometry.setAttribute('pathCS', new THREE.Float32BufferAttribute(section.pathCS.flat(), 2));
    geometry.setAttribute('flickerAt', new THREE.Float32BufferAttribute(section.flickerAt, 1));
    geometry.setAttribute('tubeIndex', new THREE.Float32BufferAttribute(section.tubeIndex, 1));
    geometry.setAttribute('centreLine', new THREE.Float32BufferAttribute(section.centreLine.flat(), 2));
    geometry.setIndex(section.triangles.flat());
    const mesh = new THREE.Mesh(geometry, materials[section.material]);
    meshes.push(mesh);
    scene.add(mesh);
  }
  const tubeLines = TUBES.map((tube) => {
    const { innerRadius, edgeLength } = starDimensions(options.starScale[tube.name]);
    const width = 2 * tube.a * options.thicknessAll * options.thickness[tube.name];
    return `${tube.name}: width ${width.toFixed(1)} cm, inner ${(innerRadius / 100).toFixed(2)} m, edge ${(edgeLength / 100).toFixed(2)} m`;
  });
  let [minY, maxY] = [Infinity, -Infinity];
  for (const section of sections) for (const [, y] of section.positions) [minY, maxY] = [Math.min(minY, y), Math.max(maxY, y)];
  const offsetYOf = (name) => TUBES.find((tube) => tube.name === name).offsetY * options.depth;
  const energySpacing = offsetYOf('EnergyFront') - offsetYOf('EnergyRear');
  const prefix = view.compare ? 'Showing UE today · ' : '';
  statusLine.textContent = `${prefix}Clear opening ${(clearOpeningRadius(sections) / 100).toFixed(2)} m · `
    + `Gate depth ${((maxY - minY) / 100).toFixed(2)} m, Energy front-rear ${(energySpacing / 100).toFixed(2)} m · `
    + `Hand bend max ${Math.max(...sections.map((s) => s.maxBendCm)).toFixed(2)} cm · `
    + `Tip corner ${tipCornerLegCm(1, options.tipRounding).toFixed(1)} cm per edge · ${tubeLines.join(' · ')}`;
}

const VIEWS = { front: [0, 0, 1], back: [0, 0, -1], side: [1, 0, 0.0001], iso: [0.8, 0.5, 1] };
function setView(name) {
  camera.position.fromArray(VIEWS[name]).normalize().multiplyScalar(VIEW_DISTANCE_M);
  controls.target.set(0, 0, 0);
  controls.update();
}
for (const button of document.querySelectorAll('[data-view]')) button.onclick = () => setView(button.dataset.view);
setView('front');

function resize() {
  const { clientWidth: w, clientHeight: h } = canvas;
  renderer.setSize(w, h, false);
  composer.setSize(w, h);
  bloom.setSize(w, h);
  camera.aspect = w / Math.max(h, 1);
  const halfHorizontal = THREE.MathUtils.degToRad(SHIP_CAMERA_HORIZONTAL_FOV_DEG / 2);
  camera.fov = THREE.MathUtils.radToDeg(2 * Math.atan(Math.tan(halfHorizontal) / camera.aspect));
  camera.updateProjectionMatrix();
}
window.addEventListener('resize', resize);
resize();

// ---- Panel ----
const EDIT_TARGETS = {
  'Tubes (Energy + Accent)': ['Energy', 'Accent'], FrameGlass: ['FrameGlass'], Energy: ['Energy'],
  Accent: ['Accent'], All: SLOTS,
};
const editState = { target: 'Tubes (Energy + Accent)' };
const edit = {}; // shows the first selected slot; a change is written to every selected slot
const guiControllers = [];

function loadEdit() {
  const first = values[EDIT_TARGETS[editState.target][0]];
  for (const name of SCALARS) edit[name] = first[name];
  for (const name of COLORS) edit[name] = Object.assign(edit[name] ?? {}, first[name]);
}

function refresh({ mesh = false } = {}) {
  loadEdit();
  for (const controller of guiControllers) controller.updateDisplay();
  pushUniforms();
  applyHalo();
  if (mesh) rebuildMesh();
  saveState();
}

function editSlider(folder, name, label, ...range) {
  const controller = folder.add(edit, name, ...range).name(label).onChange(() => {
    for (const slot of EDIT_TARGETS[editState.target]) values[slot][name] = edit[name];
    refresh();
  });
  guiControllers.push(controller);
}

function editColor(folder, name, label) {
  guiControllers.push(folder.addColor(edit, name).name(label).onChange(() => {
    for (const slot of EDIT_TARGETS[editState.target]) Object.assign(values[slot][name], edit[name]);
    refresh();
  }));
}

function editPalette(folder, name, label) {
  const pick = { swatch: '' };
  folder.add(pick, 'swatch', ['', ...Object.keys(PALETTE)]).name(label).onChange((swatch) => {
    if (!swatch) return;
    for (const slot of EDIT_TARGETS[editState.target]) Object.assign(values[slot][name], toRgb(linearOf(swatch)));
    pick.swatch = '';
    refresh();
  });
}

function partToggle(folder, part, label = 'On', mesh = false) {
  guiControllers.push(folder.add(parts, part).name(label).onChange(() => refresh({ mesh })));
}

loadEdit();
const gui = new GUI({ title: 'Neon gate' });

const presetFolder = gui.addFolder('Presets');
for (const [name, preset] of Object.entries(PRESETS)) {
  presetFolder.add({
    apply() {
      resetState();
      for (const part of preset.parts) parts[part] = true;
      for (const slot of SLOTS) Object.assign(values[slot], preset.all, preset[slot]);
      refresh({ mesh: true });
    },
  }, 'apply').name(name);
}

gui.add(editState, 'target', Object.keys(EDIT_TARGETS)).name('Edit').onChange(() => refresh());

const sizeFolder = gui.addFolder('大小差異 (size)');
partToggle(sizeFolder, 'size', 'On', true);
for (const tube of TUBES) {
  guiControllers.push(sizeFolder.add(starScale, tube.name, 0.8, 1.2, 0.005).onChange(() => refresh({ mesh: true })));
}
const spread = { Spread: 0 };
sizeFolder.add(spread, 'Spread', 0, 0.1, 0.005).name('Spread (inner -, outer +)').onChange((s) => {
  starScale.AccentInner = 1 - s;
  starScale.AccentOuter = 1 + s;
  refresh({ mesh: true });
});

const thicknessFolder = gui.addFolder('粗幼 (thickness)');
partToggle(thicknessFolder, 'thickness', 'On', true);
guiControllers.push(thicknessFolder.add(thickness, 'all', 0.5, 3, 0.05).name('All tubes').onChange(() => refresh({ mesh: true })));
for (const tube of TUBES) {
  guiControllers.push(thicknessFolder.add(thickness, tube.name, 0.5, 3, 0.05).onChange(() => refresh({ mesh: true })));
}

const depthFolder = gui.addFolder('深度 (depth)');
partToggle(depthFolder, 'depth', 'On', true);
guiControllers.push(depthFolder.add(depth, 'Depth', 0.5, 3, 0.05).onChange(() => refresh({ mesh: true })));

const handBendFolder = gui.addFolder('手工扭曲 (hand bend)');
partToggle(handBendFolder, 'handBend', 'On', true);
guiControllers.push(handBendFolder.add(handBend, 'amountCm', 0, 4, 0.05).name('Amount (cm)').onChange(() => refresh({ mesh: true })));
guiControllers.push(handBendFolder.add(handBend, 'waves', 1, 4, 1).name('Waves per edge').onChange(() => refresh({ mesh: true })));
guiControllers.push(handBendFolder.add(handBend, 'seed', 0, 50, 1).name('Seed').onChange(() => refresh({ mesh: true })));

const tipFolder = gui.addFolder('星尖圓角 (tip rounding)');
partToggle(tipFolder, 'tipRounding', 'On', true);
guiControllers.push(tipFolder.add(tipRounding, 'Tip', 0.02, 0.3, 0.005).name('Tip rounding (share of edge)').onChange(() => refresh({ mesh: true })));

// The lines exist only on the shell, so these sliders edit FrameGlass whatever "Edit" shows.
const ribsFolder = gui.addFolder('外殼直紋 (shell lines)');
partToggle(ribsFolder, 'ribs', 'On');
const shellSlider = (name, label, ...range) =>
  guiControllers.push(ribsFolder.add(values.FrameGlass, name, ...range).name(label).onChange(() => refresh()));
shellSlider('RibAmount', 'Amount', 0, 6, 0.05);
shellSlider('RibCount', 'Lines per edge', 1, 12, 1);
shellSlider('RibWidthCm', 'Width (cm)', 1, 20, 0.5);
shellSlider('RibColorMix', 'Colour mix', 0, 1, 0.01);
for (const [name, label] of [['RibColorA', 'Line colour A'], ['RibColorB', 'Line colour B']]) {
  guiControllers.push(ribsFolder.addColor(values.FrameGlass, name).name(label).onChange(() => refresh()));
  const pick = { swatch: '' };
  ribsFolder.add(pick, 'swatch', ['', ...Object.keys(PALETTE)]).name(`${label} swatch`).onChange((swatch) => {
    if (!swatch) return;
    Object.assign(values.FrameGlass[name], toRgb(linearOf(swatch)));
    pick.swatch = '';
    refresh();
  });
}

const lightFolder = gui.addFolder('Neon light');
editSlider(lightFolder, 'NeonGain', 'Brightness', 0, 4, 0.01);
partToggle(lightFolder, 'edge', 'Saturated edge on');
editSlider(lightFolder, 'EdgeSaturation', 'Saturated edge', 0, 1, 0.01);

const colourFolder = gui.addFolder('Colour');
partToggle(colourFolder, 'gas', 'Gas colour on');
editSlider(colourFolder, 'GasColorMix', 'Gas colour mix', 0, 1, 0.01);
editSlider(colourFolder, 'PlanarColorMix', 'A to B left to right (0 = per tube)', 0, 1, 0.01);
editColor(colourFolder, 'GasColorA', 'Tube A (front / inner)');
editPalette(colourFolder, 'GasColorA', 'Tube A swatch');
editColor(colourFolder, 'GasColorB', 'Tube B (rear / outer)');
editPalette(colourFolder, 'GasColorB', 'Tube B swatch');
partToggle(colourFolder, 'path', '沿路徑轉色 on');
editSlider(colourFolder, 'PathColorMix', 'Path colour mix', 0, 1, 0.01);
editSlider(colourFolder, 'PathColorRepeat', 'Repeats per tube', 0, 5, 0.05);
editSlider(colourFolder, 'PathColorSoftness', 'Softness (0 hard, 1 smooth)', 0, 1, 0.01);
editSlider(colourFolder, 'PathColorOffset', 'Switch position', 0, 1, 0.005);
editColor(colourFolder, 'Pink', 'Path colour 1 (Pink)');
editColor(colourFolder, 'Gold', 'Path colour 2 (Gold)');
editColor(colourFolder, 'Blue', 'Path colour 3 (Blue)');

const chaseFolder = gui.addFolder('逐段追逐 (chase)');
partToggle(chaseFolder, 'chase');
editSlider(chaseFolder, 'ChaseMode', 'Mode', { 'sign program': 1, 'smooth chase': 0 });
const programFolder = chaseFolder.addFolder('Sign program');
editSlider(programFolder, 'ProgramSweepBoost', 'Sweep brighten', 0, 1, 0.01);
editSlider(programFolder, 'ProgramFlashBoost', 'Flash brighten', 0, 1.5, 0.01);
editSlider(programFolder, 'ProgramStepSeconds', 'Build-up step (s)', 0.05, 1, 0.01);
editSlider(programFolder, 'ProgramHoldSeconds', 'Hold (s)', 0, 5, 0.05);
editSlider(programFolder, 'ProgramBlinkCount', 'Flashes', 0, 6, 1);
editSlider(programFolder, 'ProgramBlinkSeconds', 'Flash (s, bright + normal)', 0.1, 1.5, 0.01);
editSlider(programFolder, 'ProgramGapSeconds', 'Normal light (s)', 0, 8, 0.05);
editSlider(programFolder, 'ProgramLagSteps', 'Lag (steps)', 0, 5, 0.5);
editSlider(programFolder, 'ProgramAttackSeconds', 'Switch on (s)', 0.001, 0.2, 0.001);
editSlider(programFolder, 'ProgramAfterglowSeconds', 'Afterglow (s)', 0.001, 0.4, 0.001);
const smoothChaseFolder = chaseFolder.addFolder('Smooth chase');
editSlider(smoothChaseFolder, 'ChaseAmount', 'Amount (how dark the rest is)', 0, 1, 0.01);
editSlider(smoothChaseFolder, 'ChaseWidth', 'Width (share of tube)', 0.02, 1, 0.01);
editSlider(smoothChaseFolder, 'ChaseLoopSeconds', 'Loop (s)', 0.5, 30, 0.1);
editSlider(smoothChaseFolder, 'ChaseSteps', 'Steps (0 smooth)', 0, 20, 1);
editSlider(smoothChaseFolder, 'ChaseFlash', 'End flash', 0, 1, 0.01);
smoothChaseFolder.close();

const flickerFolder = gui.addFolder('輕微閃爍 (flicker)');
partToggle(flickerFolder, 'flicker');
editSlider(flickerFolder, 'FlickerAmount', 'Amount', 0, 1, 0.01);
editSlider(flickerFolder, 'FlickerWidth', 'Width (share of tube)', 0.01, 0.3, 0.005);
editSlider(flickerFolder, 'FlickerStyle', 'Style', { 'failing tube': 2, burst: 1, smooth: 0 });
editSlider(flickerFolder, 'FlickerBurstSeconds', 'Average gap (s)', 1, 20, 0.5);

const oldTubeFolder = gui.addFolder('Old tube');
partToggle(oldTubeFolder, 'oldTube');
editSlider(oldTubeFolder, 'Unevenness', 'Unevenness', 0, 0.1, 0.005);
editSlider(oldTubeFolder, 'UnevennessScale', 'Waves per tube', 1, 8, 1);
editSlider(oldTubeFolder, 'Breathing', 'Breathing', 0, 0.05, 0.001);

const cyberFolder = gui.addFolder('Cyber layer');
partToggle(cyberFolder, 'cyber');
editSlider(cyberFolder, 'ScanAmount', 'Scan', 0, 1, 0.01);
editSlider(cyberFolder, 'ScanSeconds', 'Scan loop (s)', 1, 15, 0.5);
editSlider(cyberFolder, 'GlitchAmount', 'Glitch', 0, 1, 0.01);

const haloFolder = gui.addFolder('Halo (preview only)');
partToggle(haloFolder, 'halo');
for (const [name, range] of Object.entries({ exposure: [0.1, 4, 0.01], strength: [0, 3, 0.01], radius: [0, 1, 0.01], threshold: [0, 4, 0.01] })) {
  guiControllers.push(haloFolder.add(halo, name, ...range).onChange(() => refresh()));
}
guiControllers.push(haloFolder.addColor(halo, 'background').onChange(() => refresh()));

const advanced = gui.addFolder('Advanced (raw values per slot)');
for (const slot of SLOTS) {
  const folder = advanced.addFolder(slot);
  for (const name of SCALARS) {
    const range = ADVANCED_RANGES[name] ?? [0, Math.max(1, parentDefaults[name] * 4), 0.001];
    guiControllers.push(folder.add(values[slot], name, ...range).onChange(() => refresh()));
  }
  for (const name of COLORS) guiControllers.push(folder.addColor(values[slot], name).onChange(() => refresh()));
  folder.close();
}
advanced.close();

const jsonView = document.getElementById('json');
gui.add({
  async copyJson() {
    try {
      await navigator.clipboard.writeText(lookJson());
      statusLine.textContent = 'JSON copied.';
    } catch (error) {
      statusLine.textContent = `Copy failed: ${error.message}. Use Show JSON.`;
    }
  },
}, 'copyJson').name('Copy JSON');
gui.add({
  showJson() {
    jsonView.textContent = lookJson();
    jsonView.style.display = jsonView.style.display === 'block' ? 'none' : 'block';
  },
}, 'showJson').name('Show JSON');
gui.add({
  reset() {
    localStorage.removeItem(STORAGE_KEY);
    resetState();
    refresh({ mesh: true });
  },
}, 'reset').name('Reset to UE values');

// Held down: UE today; released: the tuning.
const compareButton = document.getElementById('compare');
const setCompare = (on) => {
  if (view.compare === on) return;
  view.compare = on;
  pushUniforms();
  applyHalo();
  rebuildMesh();
};
compareButton.addEventListener('pointerdown', () => setCompare(true));
for (const type of ['pointerup', 'pointerleave', 'pointercancel']) compareButton.addEventListener(type, () => setCompare(false));

pushUniforms();
applyHalo();
rebuildMesh();

const clock = new THREE.Clock();
renderer.setAnimationLoop(() => {
  const seconds = clock.getElapsedTime();
  for (const material of Object.values(materials)) material.uniforms.Seconds.value = seconds;
  controls.update();
  composer.render();
});
