"""
Builds the extra meshes of the Pilot Cat star and prints the two ear transforms:
- /Game/Stellar/Meshes/SM_StellarCatEar, one cat ear.
- /Game/Stellar/Meshes/SM_StellarCatCollar, the collar band, the tag and the lamp.

Run it inside the open editor (Python). It is the source of the meshes: change the values in EAR or COLLAR and run it
again; both meshes are rebuilt in place.

Ear frame: the base is on z = 0 and the ear points up +Z; the width is along Y; the front (the face side) is +X.
Ear UV0.x is the signed distance in cm to the inner ear outline, positive inside; M_Star_CatEar cuts it at 0.
Back-face vertices store NOT_INNER, so only the front shows the inner ear.

Collar frame: the star body centre, so the component needs no offset. The face side is +X.
Collar UV0.x is the part: COLLAR_BAND, COLLAR_TAG or COLLAR_LAMP; M_Star_CatCollar colours each part.
"""
import math

import unreal

STAR_RADIUS = 100.0

# Values from the cat ear tuner, in cm.
EAR = {
    "width": 88.0, "height": 61.0, "tip": 10.0, "base": 2.0, "bulge": 0.1, "smooth": 3,
    "inner_scale": 0.6, "inner_lift": 0.09,
    "back": 49.0, "front_puff": 6.5, "front_cup": 5.0, "tip_round": 1.0,
    "spacing_deg": 37.0, "lean_deg": -4.5, "sink": 16.0,
}
RINGS = 40
SECTION_POINTS = 32  # points on each of the back and the front curve of a section
NOT_INNER = -10.0
EAR_PATH = "/Game/Stellar/Meshes/SM_StellarCatEar"

# The prototype's collar, in cm: a torus around the neck, a rounded tag hanging in front and a flat lamp on the tag.
COLLAR = {
    "height": -42.0, "ring_radius": 91.75, "tube_radius": 6.0,
    "tag_centre": (96.75, 0.0, -59.0), "tag_half_size": (2.5, 11.0, 10.0), "tag_squareness": 0.25,
    "lamp_centre": (99.75, 0.0, -59.0), "lamp_half_size": (1.05, 3.5, 3.5),
}
COLLAR_BAND, COLLAR_TAG, COLLAR_LAMP = 0.0, 1.0, 2.0
COLLAR_PATH = "/Game/Stellar/Meshes/SM_StellarCatCollar"

TEMPLATE_MESH = "/Engine/BasicShapes/Cone"


def fillet(corner, prev_pt, next_pt, radius, samples):
    """Arc of the given radius tangent to the two edges that meet at corner."""
    def unit(a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dy)
        return dx / length, dy / length
    u1, u2 = unit(corner, prev_pt), unit(corner, next_pt)
    half = math.acos(max(-1.0, min(1.0, u1[0] * u2[0] + u1[1] * u2[1]))) / 2.0
    distance = radius / math.tan(half)
    bisector = (u1[0] + u2[0], u1[1] + u2[1])
    length = math.hypot(*bisector)
    reach = radius / math.sin(half)
    centre = (corner[0] + bisector[0] / length * reach, corner[1] + bisector[1] / length * reach)
    start = (corner[0] + u1[0] * distance, corner[1] + u1[1] * distance)
    end = (corner[0] + u2[0] * distance, corner[1] + u2[1] * distance)
    a0 = math.atan2(start[1] - centre[1], start[0] - centre[0])
    a1 = math.atan2(end[1] - centre[1], end[0] - centre[0])
    sweep = (a1 - a0 + math.pi) % (2.0 * math.pi) - math.pi
    return [(centre[0] + radius * math.cos(a0 + sweep * i / samples), centre[1] + radius * math.sin(a0 + sweep * i / samples))
            for i in range(samples + 1)]


def chaikin(points, passes):
    for _ in range(passes):
        smoothed = []
        for i, a in enumerate(points):
            b = points[(i + 1) % len(points)]
            smoothed.append((0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1]))
            smoothed.append((0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1]))
        points = smoothed
    return points


def front_outline(ear, samples=10):
    """Rounded triangle seen from the front, counter-clockwise, base on y = 0 (x = width, y = height)."""
    corners = [(-ear["width"] / 2.0, 0.0), (ear["width"] / 2.0, 0.0), (0.0, ear["height"])]
    radii = [ear["base"], ear["base"], ear["tip"]]
    arcs = [fillet(corners[i], corners[i - 1], corners[(i + 1) % 3], radii[i], samples) for i in range(3)]
    points = []
    for i in range(3):
        points += arcs[i]
        a, b = arcs[i][-1], arcs[(i + 1) % 3][0]
        dx, dy = b[0] - a[0], b[1] - a[1]
        length = math.hypot(dx, dy)
        normal = (dy / length, -dx / length)
        bow = 0.0 if i == 0 else ear["bulge"] * length  # the base stays straight: it sinks into the body
        for k in range(1, samples):
            t = k / samples
            push = bow * math.sin(math.pi * t)
            points.append((a[0] + dx * t + normal[0] * push, a[1] + dy * t + normal[1] * push))
    return chaikin(points, ear["smooth"])


def half_width_at(outline, y):
    """Largest |x| where the outline crosses the horizontal line at height y."""
    widest = 0.0
    for i, a in enumerate(outline):
        b = outline[(i + 1) % len(outline)]
        if (a[1] - y) * (b[1] - y) <= 0.0 and a[1] != b[1]:
            t = (y - a[1]) / (b[1] - a[1])
            widest = max(widest, abs(a[0] + (b[0] - a[0]) * t))
    return widest


def signed_distance(point, polygon):
    """Distance to the polygon outline, positive inside."""
    nearest = float("inf")
    inside = False
    px, py = point
    for i, a in enumerate(polygon):
        b = polygon[i - 1]
        ex, ey = b[0] - a[0], b[1] - a[1]
        t = max(0.0, min(1.0, ((px - a[0]) * ex + (py - a[1]) * ey) / (ex * ex + ey * ey)))
        nearest = min(nearest, math.hypot(px - a[0] - ex * t, py - a[1] - ey * t))
        if (a[1] > py) != (b[1] > py) and px < a[0] + (py - a[1]) * ex / ey:
            inside = not inside
    return nearest if inside else -nearest


def taper(ear, v):
    """Thickness scale along the height: 1 at the base, 0 at the tip."""
    round_tip = math.sqrt(max(0.0, 1.0 - v * v))
    return (ear["tip_round"] * round_tip + (1.0 - ear["tip_round"]) * (1.0 - v)) * (1.0 - 0.25 * v)


def build_points(ear):
    """Rings of crescent sections from the base to the tip, plus the apex and the base centre."""
    outline = front_outline(ear)
    inner = [(x * ear["inner_scale"], y * ear["inner_scale"] + ear["inner_lift"] * ear["height"]) for x, y in outline]
    top = max(y for _, y in outline)
    rings = []
    for i in range(RINGS):
        v = 1.0 - (1.0 - i / RINGS) ** 1.5  # denser rings near the tip, where the shape turns fastest
        height = v * top
        half_width = half_width_at(outline, height)
        thickness = taper(ear, v)
        ring = []
        # Back curve from -Y to +Y, then the front curve back to -Y: clockwise seen from +Z.
        for k in range(SECTION_POINTS + 1):
            across = -math.cos(math.pi * k / SECTION_POINTS)
            s = math.sqrt(max(0.0, 1.0 - across * across))
            depth = -ear["back"] * thickness * s ** 1.3
            y = across * half_width
            # The two edge points are shared with the front curve, so they keep their real distance.
            distance = signed_distance((y, height), inner) if k in (0, SECTION_POINTS) else NOT_INNER
            ring.append(((depth, y, height), distance))
        for k in range(SECTION_POINTS - 1, 0, -1):
            across = -math.cos(math.pi * k / SECTION_POINTS)
            s = math.sqrt(max(0.0, 1.0 - across * across))
            depth = (ear["front_puff"] * s - 2.0 * ear["front_cup"] * s * s) * thickness
            y = across * half_width
            ring.append(((depth, y, height), signed_distance((y, height), inner)))
        rings.append(ring)
    apex = ((0.0, 0.0, top), signed_distance((0.0, top), inner))
    base_centre = ((-ear["back"] * 0.4, 0.0, 0.0), NOT_INNER)
    return rings, apex, base_centre


def ear_geometry(ear):
    """Vertices ((x, y, z), (u, v)) and triangles of one ear; the ring order already gives Unreal's winding."""
    rings, apex, base_centre = build_points(ear)
    vertices = []

    def add(point):
        position, distance = point
        vertices.append((position, (distance, position[2] / ear["height"])))
        return len(vertices) - 1

    ring_ids = [[add(point) for point in ring] for ring in rings]
    apex_id = add(apex)
    base_id = add(base_centre)
    triangles = []
    count = len(ring_ids[0])
    for lower, upper in zip(ring_ids, ring_ids[1:]):
        for k in range(count):
            a, b = lower[k], lower[(k + 1) % count]
            c, d = upper[k], upper[(k + 1) % count]
            triangles += [(a, b, c), (b, d, c)]
    for k in range(count):
        triangles.append((ring_ids[-1][k], ring_ids[-1][(k + 1) % count], apex_id))
        triangles.append((base_id, ring_ids[0][(k + 1) % count], ring_ids[0][k]))
    return vertices, triangles


def signed_power(value, exponent):
    return math.copysign(abs(value) ** exponent, value)


def add_closed_grid(vertices, triangles, rows, part, inside_point):
    """
    Adds a grid of positions (rows of equal length; each row wraps, the first and last rows are the poles or the
    seam) and orients every triangle for Unreal: (b - a) x (c - a) must point towards inside_point(centroid).
    """
    first = len(vertices)
    columns = len(rows[0])
    for row in rows:
        vertices += [(position, (part, 0.0)) for position in row]

    def orient(a, b, c):
        pa, pb, pc = (vertices[i][0] for i in (a, b, c))
        ab = [pb[i] - pa[i] for i in range(3)]
        ac = [pc[i] - pa[i] for i in range(3)]
        normal = (ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2], ab[0] * ac[1] - ab[1] * ac[0])
        if math.hypot(*normal) < 1e-6:
            return  # collapsed at a pole
        centroid = [(pa[i] + pb[i] + pc[i]) / 3.0 for i in range(3)]
        inward = [p - q for p, q in zip(inside_point(centroid), centroid)]
        triangles.append((a, b, c) if sum(n * w for n, w in zip(normal, inward)) > 0.0 else (a, c, b))

    for r in range(len(rows) - 1):
        for k in range(columns):
            a, b = first + r * columns + k, first + r * columns + (k + 1) % columns
            c, d = a + columns, b + columns
            orient(a, b, c)
            orient(b, d, c)


def collar_geometry(collar, around=128, tube=16, latitude=16, longitude=32):
    vertices, triangles = [], []
    centre_z, ring, tube_radius = collar["height"], collar["ring_radius"], collar["tube_radius"]
    band_rows = []
    for j in range(tube + 1):
        # The seam row is duplicated, so its normals do not blend: start it on the inner side, inside the body.
        v = math.pi + 2.0 * math.pi * j / tube
        band_rows.append([((ring + tube_radius * math.cos(v)) * math.cos(2.0 * math.pi * i / around),
                           (ring + tube_radius * math.cos(v)) * math.sin(2.0 * math.pi * i / around),
                           centre_z + tube_radius * math.sin(v)) for i in range(around)])

    def nearest_on_core(point):
        scale = ring / max(math.hypot(point[0], point[1]), 1e-6)
        return (point[0] * scale, point[1] * scale, centre_z)

    add_closed_grid(vertices, triangles, band_rows, COLLAR_BAND, nearest_on_core)

    def superellipsoid(centre, half_size, squareness):
        """Poles on +-Y, so the front face (+X) has no collapsed triangles."""
        rows = []
        for j in range(latitude + 1):
            theta = -math.pi / 2.0 + math.pi * j / latitude
            rows.append([(centre[0] + half_size[0] * signed_power(math.cos(theta), squareness)
                          * signed_power(math.cos(2.0 * math.pi * i / longitude), squareness),
                          centre[1] + half_size[1] * signed_power(math.sin(theta), squareness),
                          centre[2] + half_size[2] * signed_power(math.cos(theta), squareness)
                          * signed_power(math.sin(2.0 * math.pi * i / longitude), squareness)) for i in range(longitude)])
        return rows

    add_closed_grid(vertices, triangles, superellipsoid(collar["tag_centre"], collar["tag_half_size"], collar["tag_squareness"]),
                    COLLAR_TAG, lambda point: collar["tag_centre"])
    add_closed_grid(vertices, triangles, superellipsoid(collar["lamp_centre"], collar["lamp_half_size"], 1.0),
                    COLLAR_LAMP, lambda point: collar["lamp_centre"])
    return vertices, triangles


def write_static_mesh(path, vertices, triangles):
    """Rebuilds the mesh at path in place; a new path starts as a copy of TEMPLATE_MESH, for its asset settings."""
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.duplicate_asset(TEMPLATE_MESH, path)
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    description = mesh.create_static_mesh_description(mesh)
    group = description.create_polygon_group()
    description.set_polygon_group_material_slot_name(group, mesh.static_materials[0].material_slot_name)
    instances = []
    for (x, y, z), (u, v) in vertices:
        vertex = description.create_vertex()
        description.set_vertex_position(vertex, unreal.Vector(x, y, z))
        instance = description.create_vertex_instance(vertex)
        description.set_vertex_instance_uv(instance, unreal.Vector2D(u, v), 0)
        instances.append(instance)
    for a, b, c in triangles:
        description.create_triangle(group, [instances[a], instances[b], instances[c]])

    mesh.build_from_static_mesh_descriptions([description], False, False)
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    settings = subsystem.get_lod_build_settings(mesh, 0)
    settings.set_editor_property("generate_lightmap_u_vs", False)
    settings.set_editor_property("recompute_normals", True)
    settings.set_editor_property("use_full_precision_u_vs", True)
    subsystem.set_lod_build_settings(mesh, 0, settings)
    subsystem.remove_collisions(mesh)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    print("MESH", path, "triangles", description.get_triangle_count(), "bounds", mesh.get_bounding_box())


def print_ear_transforms(ear):
    """Relative to a star body of radius STAR_RADIUS; mesh -Y is the viewer's right when the face looks at the camera."""
    spacing = math.radians(ear["spacing_deg"])
    tilt = ear["spacing_deg"] + ear["lean_deg"]
    reach = STAR_RADIUS - ear["sink"]
    for name, side in (("EarRight", -1.0), ("EarLeft", 1.0)):
        location = unreal.Vector(0.0, side * math.sin(spacing) * reach, math.cos(spacing) * reach)
        up = unreal.Vector(0.0, side * math.sin(math.radians(tilt)), math.cos(math.radians(tilt)))
        rotation = unreal.MathLibrary.make_rot_from_zx(up, unreal.Vector(1.0, 0.0, 0.0))
        print("EAR", name, "location", location, "rotation", rotation, "up", rotation.get_up_vector())


write_static_mesh(EAR_PATH, *ear_geometry(EAR))
write_static_mesh(COLLAR_PATH, *collar_geometry(COLLAR))
print_ear_transforms(EAR)
