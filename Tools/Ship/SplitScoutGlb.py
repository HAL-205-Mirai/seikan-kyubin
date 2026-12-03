"""
Splits the "Scout Ship" GLB (Polyfork's generator script, exported with flat normals) into the five part GLBs that
Unreal imports.

The source has one material and stores its colours as per-vertex colours. Each output part gets one named material per
colour (the material name becomes the Unreal material slot name) and keeps the source vertex positions, so a part's
origin is its hinge. The generator makes every curved surface from facets a few degrees apart and every crisp edge
45 degrees or more, so the parts get smooth normals where faces meet below SMOOTH_ANGLE_DEG and the geometry is not
changed.

Parts: scout-hull (the landing gear stays in it), scout-wing-left, scout-wing-right, scout-dish-base, scout-dish.
Each part prints its vertex count, its open edges, its triangles per material and its bounds in Unreal's frame in cm.

Run: python -I Tools/Ship/SplitScoutGlb.py <source.glb> <output dir>
"""
import json
import math
import struct
import sys
from pathlib import Path

# The existing Unreal hull asset has its origin at the bottom of the hull body and its sockets are measured
# from it, so the landing gear hangs below the origin and the hull is shifted down by this.
HULL_ORIGIN_Y = 0.6938
COLOUR_TOLERANCE = 0.005
ROUGHNESS = 0.85
# Faces that meet at up to this angle share a smooth normal; a sharper edge stays hard.
SMOOTH_ANGLE_DEG = 35.0

# (colour name, linear RGB, material name); the order is the slot order inside a part.
COLOURS = [
    ("hull", (0.0953, 0.2016, 0.3864), "M_Hull"),
    ("hullShade", (0.0513, 0.1144, 0.2462), "M_HullShade"),
    ("panel", (0.6867, 0.7011, 0.7305), "M_Panel"),
    ("engine", (0.0887, 0.0908, 0.1119), "M_Engine"),
    ("vent", (0.0262, 0.0307, 0.0497), "M_Vent"),
    ("accent", (0.4910, 0.0999, 0.0887), "M_Accent"),
    ("dish", (0.7605, 0.7682, 0.7835), "M_Dish"),
    ("glass", (0.0144, 0.0176, 0.0284), "M_CanopyGlass"),
    ("lens", (0.8228, 0.8228, 0.8228), "M_NoseLens"),
    ("thruster", (0.5520, 0.3005, 0.1329), "M_Thruster"),
]
DISH_ACCENT_MATERIAL = "M_FeedBall"

# (part, source node holding its mesh); the hull's mesh is the unnamed child of the root. The source's wing-r is at
# +X, which is the pilot's LEFT after Unreal's import, so the left/right names are swapped on purpose.
PARTS = [
    ("scout-hull", "hull"),
    ("scout-wing-left", "wing-r"),
    ("scout-wing-right", "wing-l"),
    ("scout-dish-base", "dish-yaw"),
    ("scout-dish", "dish"),
]

GLB_MAGIC = 0x46546C67
CHUNK_JSON = 0x4E4F534A
CHUNK_BIN = 0x004E4942
TARGET_ARRAY_BUFFER = 34962
TARGET_ELEMENT_ARRAY_BUFFER = 34963
COMPONENT_FLOAT = 5126
COMPONENT_UNSIGNED_INT = 5125
COMPONENT_FORMATS = {5126: "f", 5125: "I", 5123: "H"}


def fail(message):
    sys.exit("SplitScoutGlb: " + message)


def check(condition, message):
    if not condition:
        fail(message)


def read_glb(path):
    data = Path(path).read_bytes()
    magic, version, length = struct.unpack_from("<III", data, 0)
    check(magic == GLB_MAGIC and version == 2 and length == len(data), "source is not a valid GLB 2.0 file")
    document, binary = None, None
    offset = 12
    while offset < length:
        chunk_length, chunk_type = struct.unpack_from("<II", data, offset)
        body = data[offset + 8:offset + 8 + chunk_length]
        if chunk_type == CHUNK_JSON:
            document = json.loads(body.decode("utf-8"))
        elif chunk_type == CHUNK_BIN:
            binary = body
        offset += 8 + chunk_length
    check(document is not None and binary is not None, "source lacks a JSON or BIN chunk")
    return document, binary


def read_accessor(document, binary, index, component_count, component_type):
    accessor = document["accessors"][index]
    check(accessor["componentType"] == component_type, "accessor %d has an unexpected component type" % index)
    check(accessor["type"] == {1: "SCALAR", 3: "VEC3"}[component_count], "accessor %d has an unexpected type" % index)
    view = document["bufferViews"][accessor["bufferView"]]
    fmt = COMPONENT_FORMATS[component_type]
    packed_stride = component_count * struct.calcsize("<" + fmt)
    check(view.get("byteStride", packed_stride) == packed_stride, "accessor %d is interleaved" % index)
    start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    flat = struct.unpack_from("<%d%s" % (accessor["count"] * component_count, fmt), binary, start)
    return [flat[i:i + component_count] for i in range(0, len(flat), component_count)]


def find_mesh_node(document, name):
    """The mesh node under the node called name; the hull's mesh node is the unnamed child of the root."""
    nodes = document["nodes"]
    if name == "hull":
        parent = next((n for n in nodes if n.get("name") == "scout-ship"), None)
        check(parent is not None, "node scout-ship not found")
        candidates = [nodes[c] for c in parent["children"] if "name" not in nodes[c] and "mesh" in nodes[c]]
    else:
        parent = next((n for n in nodes if n.get("name") == name), None)
        check(parent is not None, "node %s not found" % name)
        candidates = [nodes[c] for c in parent["children"] if "mesh" in nodes[c] and nodes[c].get("name") != "dish"]
    check(len(candidates) == 1, "expected one mesh node under %s, found %d" % (name, len(candidates)))
    node = candidates[0]
    check("translation" not in node and "matrix" not in node, "mesh node under %s is not an identity" % name)
    return node


def read_mesh(document, binary, name):
    mesh = document["meshes"][find_mesh_node(document, name)["mesh"]]
    check(len(mesh["primitives"]) == 1, "mesh of %s has more than one primitive" % name)
    primitive = mesh["primitives"][0]
    check(primitive.get("mode", 4) == 4 and "indices" in primitive, "mesh of %s is not indexed triangles" % name)
    attributes = primitive["attributes"]
    check(all(key in attributes for key in ("POSITION", "NORMAL", "COLOR_0")), "mesh of %s lacks an attribute" % name)
    index_type = document["accessors"][primitive["indices"]]["componentType"]
    indices = [i[0] for i in read_accessor(document, binary, primitive["indices"], 1, index_type)]
    return {
        "positions": read_accessor(document, binary, attributes["POSITION"], 3, COMPONENT_FLOAT),
        "normals": read_accessor(document, binary, attributes["NORMAL"], 3, COMPONENT_FLOAT),
        "colours": read_accessor(document, binary, attributes["COLOR_0"], 3, COMPONENT_FLOAT),
        "triangles": [tuple(indices[i:i + 3]) for i in range(0, len(indices), 3)],
    }


def colour_index(colour, part_name):
    for index, (_, rgb, _) in enumerate(COLOURS):
        if all(abs(colour[c] - rgb[c]) <= COLOUR_TOLERANCE for c in range(3)):
            return index
    fail("unmatched colour %s in %s" % (tuple(round(c, 4) for c in colour), part_name))


def triangle_colour_index(mesh, triangle, part_name):
    found = {colour_index(mesh["colours"][v], part_name) for v in triangle}
    check(len(found) == 1, "a triangle of %s mixes colours" % part_name)
    return found.pop()


def subtract(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def position_key(position):
    return tuple(round(c, 5) for c in position)


def smooth_groups(faces, face_keys, face_normals, least_cosine):
    """Splits the faces around one position into fans: two faces are in one fan when a chain of shared edges, each
    within the smooth angle, joins them. Every smooth edge then has the same normal on both sides."""
    group = {face: face for face in faces}

    def root(face):
        while group[face] != face:
            face = group[face]
        return face

    for index, a in enumerate(faces):
        for b in faces[index + 1:]:
            shares_edge = len(face_keys[a] & face_keys[b]) >= 2
            if shares_edge and dot(face_normals[a], face_normals[b]) >= least_cosine:
                group[root(a)] = root(b)
    return {face: root(face) for face in faces}


def smooth_corner_normals(mesh, part_name):
    """One normal per triangle corner: the faces of the corner's fan (see smooth_groups), weighted by face area
    times corner angle, so a large flat face stays flat beside a small one."""
    face_normals, face_areas, face_keys = [], [], []
    around = {}
    for face, triangle in enumerate(mesh["triangles"]):
        points = [mesh["positions"][v] for v in triangle]
        face_keys.append({position_key(p) for p in points})
        normal = cross(subtract(points[1], points[0]), subtract(points[2], points[0]))
        length = math.sqrt(dot(normal, normal))
        source_normal = mesh["normals"][triangle[0]]
        if length > 0.0:
            normal = tuple(c / length for c in normal)
            check(dot(normal, source_normal) > 0.0, "a triangle of %s winds against its normal" % part_name)
        else:
            normal = source_normal
        face_normals.append(normal)
        face_areas.append(length / 2)
        for corner in range(3):
            to_next = subtract(points[(corner + 1) % 3], points[corner])
            to_previous = subtract(points[(corner + 2) % 3], points[corner])
            lengths = math.sqrt(dot(to_next, to_next) * dot(to_previous, to_previous))
            angle = math.acos(max(-1.0, min(1.0, dot(to_next, to_previous) / lengths))) if lengths > 0.0 else 0.0
            around.setdefault(position_key(points[corner]), []).append((face, angle))

    least_cosine = math.cos(math.radians(SMOOTH_ANGLE_DEG))
    fan_normals = {}
    for key, corners in around.items():
        groups = smooth_groups([face for face, _ in corners], face_keys, face_normals, least_cosine)
        totals = {}
        for face, angle in corners:
            weight = face_areas[face] * angle
            total = totals.get(groups[face], (0.0, 0.0, 0.0))
            totals[groups[face]] = tuple(total[c] + face_normals[face][c] * weight for c in range(3))
        for face, _ in corners:
            total = totals[groups[face]]
            length = math.sqrt(dot(total, total))
            fan_normals[(key, face)] = tuple(c / length for c in total) if length > 0.0 else face_normals[face]
    return [[fan_normals[(position_key(mesh["positions"][vertex]), face)] for vertex in triangle]
            for face, triangle in enumerate(mesh["triangles"])]


def count_open_edges(mesh):
    """Edges, by position, that only one triangle uses."""
    uses = {}
    for triangle in mesh["triangles"]:
        keys = [position_key(mesh["positions"][v]) for v in triangle]
        for a in range(3):
            b = (a + 1) % 3
            if keys[a] != keys[b]:
                key = (keys[a], keys[b]) if keys[a] < keys[b] else (keys[b], keys[a])
                uses[key] = uses.get(key, 0) + 1
    return sum(1 for count in uses.values() if count == 1)


def build_part(part_name, mesh, shift_y):
    """A part with its vertices shifted down by shift_y; triangles are grouped by material in slot order."""
    by_colour = {}
    for face, triangle in enumerate(mesh["triangles"]):
        by_colour.setdefault(triangle_colour_index(mesh, triangle, part_name), []).append(face)
    corner_normals = smooth_corner_normals(mesh, part_name)
    remap = {}
    positions, normals, colours = [], [], []
    materials = []
    for index in sorted(by_colour):
        _, rgb, material_name = COLOURS[index]
        if part_name == "scout-dish" and material_name == "M_Accent":
            material_name = DISH_ACCENT_MATERIAL
        indices = []
        for face in by_colour[index]:
            for vertex, normal in zip(mesh["triangles"][face], corner_normals[face]):
                position = mesh["positions"][vertex]
                key = (position_key(position), tuple(round(c, 4) for c in normal), index)
                if key not in remap:
                    remap[key] = len(positions)
                    x, y, z = position
                    positions.append((x, y - shift_y, z))
                    normals.append(normal)
                    colours.append(mesh["colours"][vertex])
                indices.append(remap[key])
        materials.append({"name": material_name, "rgb": rgb, "indices": indices})
    return {"name": part_name, "positions": positions, "normals": normals, "colours": colours,
            "materials": materials, "open_edges": count_open_edges(mesh)}


def pad(data, fill):
    return data + fill * (-len(data) % 4)


def write_glb(path, part, source_asset):
    binary = bytearray()
    views, accessors = [], []

    def add_view(data, target):
        views.append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(data), "target": target})
        binary.extend(data)
        return len(views) - 1

    def add_accessor(view, component_type, count, accessor_type, **extra):
        accessors.append({"bufferView": view, "componentType": component_type, "count": count,
                          "type": accessor_type, **extra})
        return len(accessors) - 1

    count = len(part["positions"])
    columns = list(zip(*part["positions"]))
    position_accessor = add_accessor(
        add_view(struct.pack("<%df" % (count * 3), *[v for p in part["positions"] for v in p]), TARGET_ARRAY_BUFFER),
        COMPONENT_FLOAT, count, "VEC3", min=[min(c) for c in columns], max=[max(c) for c in columns])
    normal_accessor = add_accessor(
        add_view(struct.pack("<%df" % (count * 3), *[v for n in part["normals"] for v in n]), TARGET_ARRAY_BUFFER),
        COMPONENT_FLOAT, count, "VEC3")
    colour_accessor = add_accessor(
        add_view(struct.pack("<%df" % (count * 3), *[v for c in part["colours"] for v in c]), TARGET_ARRAY_BUFFER),
        COMPONENT_FLOAT, count, "VEC3")

    primitives, materials = [], []
    for slot, material in enumerate(part["materials"]):
        indices = material["indices"]
        index_accessor = add_accessor(
            add_view(struct.pack("<%dI" % len(indices), *indices), TARGET_ELEMENT_ARRAY_BUFFER),
            COMPONENT_UNSIGNED_INT, len(indices), "SCALAR")
        primitives.append({"attributes": {"POSITION": position_accessor, "NORMAL": normal_accessor,
                                          "COLOR_0": colour_accessor},
                           "indices": index_accessor, "material": slot, "mode": 4})
        materials.append({"name": material["name"], "pbrMetallicRoughness": {
            "baseColorFactor": [*material["rgb"], 1.0], "metallicFactor": 0, "roughnessFactor": ROUGHNESS}})

    asset = {"version": "2.0", "generator": "SplitScoutGlb.py"}
    for key in ("copyright", "extras"):
        if key in source_asset:
            asset[key] = source_asset[key]
    document = {
        "asset": asset,
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": part["name"], "mesh": 0}],
        "meshes": [{"name": part["name"], "primitives": primitives}],
        "materials": materials,
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(binary)}],
    }
    json_chunk = pad(json.dumps(document, separators=(",", ":")).encode("utf-8"), b" ")
    bin_chunk = pad(bytes(binary), b"\0")
    total = 12 + 8 + len(json_chunk) + 8 + len(bin_chunk)
    Path(path).write_bytes(
        struct.pack("<III", GLB_MAGIC, 2, total)
        + struct.pack("<II", len(json_chunk), CHUNK_JSON) + json_chunk
        + struct.pack("<II", len(bin_chunk), CHUNK_BIN) + bin_chunk)


def print_summary(file_name, part):
    columns = list(zip(*part["positions"]))
    # Unreal's frame in cm is (x, z, y) of the glTF coordinates times 100.
    low = [min(columns[axis]) * 100 for axis in (0, 2, 1)]
    high = [max(columns[axis]) * 100 for axis in (0, 2, 1)]
    print(file_name)
    print("  vertices: %d, open edges: %d" % (len(part["positions"]), part["open_edges"]))
    for material in part["materials"]:
        print("  %s: %d" % (material["name"], len(material["indices"]) // 3))
    print("  bounds cm: (%.1f, %.1f, %.1f) .. (%.1f, %.1f, %.1f)" % (*low, *high))


def main():
    if len(sys.argv) != 3:
        fail("usage: python -I Tools/Ship/SplitScoutGlb.py <source.glb> <output dir>")
    document, binary = read_glb(sys.argv[1])
    output_dir = Path(sys.argv[2])
    output_dir.mkdir(parents=True, exist_ok=True)

    total_triangles = 0
    for part_name, source_name in PARTS:
        part = build_part(part_name, read_mesh(document, binary, source_name),
                          HULL_ORIGIN_Y if part_name == "scout-hull" else 0.0)
        file_name = part_name + ".glb"
        write_glb(output_dir / file_name, part, document["asset"])
        print_summary(file_name, part)
        total_triangles += sum(len(m["indices"]) // 3 for m in part["materials"])
    print("total triangles: %d" % total_triangles)


main()
