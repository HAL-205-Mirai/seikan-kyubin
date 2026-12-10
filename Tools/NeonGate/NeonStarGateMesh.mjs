/**
 * The neon star gate mesh (/Game/FX/Fx_Boost/Neon3D/SM_NeonStarGate) as parameters and a pure builder.
 * No Node API: GenerateNeonStarGate.mjs (GLB for Unreal) and Preview/ (browser) both import it.
 *
 * Build frame: right-handed, Z up, centimetres; the star lies in the XZ plane, depth is Y. This is the frame of
 * Extras/BoostTransit/SourceArt/SM_NeonStarGate.obj. Unreal imports it with Y negated (the asset's front rail is at -Y).
 * glTF and three.js use Y up, metres: toGltfPosition / toGltfDirection / toGltfUv convert. UV0 is built with the
 * OBJ's V (origin at the bottom); glTF's V (origin at the top) is also Unreal's.
 *
 * Every tube is a closed sweep along its star path: one ring of SECTION_POINTS per path sample.
 * The path is a five-point star whose corners are quadratic Bezier curves with the sharp vertex as control point;
 * a tube's starScale scales that star (tip and inner radius, so every edge length) before its offsets apply.
 *
 * Per vertex for the effects: pathCS = (cos, sin) of 2 pi x the ring's share of its tube's arc length, so the
 * position along the tube wraps without a seam where the tube closes; flickerAt = the tube's flicker position
 * along the path (0 to 1), or -1 for none; tubeIndex = the tube's order inside its material slot (0, 1);
 * segment = the star edge the ring belongs to (0 to 2 x points - 1), with the joints at the middle of each bend.
 */
export const STAR = {
  points: 5,
  tipRadius: 680,
  innerRadius: 395,
  firstTipDeg: 90,
  cornerFraction: 0.16, // share of each edge, at each end, that belongs to the rounded corner
  samplesPerPiece: 12, // per corner, and per straight part (times the bend's waves while the hand bend is on)
};
export const SECTION_POINTS = 12;

// offsetN: along the path's in-plane outward normal; offsetY: depth; a: half width in plane; b: half depth;
// starScale: the tube's star size; thickness: multiplier of a and b; flickerAt: where along its path the tube
// flickers, -1 for nowhere.
export const TUBES = [
  { name: 'Frame', material: 'FrameGlass', offsetN: 0, offsetY: 0, a: 25, b: 38, starScale: 1, thickness: 1, flickerAt: -1 },
  { name: 'EnergyFront', material: 'Energy', offsetN: 0, offsetY: 37, a: 8, b: 8, starScale: 1, thickness: 1, flickerAt: 0.18 },
  { name: 'EnergyRear', material: 'Energy', offsetN: 0, offsetY: -37, a: 6, b: 7, starScale: 1, thickness: 1, flickerAt: 0.62 },
  { name: 'AccentInner', material: 'Accent', offsetN: -23, offsetY: 0, a: 3, b: 4, starScale: 1, thickness: 1, flickerAt: 0.86 },
  { name: 'AccentOuter', material: 'Accent', offsetN: 23, offsetY: 0, a: 2.2, b: 3, starScale: 1, thickness: 1, flickerAt: 0.4 },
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

/** The sharp star of a starScale: tip and inner radius (the inner circle) and the edge length, in cm. */
export function starDimensions(starScale) {
  const tipRadius = STAR.tipRadius * starScale;
  const innerRadius = STAR.innerRadius * starScale;
  const halfStep = Math.PI / STAR.points;
  const edgeLength = Math.hypot(tipRadius - innerRadius * Math.cos(halfStep), innerRadius * Math.sin(halfStep));
  return { tipRadius, innerRadius, edgeLength };
}

const edgeSamplesOf = ({ amountCm = 0, waves = 1 } = {}) => STAR.samplesPerPiece * (amountCm === 0 ? 1 : waves);

/**
 * Path samples in the XZ plane, as [x, z], counter-clockwise from the start of the first tip's corner, and per
 * sample its piece (4 per arm: tip corner, edge, inner corner, edge) and its place s (0 to 1) in that piece.
 * Corners have samplesPerPiece samples; straight pieces edgeSamples. tipRounding replaces cornerFraction at the tips.
 */
function buildStarPath(starScale, { tipRounding = STAR.cornerFraction, edgeSamples = STAR.samplesPerPiece } = {}) {
  const { points, firstTipDeg, cornerFraction: innerRounding, samplesPerPiece: n } = STAR;
  const { tipRadius, innerRadius } = starDimensions(starScale);
  const step = 360 / points;
  const tip = (k) => polar(tipRadius, firstTipDeg + k * step);
  const inner = (k) => polar(innerRadius, firstTipDeg + (k + 0.5) * step);

  const path = [];
  const pieces = [];
  const add = (point, piece, s) => {
    path.push(point);
    pieces.push({ piece, s });
  };
  const addCorner = (piece, before, corner, after, f) => {
    const p0 = lerp2(corner, before, f);
    const p2 = lerp2(corner, after, f);
    for (let i = 0; i < n; i++) add(bezier2(p0, corner, p2, i / n), piece, i / n);
  };
  const addEdge = (piece, from, to, fFrom, fTo) => {
    const start = lerp2(from, to, fFrom);
    const end = lerp2(to, from, fTo);
    for (let i = 0; i < edgeSamples; i++) add(lerp2(start, end, i / edgeSamples), piece, i / edgeSamples);
  };

  for (let k = 0; k < points; k++) {
    addCorner(4 * k, inner(k - 1), tip(k), inner(k), tipRounding);
    addEdge(4 * k + 1, tip(k), inner(k), tipRounding, innerRounding);
    addCorner(4 * k + 2, tip(k), inner(k), tip(k + 1), innerRounding);
    addEdge(4 * k + 3, inner(k), tip(k + 1), innerRounding, tipRounding);
  }
  return { path, pieces };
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

/** The star edge of a path sample: each corner is split between its two edges at its middle. */
function segmentOfPiece({ piece, s }) {
  const { points } = STAR;
  const arm = Math.floor(piece / 4);
  const secondHalf = s >= 0.5 ? 1 : 0;
  const edge = [2 * arm - 1 + secondHalf, 2 * arm, 2 * arm + secondHalf, 2 * arm + 1][piece % 4];
  return (edge + 2 * points) % (2 * points);
}

/** Seeded hash in [0, 1): the same bend on every build. */
const hash = (n) => {
  const x = Math.sin(n * 12.9898) * 43758.5453;
  return x - Math.floor(x);
};

/**
 * Hand-bent glass: the offset of a path sample in cm, [in plane along the outward normal, depth]. Only straight
 * pieces move: `waves` waves plus a smaller wave one higher, each sin(pi s) x sin(w pi s) with whole w, so value and
 * slope are zero at the piece's ends and the corners stay as they are. Sign and size differ per piece, tube, axis.
 */
function handBendOffset({ piece, s }, tubeNumber, { amountCm = 0, waves = 1, seed = 0 } = {}) {
  if (amountCm === 0 || piece % 2 === 0) return [0, 0];
  const main = Math.sin(Math.PI * s) * Math.sin(waves * Math.PI * s);
  const extra = Math.sin(Math.PI * s) * Math.sin((waves + 1) * Math.PI * s);
  const along = (axis) => {
    const key = seed * 7919 + tubeNumber * 1009 + piece * 13 + axis * 5;
    const mainSize = (0.5 + 0.5 * hash(key)) * (hash(key + 1) < 0.5 ? -1 : 1);
    const extraSize = 0.4 * (2 * hash(key + 2) - 1);
    return amountCm * (mainSize * main + extraSize * extra);
  };
  return [along(0), along(1)];
}

/**
 * A tube's centre line for the buildMesh options (handBend, tipRounding): ring centres, in-plane outward normals,
 * hand-bend offsets, and each ring's piece.
 */
function tubeCentreLine(tube, starScale, options = {}) {
  const { path, pieces } = buildStarPath(starScale, { tipRounding: options.tipRounding, edgeSamples: edgeSamplesOf(options.handBend) });
  const normals = buildOutwardNormals(path);
  const bends = pieces.map((piece) => handBendOffset(piece, TUBES.indexOf(tube), options.handBend));
  const centres = path.map(([x, z], k) => {
    const shift = tube.offsetN + bends[k][0];
    return [x + normals[k][0] * shift, z + normals[k][1] * shift];
  });
  const bent = bends.some(([inPlane]) => inPlane !== 0);
  return { centres, normals: bent ? buildOutwardNormals(centres) : normals, bends, pieces };
}

/**
 * A tube's closed centre line length (cm) and the arc share of the first segment joint (the middle of the
 * first tip corner, where segment 9 meets segment 0); the joints repeat every 1/10 of the path.
 */
export function centreLineInfo(tubeName, starScale, options) {
  const tube = TUBES.find((t) => t.name === tubeName);
  const { centres } = tubeCentreLine(tube, starScale ?? tube.starScale, options);
  const lengthCm = centres.reduce((sum, c, k) => {
    const next = centres[(k + 1) % centres.length];
    return sum + Math.hypot(next[0] - c[0], next[1] - c[1]);
  }, 0);
  return { lengthCm, firstJointShare: arcShares(centres)[STAR.samplesPerPiece / 2] };
}

/** The tip corner's leg along each edge, in cm. */
export const tipCornerLegCm = (starScale, tipRounding = STAR.cornerFraction) => starDimensions(starScale).edgeLength * tipRounding;

/** Each ring's share of the closed centre line's arc length, starting at 0. */
function arcShares(centres) {
  const lengths = centres.map((c, k) => {
    const next = centres[(k + 1) % centres.length];
    return Math.hypot(next[0] - c[0], next[1] - c[1]);
  });
  const total = lengths.reduce((sum, length) => sum + length, 0);
  let run = 0;
  return lengths.map((length) => {
    const share = run / total;
    run += length;
    return share;
  });
}

/**
 * Positions (build frame), UVs and triangles per material slot, in the OBJ's vertex and face order, with the
 * per-vertex effect data. options.starScale and options.thickness map a tube name to a value that replaces the
 * tube's own; options.thicknessAll multiplies every tube's thickness; options.depth multiplies every tube's
 * offsetY and half depth b (the whole gate's depth); options.handBend = { amountCm, waves, seed }
 * bends the straight pieces; options.tipRounding is the tips' corner share of the edge.
 */
export function buildMesh(options = {}) {
  const sections = MATERIAL_SLOTS.map((material) => ({
    material, positions: [], uvs: [], triangles: [], pathCS: [], flickerAt: [], tubeIndex: [], segment: [], maxBendCm: 0,
  }));
  for (const tube of TUBES) {
    const section = sections.find((s) => s.material === tube.material);
    const base = section.positions.length;
    const tubeIndex = TUBES.filter((t) => t.material === tube.material).indexOf(tube);
    const { centres, normals, bends, pieces } = tubeCentreLine(tube, options.starScale?.[tube.name] ?? tube.starScale, options);
    const shares = arcShares(centres);
    const ringCount = centres.length;
    const thickness = (options.thicknessAll ?? 1) * (options.thickness?.[tube.name] ?? tube.thickness);
    const depth = options.depth ?? 1;
    const [a, b, offsetY] = [tube.a * thickness, tube.b * thickness * depth, tube.offsetY * depth];
    for (let k = 0; k < ringCount; k++) {
      const [nx, nz] = normals[k];
      const [cx, cz] = centres[k];
      const pathAngle = 2 * Math.PI * shares[k];
      section.maxBendCm = Math.max(section.maxBendCm, Math.hypot(...bends[k]));
      for (let j = 0; j < SECTION_POINTS; j++) {
        const angle = (2 * Math.PI * j) / SECTION_POINTS;
        const inPlane = a * Math.cos(angle);
        const position = [cx + nx * inPlane, offsetY + bends[k][1] + b * Math.sin(angle), cz + nz * inPlane];
        section.positions.push(position);
        section.uvs.push([0.5 + position[0] * UV_SCALE, 0.5 - position[2] * UV_SCALE]);
        section.pathCS.push([Math.cos(pathAngle), Math.sin(pathAngle)]);
        section.flickerAt.push(tube.flickerAt);
        section.tubeIndex.push(tubeIndex);
        section.segment.push(segmentOfPiece(pieces[k]));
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

/** The gate's clear opening: the smallest distance of any vertex from the star's centre, in cm. */
export function clearOpeningRadius(sections) {
  let smallest = Infinity;
  for (const section of sections) for (const [x, , z] of section.positions) smallest = Math.min(smallest, Math.hypot(x, z));
  return smallest;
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
