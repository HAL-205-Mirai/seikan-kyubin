"""
Splits the Polyfork "Scout Ship" GLB into the five part GLBs that Unreal imports.

The source has one material and stores its colours as per-vertex colours. Each output part gets one named material per
colour (the material name becomes the Unreal material slot name) and keeps the source vertex positions, so a part's
origin is its hinge. The source is flat shaded; the parts get smooth normals where faces meet at a small angle, and
the faces along a bent edge are split into a curved patch, so the shadow follows the same round shape as the shading.
The dish is the exception: its bowl and rim are rebuilt as a surface of revolution (a smooth profile curve turned
round the dish axis), and only its struts and feed ball keep their source faces.

Parts: scout-hull (the landing gear stays in it), scout-wing-left, scout-wing-right, scout-dish-base, scout-dish.
Each part prints its vertex count, its rounded faces, its triangles per material and its bounds in Unreal's frame
in cm.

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
# Faces that meet at up to this angle share a smooth normal; a sharper edge stays hard. The hull's rounded
# sections are polygons whose sides meet at 50 to 60 degrees; its box corners are 80 degrees and more.
SMOOTH_ANGLE_DEG = 62.0
# The dish feed and support retain their authored faceted shape.
FLAT_PARTS = {"scout-dish"}
# Steps along a bent edge when a face becomes a curved patch.
ROUND_SEGMENTS = 6
# An edge is bent when its curve's control points leave the chord by more than this share of the edge length.
BEND_TOLERANCE = 0.02
# A face bends an edge only where its smooth normal leans this far from the face at both ends. Less is a large flat
# face beside a narrow bevel (a wing panel leans 3 to 6 degrees): the shading rounds that, the geometry must not.
MIN_LEAN_DEG = 12.0
# The revolved dish: steps around the axis, and rings from the pole to the rim, per bowl layer.
DISH_AZIMUTH_SEGMENTS = 64
DISH_RADIAL_RINGS = 10
# Source vertices must lie on the revolved surface within this, in metres.
DISH_TOLERANCE = 1e-5
# A strut vertex this close to a source bowl facet is a foot that rests on it; it follows the new surface.
DISH_FOOT_REACH = 0.020
DISH_FOOT_MAX_MOVE = 0.05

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

EXPECTED_SOURCE_TRIANGLES = {"hull": 2786, "wing-r": 220, "wing-l": 220, "dish-yaw": 56, "dish": 136}
EXPECTED_TOTAL_TRIANGLES = 3418

# Source node holding each part's mesh; None is the unnamed child of the root. The source's wing-r is at +X, which
# is the pilot's LEFT after Unreal's import, so the left/right names are swapped on purpose.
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
    triangles = [tuple(indices[i:i + 3]) for i in range(0, len(indices), 3)]
    check(len(triangles) == EXPECTED_SOURCE_TRIANGLES[name],
          "%s has %d triangles, expected %d" % (name, len(triangles), EXPECTED_SOURCE_TRIANGLES[name]))
    return {
        "positions": read_accessor(document, binary, attributes["POSITION"], 3, COMPONENT_FLOAT),
        "normals": read_accessor(document, binary, attributes["NORMAL"], 3, COMPONENT_FLOAT),
        "colours": read_accessor(document, binary, attributes["COLOR_0"], 3, COMPONENT_FLOAT),
        "triangles": triangles,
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

    least_cosine = math.cos(math.radians(0.0 if part_name in FLAT_PARTS else SMOOTH_ANGLE_DEG))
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


def edge_key(a, b):
    return (a, b) if a < b else (b, a)


def edge_curves(mesh, corner_normals):
    """One cubic curve per bent edge (PN triangles, Vlachos 2001): its four control points, from the smaller position
    key to the larger. The inner control points are the chord's third points moved towards the end points' tangent
    planes, both by the smaller of the two leans: an edge whose normal leans at one end only is a bevel that the
    shading draws, and bending it would raise a long flat face into a pillow. Faces that disagree about an edge (a hard
    edge) get the curve that bends most, so a flat cap follows the round side next to it and the two faces still meet.
    A straight edge has no entry."""
    best = {}
    most_cosine = math.cos(math.radians(MIN_LEAN_DEG))
    for face, triangle in enumerate(mesh["triangles"]):
        points = [mesh["positions"][v] for v in triangle]
        face_normal = cross(subtract(points[1], points[0]), subtract(points[2], points[0]))
        area = math.sqrt(dot(face_normal, face_normal))
        if area == 0.0:
            continue
        leans = [dot(face_normal, normal) / area <= most_cosine for normal in corner_normals[face]]
        for a in range(3):
            b = (a + 1) % 3
            key = edge_key(position_key(points[a]), position_key(points[b]))
            if key[0] == key[1] or not (leans[a] and leans[b]):
                continue
            start, end = points[a], points[b]
            start_normal, end_normal = corner_normals[face][a], corner_normals[face][b]
            chord = subtract(end, start)
            start_lean, end_lean = dot(chord, start_normal), -dot(chord, end_normal)
            if start_lean * end_lean <= 0.0:
                continue
            lift = math.copysign(min(abs(start_lean), abs(end_lean)), start_lean)
            bend = 2 * abs(lift)
            if bend <= BEND_TOLERANCE * math.sqrt(dot(chord, chord)) or bend <= best.get(key, (0.0,))[0]:
                continue
            near_start = tuple((2 * start[c] + end[c] - lift * start_normal[c]) / 3 for c in range(3))
            near_end = tuple((2 * end[c] + start[c] - lift * end_normal[c]) / 3 for c in range(3))
            forward = key[0] == position_key(start)
            best[key] = (bend, (start, near_start, near_end, end) if forward else (end, near_end, near_start, start))
    return {key: curve for key, (_, curve) in best.items()}


def curve_points(curve):
    """The curve's points at every step, both ends included."""
    points = []
    for step in range(ROUND_SEGMENTS + 1):
        t = step / ROUND_SEGMENTS
        weights = ((1 - t) ** 3, 3 * (1 - t) ** 2 * t, 3 * (1 - t) * t * t, t ** 3)
        points.append(tuple(sum(weight * control[c] for weight, control in zip(weights, curve)) for c in range(3)))
    return points


def round_face(points, normals, curves, lines):
    """The face as triangles of (position, normal) corners. A face with a bent edge becomes a cubic patch over a grid of
    ROUND_SEGMENTS steps; the grid points on a straight edge are merged into that edge's end points, so a neighbour that
    keeps the single edge still matches. A face with no bent edge stays one triangle."""
    steps = ROUND_SEGMENTS
    keys = [position_key(p) for p in points]
    # Per edge (corner e to corner e + 1): its inner control points and its points, in the face's direction.
    controls, edge_points = [], []
    for a in range(3):
        b = (a + 1) % 3
        key = edge_key(keys[a], keys[b])
        if key in curves:
            forward = keys[a] < keys[b]
            _, near_low, near_high, _ = curves[key]
            controls.append((near_low, near_high) if forward else (near_high, near_low))
            edge_points.append(lines[key] if forward else lines[key][::-1])
        else:
            controls.append((tuple((2 * points[a][c] + points[b][c]) / 3 for c in range(3)),
                             tuple((2 * points[b][c] + points[a][c]) / 3 for c in range(3))))
            edge_points.append(None)
    if all(line is None for line in edge_points):
        return [list(zip(points, normals))]

    rim = [control for pair in controls for control in pair]
    rim_mean = tuple(sum(control[c] for control in rim) / 6 for c in range(3))
    corner_mean = tuple(sum(point[c] for point in points) / 3 for c in range(3))
    centre = tuple(rim_mean[c] + (rim_mean[c] - corner_mean[c]) / 2 for c in range(3))

    def grid_corner(counts):
        """The grid point whose share of corner n is counts[n] / steps, as (identity, position, normal)."""
        if steps in counts:
            corner = counts.index(steps)
            return corner, points[corner], normals[corner]
        position = None
        for edge in range(3):
            a, b = edge, (edge + 1) % 3
            if counts[(edge + 2) % 3] == 0:
                if edge_points[edge] is None:
                    corner = a if counts[a] * 2 > steps else b
                    return corner, points[corner], normals[corner]
                position = edge_points[edge][counts[b]]
        if position is None:
            u, v, w = (count / steps for count in counts)
            terms = ((u ** 3, points[0]), (v ** 3, points[1]), (w ** 3, points[2]),
                     (3 * u * u * v, controls[0][0]), (3 * u * v * v, controls[0][1]),
                     (3 * v * v * w, controls[1][0]), (3 * v * w * w, controls[1][1]),
                     (3 * w * w * u, controls[2][0]), (3 * w * u * u, controls[2][1]),
                     (6 * u * v * w, centre))
            position = tuple(sum(weight * control[c] for weight, control in terms) for c in range(3))
        normal = tuple(sum(counts[n] * normals[n][c] for n in range(3)) for c in range(3))
        length = math.sqrt(dot(normal, normal))
        return counts, position, tuple(c / length for c in normal) if length > 0.0 else normals[0]

    triangles = []
    for i in range(steps):
        for j in range(steps - i):
            k = steps - i - j
            cells = [((i, j, k), (i + 1, j, k - 1), (i, j + 1, k - 1))]
            if k >= 2:
                cells.append(((i + 1, j, k - 1), (i + 1, j + 1, k - 2), (i, j + 1, k - 1)))
            for cell in cells:
                corners = [grid_corner(counts) for counts in cell]
                if len({identity for identity, _, _ in corners}) == 3:
                    triangles.append([(position, normal) for _, position, normal in corners])
    return triangles


def count_open_edges(triangles):
    """Edges, by position, that only one triangle uses."""
    uses = {}
    for corners in triangles:
        keys = [position_key(position) for position in corners]
        for a in range(3):
            if keys[a] != keys[(a + 1) % 3]:
                key = edge_key(keys[a], keys[(a + 1) % 3])
                uses[key] = uses.get(key, 0) + 1
    return [key for key, count in uses.items() if count == 1]


def normalized(vector):
    length = math.sqrt(dot(vector, vector))
    return tuple(c / length for c in vector)


def offset(origin, *terms):
    """The origin moved by each (weight, vector) term."""
    return tuple(origin[c] + sum(weight * vector[c] for weight, vector in terms) for c in range(3))


def colour_index_of(material_name):
    return next(index for index, (_, _, name) in enumerate(COLOURS) if name == material_name)


def frame_coordinates(frame, point):
    """The point as (x, y, h): x and y across the dish axis, h along it from the centre of the outer rings."""
    relative = subtract(point, frame["centre"])
    return dot(relative, frame["u"]), dot(relative, frame["v"]), dot(relative, frame["axis"])


def profile_height(profile, radius):
    c, a, b = profile
    return c + a * radius ** 2 + b * radius ** 4


def profile_slope(profile, radius):
    _, a, b = profile
    return 2 * a * radius + 4 * b * radius ** 3


def fit_profile(radii, heights):
    """The even polynomial h = c + a r^2 + b r^4 through the three (radius, height) points: exact at each point and
    flat at the pole."""
    s1, s2 = radii[1] ** 2, radii[2] ** 2
    d1, d2 = heights[1] - heights[0], heights[2] - heights[0]
    determinant = s1 * s2 * (s2 - s1)
    return heights[0], (d1 * s2 * s2 - d2 * s1 * s1) / determinant, (s1 * d2 - s2 * d1) / determinant


def dish_frame(mesh, by_colour):
    """The source dish's axis, outer ring and the profile of each bowl layer, all read from the source mesh. The axis
    runs through the two bowl poles (the vertices that most bowl faces share), from the back to the feed side."""
    positions = mesh["positions"]

    def points_of(material):
        return {position_key(positions[v]): positions[v]
                for face in by_colour[colour_index_of(material)] for v in mesh["triangles"][face]}

    bowl, rim, feed = points_of("M_Dish"), points_of("M_Panel"), points_of("M_Accent")
    faces_at = {}
    for face in by_colour[colour_index_of("M_Dish")]:
        for key in {position_key(positions[v]) for v in mesh["triangles"][face]}:
            faces_at[key] = faces_at.get(key, 0) + 1
    poles = [bowl[key] for key, count in faces_at.items() if count == max(faces_at.values())]
    check(len(poles) == 2, "scout-dish bowl has %d poles, expected 2" % len(poles))
    axis = normalized(subtract(poles[1], poles[0]))
    feed_centre = tuple(sum(point[c] for point in feed.values()) / len(feed) for c in range(3))
    if dot(subtract(feed_centre, poles[0]), axis) < 0.0:
        axis = tuple(-c for c in axis)

    def across(point, origin):
        relative = subtract(point, origin)
        return offset(relative, (-dot(relative, axis), axis))

    def distance(vector):
        return math.sqrt(dot(vector, vector))

    surface = [point for _, point in sorted({**bowl, **rim}.items())]
    outer = max(distance(across(point, poles[0])) for point in surface)
    ring = [point for point in surface if distance(across(point, poles[0])) > outer - 1e-3]
    centre = tuple(sum(point[c] for point in ring) / len(ring) for c in range(3))
    u = normalized(across(ring[0], centre))
    frame = {"centre": centre, "axis": axis, "u": u, "v": cross(axis, u)}

    samples = sorted((math.hypot(x, y), h) for x, y, h in (frame_coordinates(frame, p) for p in bowl.values()))
    rings = []
    for sample in samples:
        if rings and sample[0] - rings[-1][-1][0] < 1e-3:
            rings[-1].append(sample)
        else:
            rings.append([sample])
    check(len(rings) == 3, "scout-dish bowl has %d ring radii, expected 3 (pole, middle, outer)" % len(rings))
    radii, front_heights, back_heights = [], [], []
    for samples_of_ring in rings:
        ring_radii = [radius for radius, _ in samples_of_ring]
        heights = [height for _, height in samples_of_ring]
        middle = (max(heights) + min(heights)) / 2
        front = [h for h in heights if h > middle]
        back = [h for h in heights if h <= middle]
        check(max(ring_radii) - min(ring_radii) < DISH_TOLERANCE, "scout-dish source ring radius is not constant")
        check(max(front) - min(front) < DISH_TOLERANCE and max(back) - min(back) < DISH_TOLERANCE,
              "scout-dish source ring height is not constant")
        radii.append(sum(ring_radii) / len(ring_radii))
        front_heights.append(sum(front) / len(front))
        back_heights.append(sum(back) / len(back))
    frame["outer_radius"] = radii[2]
    frame["front"] = fit_profile(radii, front_heights)
    frame["back"] = fit_profile(radii, back_heights)

    for point in bowl.values():
        x, y, h = frame_coordinates(frame, point)
        radius = math.hypot(x, y)
        gap = min(abs(h - profile_height(frame[layer], radius)) for layer in ("front", "back"))
        check(gap < DISH_TOLERANCE, "a source bowl vertex of scout-dish is %.6f m off the revolved surface" % gap)
    for point in rim.values():
        x, y, _ = frame_coordinates(frame, point)
        check(abs(math.hypot(x, y) - frame["outer_radius"]) < DISH_TOLERANCE,
              "a source rim vertex of scout-dish is off the outer circle")
    return frame


def surface_point(frame, radius, height, angle):
    """The point at the radius, the height along the axis and the angle around it, and the outward direction there."""
    direction = offset((0.0, 0.0, 0.0), (math.cos(angle), frame["u"]), (math.sin(angle), frame["v"]))
    return offset(frame["centre"], (height, frame["axis"]), (radius, direction)), direction


def revolved_layer(frame, profile, facing):
    """One bowl layer as triangles of (position, normal) corners: a fan at the pole, then quads split in two. facing is
    +1 for the concave front layer and -1 for the convex back layer; the winding follows it."""
    grid = []
    for ring in range(DISH_RADIAL_RINGS + 1):
        radius = frame["outer_radius"] * ring / DISH_RADIAL_RINGS
        row = []
        for step in range(DISH_AZIMUTH_SEGMENTS):
            position, direction = surface_point(
                frame, radius, profile_height(profile, radius), 2 * math.pi * step / DISH_AZIMUTH_SEGMENTS)
            normal = normalized(offset((0.0, 0.0, 0.0), (facing, frame["axis"]),
                                       (-facing * profile_slope(profile, radius), direction)))
            row.append((position, normal))
        grid.append(row)
    triangles = []
    for ring in range(DISH_RADIAL_RINGS):
        for step in range(DISH_AZIMUTH_SEGMENTS):
            following = (step + 1) % DISH_AZIMUTH_SEGMENTS
            a, b, c, d = grid[ring][step], grid[ring + 1][step], grid[ring + 1][following], grid[ring][following]
            for cell in ([a, b, c],) if ring == 0 else ([a, b, c], [a, c, d]):
                triangles.append(cell if facing > 0 else [cell[0], cell[2], cell[1]])
    return triangles


def revolved_rim(frame):
    """The cylinder band between the two outer rings, with radial normals."""
    outer = frame["outer_radius"]
    rings = {"front": [], "back": []}
    for step in range(DISH_AZIMUTH_SEGMENTS):
        for layer, ring in rings.items():
            position, direction = surface_point(
                frame, outer, profile_height(frame[layer], outer), 2 * math.pi * step / DISH_AZIMUTH_SEGMENTS)
            ring.append((position, direction))
    triangles = []
    for step in range(DISH_AZIMUTH_SEGMENTS):
        following = (step + 1) % DISH_AZIMUTH_SEGMENTS
        a, b = rings["back"][step], rings["back"][following]
        c, d = rings["front"][following], rings["front"][step]
        triangles += [[a, b, c], [a, c, d]]
    return triangles


def revolved_dish(frame):
    """The dish's bowl and rim triangles, by material name."""
    bowl = revolved_layer(frame, frame["front"], 1) + revolved_layer(frame, frame["back"], -1)
    rim = revolved_rim(frame)
    check(not count_open_edges([[position for position, _ in corners] for corners in bowl + rim]),
          "the revolved scout-dish has open edges")
    for corners in bowl + rim:
        points = [position for position, _ in corners]
        face_normal = cross(subtract(points[1], points[0]), subtract(points[2], points[0]))
        check(dot(face_normal, face_normal) > 0.0, "the revolved scout-dish has a triangle with no area")
        check(all(dot(face_normal, normal) > 0.0 for _, normal in corners),
              "a revolved scout-dish triangle winds against its normals")
    return {"M_Dish": bowl, "M_Panel": rim}


def lowered_feet(mesh, by_colour, frame):
    """New positions, by position key, for the strut vertices that rest on the source front facets. The new front
    surface lies below those facets, so each foot moves along the axis by the drop and keeps its source clearance."""
    positions = mesh["positions"]
    facets = []
    for face in by_colour[colour_index_of("M_Dish")]:
        corners = [frame_coordinates(frame, positions[v]) for v in mesh["triangles"][face]]
        (x0, y0, _), (x1, y1, _), (x2, y2, _) = corners
        if (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0) > 0.0:
            facets.append(corners)
    moved, drops, seen = {}, [], set()
    for face in by_colour[colour_index_of("M_Engine")]:
        for vertex in mesh["triangles"][face]:
            point = positions[vertex]
            key = position_key(point)
            if key in seen:
                continue
            seen.add(key)
            x, y, h = frame_coordinates(frame, point)
            for (x0, y0, h0), (x1, y1, h1), (x2, y2, h2) in facets:
                area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
                w0 = ((x1 - x) * (y2 - y) - (x2 - x) * (y1 - y)) / area
                w1 = ((x2 - x) * (y0 - y) - (x0 - x) * (y2 - y)) / area
                w2 = 1.0 - w0 - w1
                if min(w0, w1, w2) < -1e-9:
                    continue
                facet_height = w0 * h0 + w1 * h1 + w2 * h2
                if abs(h - facet_height) <= DISH_FOOT_REACH:
                    drop = profile_height(frame["front"], math.hypot(x, y)) - facet_height
                    moved[key] = offset(point, (drop, frame["axis"]))
                    drops.append(abs(drop))
                break
    check(6 <= len(moved) <= 12, "%d scout-dish strut vertices rest on the bowl, expected 6 to 12" % len(moved))
    check(max(drops) < DISH_FOOT_MAX_MOVE, "a scout-dish strut foot moves %.3f m" % max(drops))
    return moved


def dish_triangles(mesh, by_colour, corner_normals):
    """Per colour index, (colour, corners) triangles: the revolved bowl and rim, and the source struts and feed ball
    (flat shaded) with the feet lowered onto the new bowl. Also the number of source faces that were replaced."""
    frame = dish_frame(mesh, by_colour)
    revolved = revolved_dish(frame)
    moved = lowered_feet(mesh, by_colour, frame)
    result, replaced = {}, 0
    for index, faces in by_colour.items():
        material = COLOURS[index][2]
        colour = mesh["colours"][mesh["triangles"][faces[0]][0]]
        if material in revolved:
            result[index] = [(colour, corners) for corners in revolved[material]]
            replaced += len(faces)
            continue
        result[index] = []
        for face in faces:
            triangle = mesh["triangles"][face]
            keys = [position_key(mesh["positions"][v]) for v in triangle]
            points = [moved.get(key, mesh["positions"][v]) for key, v in zip(keys, triangle)]
            normals = corner_normals[face]
            if any(key in moved for key in keys):
                normals = [normalized(cross(subtract(points[1], points[0]), subtract(points[2], points[0])))] * 3
            result[index].append((mesh["colours"][triangle[0]], list(zip(points, normals))))
    return result, replaced


def wing_curves(mesh, by_colour, curves):
    """Only bend edges within a curved panel region, preserving planar faces, stripes and hard joins."""
    adjacent = {}
    normals = {}
    protected_faces = set()
    for colour, faces in by_colour.items():
        for face in faces:
            triangle = mesh["triangles"][face]
            normals[face] = mesh["normals"][triangle[0]]
            keys = [position_key(mesh["positions"][v]) for v in triangle]
            for a, b in zip(keys, keys[1:] + keys[:1]):
                if a != b:
                    adjacent.setdefault(edge_key(a, b), []).append((face, colour))
            if COLOURS[colour][2] == "M_Panel":
                protected_faces.add(face)

    smooth_cosine = math.cos(math.radians(SMOOTH_ANGLE_DEG))
    allowed = set()
    for key, uses in adjacent.items():
        if len(uses) != 2:
            continue
        (a, colour_a), (b, colour_b) = uses
        alignment = dot(normals[a], normals[b])
        if alignment >= 0.99999:
            protected_faces.update((a, b))
        elif key in curves and colour_a == colour_b and alignment >= smooth_cosine:
            allowed.add(key)
    return {key: curve for key, curve in curves.items() if key in allowed
            and all(face not in protected_faces for face, _ in adjacent[key])}


def build_part(part_name, mesh, shift_y):
    """A part with its vertices shifted down by shift_y; triangles are grouped by material in slot order."""
    is_dish = part_name == "scout-dish"
    by_colour = {}
    for face, triangle in enumerate(mesh["triangles"]):
        by_colour.setdefault(triangle_colour_index(mesh, triangle, part_name), []).append(face)
    corner_normals = smooth_corner_normals(mesh, part_name)
    source_open = count_open_edges([[mesh["positions"][v] for v in triangle] for triangle in mesh["triangles"]])
    if is_dish:
        material_triangles, rounded_faces = dish_triangles(mesh, by_colour, corner_normals)
    else:
        curves = edge_curves(mesh, corner_normals)
        if part_name.startswith("scout-wing-"):
            curves = wing_curves(mesh, by_colour, curves)
        lines = {key: curve_points(curve) for key, curve in curves.items()}
        rounded = [round_face([mesh["positions"][v] for v in triangle], corner_normals[face], curves, lines)
                   for face, triangle in enumerate(mesh["triangles"])]
        expected_open = sum(ROUND_SEGMENTS if key in curves else 1 for key in source_open)
        open_now = len(count_open_edges(
            [[position for position, _ in corners] for face in rounded for corners in face]))
        check(open_now == expected_open,
              "%s has %d open edges after rounding, expected %d (a crack)" % (part_name, open_now, expected_open))
        material_triangles = {index: [(mesh["colours"][mesh["triangles"][face][0]], corners)
                                      for face in faces for corners in rounded[face]]
                              for index, faces in by_colour.items()}
        rounded_faces = sum(1 for face in rounded if len(face) > 1)
    remap = {}
    positions, normals, colours = [], [], []
    materials = []
    for index in sorted(by_colour):
        _, rgb, material_name = COLOURS[index]
        if is_dish and material_name == "M_Accent":
            material_name = DISH_ACCENT_MATERIAL
        indices = []
        for colour, corners in material_triangles[index]:
            for position, normal in corners:
                key = (position_key(position), tuple(round(c, 4) for c in normal), index)
                if key not in remap:
                    remap[key] = len(positions)
                    x, y, z = position
                    positions.append((x, y - shift_y, z))
                    normals.append(normal)
                    colours.append(colour)
                indices.append(remap[key])
        materials.append({"name": material_name, "rgb": rgb, "indices": indices})
    return {"name": part_name, "positions": positions, "normals": normals, "colours": colours,
            "materials": materials, "rounded_faces": rounded_faces,
            "source_faces": len(mesh["triangles"]), "open_edges": len(source_open)}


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
    print("  vertices: %d" % len(part["positions"]))
    print("  rounded faces: %d of %d, source open edges: %d" % (
        part["rounded_faces"], part["source_faces"], part["open_edges"]))
    for material in part["materials"]:
        print("  %s: %d" % (material["name"], len(material["indices"]) // 3))
    print("  bounds cm: (%.1f, %.1f, %.1f) .. (%.1f, %.1f, %.1f)" % (*low, *high))


def main():
    if len(sys.argv) != 3:
        fail("usage: python -I Tools/Ship/SplitScoutGlb.py <source.glb> <output dir>")
    document, binary = read_glb(sys.argv[1])
    output_dir = Path(sys.argv[2])
    output_dir.mkdir(parents=True, exist_ok=True)

    meshes = {name: read_mesh(document, binary, name) for name in EXPECTED_SOURCE_TRIANGLES}
    written_triangles = 0
    source_triangles = 0
    for part_name, source_name in PARTS:
        mesh = meshes[source_name]
        part = build_part(part_name, mesh, HULL_ORIGIN_Y if part_name == "scout-hull" else 0.0)
        file_name = part_name + ".glb"
        write_glb(output_dir / file_name, part, document["asset"])
        print_summary(file_name, part)
        written_triangles += sum(len(m["indices"]) // 3 for m in part["materials"])
        source_triangles += len(mesh["triangles"])
    check(source_triangles == EXPECTED_TOTAL_TRIANGLES,
          "read %d triangles, expected %d" % (source_triangles, EXPECTED_TOTAL_TRIANGLES))
    print("total triangles: %d from %d" % (written_triangles, source_triangles))


main()
