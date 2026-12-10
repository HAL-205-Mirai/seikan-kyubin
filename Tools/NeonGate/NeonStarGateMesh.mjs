/**
 * The neon star gate mesh (/Game/FX/Fx_Boost/Neon3D/SM_NeonStarGate) as parameters and a pure builder.
 * No Node API: GenerateNeonStarGate.mjs (GLB for Unreal) and Preview/ (browser) both import it.
 *
 * Build frame: right-handed, Z up, centimetres; the star lies in the XZ plane, depth is Y. This is the frame of
 * Extras/BoostTransit/SourceArt/SM_NeonStarGate.obj. Unreal imports it with Y negated (the asset's front rail is at -Y).
 * glTF and three.js use Y up, metres: toGltfPosition / toGltfDirection / toGltfUv convert. UV0 is built with the
 * OBJ's V (origin at the bottom); glTF's V (origin at the top) is also Unreal's.
 *
 * Every tube is a closed sweep along the star path: one ring of SECTION_POINTS per path sample.
 * The path is a five-point star whose corners are quadratic Bezier curves with the sharp vertex as control point.
 */
export const STAR = {
  points: 5,
  tipRadius: 680,
  innerRadius: 395,
  firstTipDeg: 90,
  cornerFraction: 0.16, // share of each edge, at each end, that belongs to the rounded corner
  samplesPerPiece: 12, // per corner and per straight part
};
export const SECTION_POINTS = 12;

// offsetN: along the path's in-plane outward normal; offsetY: depth; a: half width in plane; b: half depth.
export const TUBES = [
  { name: 'Frame', material: 'FrameGlass', offsetN: 0, offsetY: 0, a: 25, b: 38 },
  { name: 'EnergyFront', material: 'Energy', offsetN: 0, offsetY: 37, a: 8, b: 8 },
  { name: 'EnergyRear', material: 'Energy', offsetN: 0, offsetY: -37, a: 6, b: 7 },
  { name: 'AccentInner', material: 'Accent', offsetN: -23, offsetY: 0, a: 3, b: 4 },
  { name: 'AccentOuter', material: 'Accent', offsetN: 23, offsetY: 0, a: 2.2, b: 3 },
];
export const MATERIAL_SLOTS = ['FrameGlass', 'Energy', 'Accent'];

// Front planar projection: UV = (0.5 + X * scale, 0.5 - Z * scale).
export const UV_SCALE = 1 / 1500;

const polar = (radius, deg) => [radius * Math.cos((deg * Math.PI) / 180), radius * Math.sin((deg * Math.PI) / 180)];
const lerp2 = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
const bezier2 = (p0, p1, p2, t) => {
  const s = 1 - t;
  return [s * s * p0[0] + 2 * s * t * p1[0] + t * t * p2[0], s * s * p0[1] + 2 * s * t * p1[1] + t * t * p2[1]];
};

/** Path samples in the XZ plane, as [x, z], counter-clockwise from the start of the first tip's corner. */
function buildStarPath() {
  const { points, tipRadius, innerRadius, firstTipDeg, cornerFraction: f, samplesPerPiece: n } = STAR;
  const step = 360 / points;
  const tip = (k) => polar(tipRadius, firstTipDeg + k * step);
  const inner = (k) => polar(innerRadius, firstTipDeg + (k + 0.5) * step);

  const samples = [];
  const addCorner = (before, corner, after) => {
    const p0 = lerp2(corner, before, f);
    const p2 = lerp2(corner, after, f);
    for (let i = 0; i < n; i++) samples.push(bezier2(p0, corner, p2, i / n));
  };
  const addEdge = (from, to) => {
    const start = lerp2(from, to, f);
    const end = lerp2(to, from, f);
    for (let i = 0; i < n; i++) samples.push(lerp2(start, end, i / n));
  };

  for (let k = 0; k < points; k++) {
    addCorner(inner(k - 1), tip(k), inner(k));
    addEdge(tip(k), inner(k));
    addCorner(tip(k), inner(k), tip(k + 1));
    addEdge(inner(k), tip(k + 1));
  }
  return samples;
}

/** In-plane outward normal per sample, from the neighbouring samples (central difference). */
function buildOutwardNormals(path) {
  return path.map((_, i) => {
    const prev = path[(i - 1 + path.length) % path.length];
    const next = path[(i + 1) % path.length];
    const tx = next[0] - prev[0];
    const tz = next[1] - prev[1];
    const length = Math.hypot(tx, tz);
    return [tz / length, -tx / length];
  });
}

/** Positions (build frame), UVs and triangles per material slot, in the OBJ's vertex and face order. */
export function buildMesh() {
  const path = buildStarPath();
  const normals = buildOutwardNormals(path);
  const ringCount = path.length;

  const sections = MATERIAL_SLOTS.map((material) => ({ material, positions: [], uvs: [], triangles: [] }));
  for (const tube of TUBES) {
    const section = sections.find((s) => s.material === tube.material);
    const base = section.positions.length;
    for (let k = 0; k < ringCount; k++) {
      const [nx, nz] = normals[k];
      const cx = path[k][0] + nx * tube.offsetN;
      const cz = path[k][1] + nz * tube.offsetN;
      for (let j = 0; j < SECTION_POINTS; j++) {
        const angle = (2 * Math.PI * j) / SECTION_POINTS;
        const inPlane = tube.a * Math.cos(angle);
        const position = [cx + nx * inPlane, tube.offsetY + tube.b * Math.sin(angle), cz + nz * inPlane];
        section.positions.push(position);
        section.uvs.push([0.5 + position[0] * UV_SCALE, 0.5 - position[2] * UV_SCALE]);
      }
    }
    const index = (k, j) => base + (k % ringCount) * SECTION_POINTS + (j % SECTION_POINTS);
    for (let k = 0; k < ringCount; k++) {
      for (let j = 0; j < SECTION_POINTS; j++) {
        section.triangles.push([index(k, j), index(k + 1, j), index(k + 1, j + 1)]);
        section.triangles.push([index(k, j), index(k + 1, j + 1), index(k, j + 1)]);
      }
    }
  }
  for (const section of sections) section.normals = smoothNormals(section.positions, section.triangles);
  return sections;
}

/** Area-weighted vertex normals; the OBJ has none and Unreal smoothed it as one group. */
function smoothNormals(positions, triangles) {
  const sums = positions.map(() => [0, 0, 0]);
  for (const [a, b, c] of triangles) {
    const [pa, pb, pc] = [positions[a], positions[b], positions[c]];
    const u = [pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]];
    const v = [pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]];
    const cross = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
    for (const i of [a, b, c]) for (let axis = 0; axis < 3; axis++) sums[i][axis] += cross[axis];
  }
  return sums.map((n) => {
    const length = Math.hypot(n[0], n[1], n[2]) || 1;
    return [n[0] / length, n[1] / length, n[2] / length];
  });
}

/** Build frame (Z up, cm) to glTF (Y up, m): a rotation, so the triangle winding is kept. */
export const toGltfPosition = ([x, y, z]) => [x / 100, z / 100, -y / 100];
export const toGltfDirection = ([x, y, z]) => [x, z, -y];
export const toGltfUv = ([u, v]) => [u, 1 - v];
