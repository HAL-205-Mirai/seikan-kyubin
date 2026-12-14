/**
 * Writes the tuned neon star gate (NeonStarGateMesh.mjs with the `mesh` options of NeonGateLook.json) as a GLB for
 * Unreal: reimport the GLB over /Game/FX/Fx_Boost/NeonStarGateHK/SM_NeonStarGateHK after a change of the options.
 * TEXCOORD_0 is the front planar UV; TEXCOORD_1 pathCS, TEXCOORD_2 (flickerAt, tubeIndex), TEXCOORD_3 centreLine,
 * written as they are (Unreal's glTF import keeps V).
 *
 *   bun Tools/NeonGate/GenerateNeonStarGate.mjs [--out <file.glb>] [--check <file.obj>]
 *
 * --check builds the default mesh (no options) and compares it with an OBJ (vertex order, positions, UVs and
 * triangles); it exits 1 on a difference.
 */
import { readFileSync, writeFileSync } from 'node:fs';
import { MATERIAL_SLOTS, buildMesh, meshOptionsFromLook, toGltfDirection, toGltfPosition, toGltfUv } from './NeonStarGateMesh.mjs';

const DEFAULT_OUT = 'Extras/NeonStarGateHK/SM_NeonStarGateHK.glb';
const LOOK_PATH = new URL('./NeonGateLook.json', import.meta.url);

function writeGlb(sections, outPath) {
  const chunks = [];
  let byteLength = 0;
  const bufferViews = [];
  const accessors = [];
  const addView = (typedArray, target) => {
    const bytes = Buffer.from(typedArray.buffer, typedArray.byteOffset, typedArray.byteLength);
    bufferViews.push({ buffer: 0, byteOffset: byteLength, byteLength: bytes.length, target });
    chunks.push(bytes);
    byteLength += bytes.length;
    return bufferViews.length - 1;
  };
  const addAccessor = (accessor) => accessors.push(accessor) - 1;
  const ARRAY_BUFFER = 34962;
  const ELEMENT_ARRAY_BUFFER = 34963;
  const FLOAT = 5126;
  const UNSIGNED_INT = 5125;

  const primitives = sections.map((section, materialIndex) => {
    const positions = section.positions.map(toGltfPosition);
    const min = [0, 1, 2].map((axis) => Math.min(...positions.map((p) => p[axis])));
    const max = [0, 1, 2].map((axis) => Math.max(...positions.map((p) => p[axis])));
    const count = positions.length;
    const position = addAccessor({
      bufferView: addView(new Float32Array(positions.flat()), ARRAY_BUFFER),
      componentType: FLOAT, count, type: 'VEC3', min, max,
    });
    const normal = addAccessor({
      bufferView: addView(new Float32Array(section.normals.map(toGltfDirection).flat()), ARRAY_BUFFER),
      componentType: FLOAT, count, type: 'VEC3',
    });
    const vec2 = (pairs) => addAccessor({
      bufferView: addView(new Float32Array(pairs.flat()), ARRAY_BUFFER), componentType: FLOAT, count, type: 'VEC2',
    });
    const uv = vec2(section.uvs.map(toGltfUv));
    const pathCS = vec2(section.pathCS);
    const tubeData = vec2(section.flickerAt.map((flickerAt, i) => [flickerAt, section.tubeIndex[i]]));
    const centreLine = vec2(section.centreLine);
    const indices = addAccessor({
      bufferView: addView(new Uint32Array(section.triangles.flat()), ELEMENT_ARRAY_BUFFER),
      componentType: UNSIGNED_INT, count: section.triangles.length * 3, type: 'SCALAR',
    });
    const attributes = { POSITION: position, NORMAL: normal, TEXCOORD_0: uv, TEXCOORD_1: pathCS, TEXCOORD_2: tubeData, TEXCOORD_3: centreLine };
    return { attributes, indices, material: materialIndex };
  });

  const json = {
    asset: { version: '2.0', generator: 'Tools/NeonGate/GenerateNeonStarGate.mjs' },
    scene: 0,
    scenes: [{ nodes: [0] }],
    nodes: [{ name: 'SM_NeonStarGateHK', mesh: 0 }],
    meshes: [{ name: 'SM_NeonStarGateHK', primitives }],
    materials: MATERIAL_SLOTS.map((name) => ({ name })),
    buffers: [{ byteLength }],
    bufferViews,
    accessors,
  };

  const pad = (buffer, fill) => Buffer.concat([buffer, Buffer.alloc((4 - (buffer.length % 4)) % 4, fill)]);
  const jsonChunk = pad(Buffer.from(JSON.stringify(json)), 0x20);
  const binChunk = pad(Buffer.concat(chunks), 0);
  const header = Buffer.alloc(12);
  header.writeUInt32LE(0x46546c67, 0); // "glTF"
  header.writeUInt32LE(2, 4);
  header.writeUInt32LE(12 + 8 + jsonChunk.length + 8 + binChunk.length, 8);
  const chunkHeader = (length, type) => {
    const h = Buffer.alloc(8);
    h.writeUInt32LE(length, 0);
    h.writeUInt32LE(type, 4);
    return h;
  };
  writeFileSync(outPath, Buffer.concat([
    header,
    chunkHeader(jsonChunk.length, 0x4e4f534a), jsonChunk, // "JSON"
    chunkHeader(binChunk.length, 0x004e4942), binChunk, // "BIN\0"
  ]));
}

/** Compares with an OBJ written in the build frame. Returns the list of differences. */
function checkAgainstObj(sections, objPath) {
  const POSITION_TOLERANCE_CM = 0.01;
  const UV_TOLERANCE = 1e-5;
  const objPositions = [];
  const objUvs = [];
  const objFaces = new Map();
  let material = null;
  for (const line of readFileSync(objPath, 'utf8').split('\n')) {
    const parts = line.trim().split(/\s+/);
    if (parts[0] === 'v') objPositions.push(parts.slice(1, 4).map(Number));
    else if (parts[0] === 'vt') objUvs.push(parts.slice(1, 3).map(Number));
    else if (parts[0] === 'usemtl') material = parts[1];
    else if (parts[0] === 'f') {
      if (!objFaces.has(material)) objFaces.set(material, []);
      objFaces.get(material).push(parts.slice(1).map((token) => token.split('/').map(Number)));
    }
  }

  const problems = [];
  const positions = sections.flatMap((s) => s.positions);
  const uvs = sections.flatMap((s) => s.uvs);
  if (positions.length !== objPositions.length) problems.push(`vertex count ${positions.length} != ${objPositions.length}`);
  let maxPosition = 0;
  let maxUv = 0;
  for (let i = 0; i < Math.min(positions.length, objPositions.length); i++) {
    maxPosition = Math.max(maxPosition, ...[0, 1, 2].map((axis) => Math.abs(positions[i][axis] - objPositions[i][axis])));
    maxUv = Math.max(maxUv, ...[0, 1].map((axis) => Math.abs(uvs[i][axis] - objUvs[i][axis])));
  }
  if (maxPosition > POSITION_TOLERANCE_CM) problems.push(`max position error ${maxPosition} cm`);
  if (maxUv > UV_TOLERANCE) problems.push(`max UV error ${maxUv}`);

  const objMaterials = [...objFaces.keys()];
  if (objMaterials.join() !== MATERIAL_SLOTS.join()) problems.push(`materials ${objMaterials} != ${MATERIAL_SLOTS}`);
  let vertexBase = 0;
  for (const section of sections) {
    const faces = objFaces.get(section.material) ?? [];
    if (faces.length !== section.triangles.length) problems.push(`${section.material}: ${section.triangles.length} triangles, OBJ ${faces.length}`);
    const firstMismatch = section.triangles.findIndex((triangle, i) =>
      !faces[i] || triangle.some((vertex, corner) => vertex + vertexBase + 1 !== faces[i][corner][0] || vertex + vertexBase + 1 !== faces[i][corner][1]));
    if (firstMismatch >= 0) problems.push(`${section.material}: triangle ${firstMismatch} differs`);
    vertexBase += section.positions.length;
  }
  console.log(`check: ${positions.length} vertices, max position error ${maxPosition.toExponential(2)} cm, max UV error ${maxUv.toExponential(2)}`);
  return problems;
}

const args = process.argv.slice(2);
const option = (name) => {
  const i = args.indexOf(name);
  return i >= 0 ? args[i + 1] : undefined;
};
const look = JSON.parse(readFileSync(LOOK_PATH, 'utf8'));
const sections = buildMesh(meshOptionsFromLook(look.mesh));
const outPath = option('--out') ?? DEFAULT_OUT;
writeGlb(sections, outPath);
const triangleCount = sections.reduce((sum, s) => sum + s.triangles.length, 0);
console.log(`wrote ${outPath}: ${sections.map((s) => `${s.material} ${s.positions.length} v`).join(', ')}; ${triangleCount} triangles`);

const objPath = option('--check');
if (objPath) {
  const problems = checkAgainstObj(buildMesh(), objPath);
  for (const problem of problems) console.error(`check failed: ${problem}`);
  process.exit(problems.length ? 1 : 0);
}
