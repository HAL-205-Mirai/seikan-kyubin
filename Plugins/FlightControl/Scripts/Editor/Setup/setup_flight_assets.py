"""Creates the flight's input, tuning, sample ship and test-map assets under /FlightControl.

Creates the ship's input actions and IMC_Flight (the web prototype's layout: the left stick's X and A/D turn, Y and
W/S pitch, RT or A thrust, A with the trigger pulled for the afterburner, under the Flight_ rebindable names) in
/FlightControl/Input; creates
DA_FlightControlTuning_Default with the code defaults and a 0.5 m ground clearance for the sample hull; creates
SM_FlightSampleHull, an elongated octahedron (375 x 250 x 100 cm, flat shaded, nose +X, one convex collision
element); creates BP_FlightSampleShip wired to the hull, the tuning and the input assets; creates
BP_FlightTestGameMode, whose default pawn is the sample ship; and creates L_FlightTest from the engine's Basic
template (/Engine/Maps/Templates/Template_Default): its sky and lighting actors are kept as the template has them,
its floor is deleted, its PlayerStart is moved 30 m up facing +X, and five planet spheres are added as references.
Idempotent: existing assets are reused and their settings and mappings reset, and the map is recreated from the
template. Runs on the next Slate post-tick (creating assets or editing levels inside the Python commandlet's call
stack can crash UE 5.7) and writes FLIGHT_RESULT, or Saved/FlightSetup/setup_result.json, with read-back values.
With FLIGHT_QUIT_WHEN_DONE=1 it quits the editor once the result is written.
"""
import builtins
import json
import os
import traceback

import unreal

unreal.EditorPythonScripting.set_keep_python_script_alive(True)  # the deferred work runs after the script returns

CONTENT_DIR = "/FlightControl"
INPUT_DIR = f"{CONTENT_DIR}/Input"
TUNING_DIR = f"{CONTENT_DIR}/Tuning"
SHIP_DIR = f"{CONTENT_DIR}/Ship"
GAME_DIR = f"{CONTENT_DIR}/Game"
MAPS_DIR = f"{CONTENT_DIR}/Maps"
TUNING_NAME = "DA_FlightControlTuning_Default"
SHIP_NAME = "BP_FlightSampleShip"
MODE_NAME = "BP_FlightTestGameMode"
HULL_NAME = "SM_FlightSampleHull"
MAP_NAME = "L_FlightTest"
HULL_PATH = f"{SHIP_DIR}/{HULL_NAME}"
MAP_PATH = f"{MAPS_DIR}/{MAP_NAME}"
SPHERE = "/Engine/BasicShapes/Sphere.Sphere"
BASIC_MATERIAL = "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"
TEMPLATE_MAP = "/Engine/Maps/Templates/Template_Default"
FLOOR_MESH = "/Engine/MapTemplates/SM_Template_Map_Floor.SM_Template_Map_Floor"
SKY_SPHERE_MESH = "/Engine/EngineSky/SM_SkySphere.SM_SkySphere"
RESULT = os.environ.get("FLIGHT_RESULT") or os.path.join(
    unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
    "FlightSetup", "setup_result.json")

# The sample hull, cm: two square-based pyramids joined at a rhombic waist, the long front pyramid the nose (+X).
# Every design vertex is shifted -0.3125 m along X so the volume centroid, (2.5 - 1.25) / 4 m in design
# coordinates, sits on the pivot. Each face gets its own three vertices (24 vertex instances): the build derives the
# vertex normals from the smooth-edge groups, so split vertices are what make the eight faces flat shaded.
HULL_NOSE = (218.75, 0.0, 0.0)
HULL_TAIL = (-156.25, 0.0, 0.0)
HULL_WAIST = ((-31.25, 125.0, 0.0), (-31.25, 0.0, 50.0), (-31.25, -125.0, 0.0), (-31.25, 0.0, -50.0))
HULL_FACES = (
    (HULL_NOSE, HULL_WAIST[0], HULL_WAIST[1]), (HULL_NOSE, HULL_WAIST[1], HULL_WAIST[2]),
    (HULL_NOSE, HULL_WAIST[2], HULL_WAIST[3]), (HULL_NOSE, HULL_WAIST[3], HULL_WAIST[0]),
    (HULL_TAIL, HULL_WAIST[1], HULL_WAIST[0]), (HULL_TAIL, HULL_WAIST[2], HULL_WAIST[1]),
    (HULL_TAIL, HULL_WAIST[3], HULL_WAIST[2]), (HULL_TAIL, HULL_WAIST[0], HULL_WAIST[3]),
)
HULL_MIN = (-156.25, -125.0, -50.0)
HULL_MAX = (218.75, 125.0, 50.0)
HULL_CONVEX_VERTICES = 6
HULL_HULL_PRECISION = 100000  # the mesh editor's default voxel count

# The sample ship keeps its hull's size in the mesh, so the root stays unscaled.
SHIP_SCALE = (1.0, 1.0, 1.0)

# The test map: the template's sky and lighting, no floor, a start 30 m up facing +X, and five planet spheres.
# The engine sphere is 1 m across at scale 1, so a planet of radius r m is scaled by 2 * r.
PLAYER_START = (0.0, 0.0, 3000.0)
PLANETS = [
    ("Planet_1", (1500.0, 300.0, 250.0), 200.0),
    ("Planet_2", (3500.0, 2500.0, 700.0), 600.0),
    ("Planet_3", (-2000.0, 2000.0, 450.0), 400.0),
    ("Planet_4", (5000.0, -3000.0, 1000.0), 900.0),
    ("Planet_5", (-1800.0, -1500.0, 200.0), 150.0),
]
TEMPLATE_CLASSES = ("DirectionalLight", "SkyLight", "SkyAtmosphere", "VolumetricCloud", "ExponentialHeightFog")
AGGREGATE_PROPERTIES = ("convex_elems", "sphere_elems", "box_elems", "sphyl_elems", "tapered_capsule_elems")

VT = unreal.InputActionValueType
# FFlightInputActions field -> (asset name, value type, cumulative). The axes accumulate so opposite keys cancel.
ACTIONS = {
    "pitch": ("IA_FlightPitch", VT.AXIS1D, True),
    "turn": ("IA_FlightTurn", VT.AXIS1D, True),
    "throttle": ("IA_FlightThrottle", VT.AXIS1D, True),
    "thrust_button": ("IA_FlightThrustButton", VT.BOOLEAN, False),
    "afterburner": ("IA_FlightAfterburner", VT.BOOLEAN, False),
    "auto_level": ("IA_FlightAutoLevel", VT.BOOLEAN, False),
    "free_look": ("IA_FlightFreeLook", VT.BOOLEAN, False),
    "look": ("IA_FlightLook", VT.AXIS2D, False),
    "look_stick": ("IA_FlightLookStick", VT.AXIS2D, False),
}

# (action field, key, negate (True: every axis, "Y": Y only), player-mappable name or None for a fixed axis,
# chorded action field or None). The engine reports the right stick's Y as + down (the left stick's as + up), so
# "Y" makes pushing it up +Y.
FLIGHT_MAPPINGS = [
    # Gamepad
    ("pitch", "Gamepad_LeftY", True, None, None),          # stick pushed forward = nose down
    ("turn", "Gamepad_LeftX", False, None, None),
    ("throttle", "Gamepad_RightTriggerAxis", False, "Flight_Thrust_Pad", None),
    # The prototype's A button: full thrust on its own, the afterburner with the trigger pulled.
    ("thrust_button", "Gamepad_FaceButton_Bottom", False, "Flight_ThrustButton_Pad", None),
    ("afterburner", "Gamepad_FaceButton_Bottom", False, "Flight_Afterburner_Pad", "throttle"),
    ("auto_level", "Gamepad_FaceButton_Top", False, "Flight_AutoLevel_Pad", None),
    ("look_stick", "Gamepad_Right2D", "Y", None, None),
    # Keyboard / mouse
    ("pitch", "S", False, "Flight_PitchUp_KBM", None),
    ("pitch", "W", True, "Flight_PitchDown_KBM", None),
    ("turn", "D", False, "Flight_TurnRight_KBM", None),
    ("turn", "A", True, "Flight_TurnLeft_KBM", None),
    ("throttle", "LeftShift", False, "Flight_Thrust_KBM", None),
    ("afterburner", "SpaceBar", False, "Flight_Afterburner_KBM", None),
    ("auto_level", "R", False, "Flight_AutoLevel_KBM", None),
    ("free_look", "RightMouseButton", False, "Flight_FreeLook_KBM", None),
    ("look", "Mouse2D", False, None, None),
]


def _load_or_create(name, asset_class, factory, directory):
    path = f"{directory}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    unreal.EditorAssetLibrary.make_directory(directory)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, directory, asset_class, factory)
    if asset is None:
        raise RuntimeError(f"could not create {path}")
    return asset


def _blueprint(name, parent_class, directory):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    blueprint = _load_or_create(name, unreal.Blueprint, factory, directory)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return blueprint


def _key(name):
    key = unreal.Key()
    key.set_editor_property("key_name", name)
    return key


def _mapping(context, action, key_name, negate, mapping_name=None, chord_action=None):
    modifiers = []
    if negate == "Y":
        # A Scalar of (1, -1, 1): Negate's per-axis switches are EditInstanceOnly, which Python cannot set here.
        modifier = unreal.new_object(unreal.InputModifierScalar, outer=context)
        modifier.set_editor_property("scalar", unreal.Vector(1.0, -1.0, 1.0))
        modifiers.append(modifier)
    elif negate:
        modifiers.append(unreal.new_object(unreal.InputModifierNegate, outer=context))
    mapping = unreal.EnhancedActionKeyMapping()
    mapping.set_editor_property("action", action)
    mapping.set_editor_property("key", _key(key_name))
    mapping.set_editor_property("modifiers", modifiers)
    if chord_action:
        # The mapping fires only while the chorded action is held (A with the right trigger pulled).
        # ChordAction is EditInstanceOnly, and UE's Python property access refuses it while the trigger sits
        # inside an asset; set it transient first, then move the trigger under the context, which also makes it
        # a subobject the mapping saves inline.
        trigger = unreal.new_object(unreal.InputTriggerChordAction)
        trigger.set_editor_property("chord_action", chord_action)
        name = f"Chord_{chord_action.get_name()}"
        suffix = 0
        while unreal.find_object(context, name):
            suffix += 1
            name = f"Chord_{chord_action.get_name()}_{suffix}"
        if not trigger.rename(name, context):
            raise RuntimeError(f"could not move the chord trigger for {key_name} under {context.get_path_name()}")
        mapping.set_editor_property("triggers", [trigger])
    if mapping_name:
        # Its own player-mappable name makes this one mapping rebindable through Enhanced Input user settings.
        settings = unreal.new_object(unreal.PlayerMappableKeySettings, outer=context)
        settings.set_editor_property("name", mapping_name)
        settings.set_editor_property("display_name", unreal.Text(mapping_name))
        settings.set_editor_property("display_category", unreal.Text("Flight"))
        mapping.set_editor_property("setting_behavior", unreal.PlayerMappableKeySettingBehaviors.OVERRIDE_SETTINGS)
        mapping.set_editor_property("player_mappable_key_settings", settings)
    return mapping


def _make_actions():
    actions = {}
    for field, (name, value_type, cumulative) in ACTIONS.items():
        action = _load_or_create(name, unreal.InputAction, unreal.InputAction_Factory(), INPUT_DIR)
        action.set_editor_property("value_type", value_type)
        action.set_editor_property("accumulation_behavior",
                                   unreal.InputActionAccumulationBehavior.CUMULATIVE if cumulative
                                   else unreal.InputActionAccumulationBehavior.TAKE_HIGHEST_ABSOLUTE_VALUE)
        actions[field] = action
    return actions


def _make_context(actions):
    context = _load_or_create("IMC_Flight", unreal.InputMappingContext, unreal.InputMappingContext_Factory(),
                              INPUT_DIR)
    data = context.get_editor_property("default_key_mappings")
    data.set_editor_property("mappings", [_mapping(context, actions[field], key, negate, name,
                                                   actions[chord] if chord else None)
                                          for field, key, negate, name, chord in FLIGHT_MAPPINGS])
    context.set_editor_property("default_key_mappings", data)
    return context


def _make_tuning():
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.FlightControlTuning)
    tuning = _load_or_create(TUNING_NAME, unreal.FlightControlTuning, factory, TUNING_DIR)
    body = tuning.get_editor_property("body")
    body.set_editor_property("ground_clearance", 0.5)  # the sample hull is 1 m tall, its origin at the centre
    tuning.set_editor_property("body", body)
    return tuning


def _sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def _face_normal(face):
    # UE's triangle normal is Cross(P2 - P0, P1 - P0) (StaticMeshOperations): the left-handed coordinate system
    # reverses the usual counter-clockwise cross product.
    return _cross(_sub(face[2], face[0]), _sub(face[1], face[0]))


def _face_centre(face):
    return tuple(sum(vertex[i] for vertex in face) / 3.0 for i in range(3))


def _outward(face):
    """True when the face's winding gives a normal pointing away from the pivot (the volume centroid)."""
    return _dot(_face_normal(face), _face_centre(face)) > 0.0


def _oriented(face):
    return face if _outward(face) else (face[0], face[2], face[1])


def _make_hull():
    # No factory: the engine has none for a static mesh created from a mesh description, and CreateAsset accepts a
    # class alone.
    mesh = _load_or_create(HULL_NAME, unreal.StaticMesh, None, SHIP_DIR)
    material = unreal.load_asset(BASIC_MATERIAL)
    # One material slot, rebuilt from scratch so a rerun does not stack a second one. add_material names the slot
    # after the material, which also fills ImportedMaterialSlotName (read-only to Python) for the build's lookup.
    mesh.set_editor_property("static_materials", [])
    slot = mesh.add_material(material)
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)

    description = unreal.StaticMesh.create_static_mesh_description(mesh)
    description.empty()
    group = description.create_polygon_group()
    description.set_polygon_group_material_slot_name(group, slot)
    for face in HULL_FACES:
        face = _oriented(face)  # do not trust the design winding: every normal must point outward
        vertices = []
        for position in face:
            vertex = description.create_vertex()
            description.set_vertex_position(vertex, unreal.Vector(*position))
            vertices.append(vertex)
        instances = [description.create_vertex_instance(vertex) for vertex in vertices]
        for instance, position in zip(instances, face):
            # Planar projection along X: non-degenerate on every face (each spans both Y and Z).
            description.set_vertex_instance_uv(
                instance, unreal.Vector2D((position[1] + 125.0) / 250.0, (position[2] + 50.0) / 100.0), 0)
        description.create_triangle(group, instances)

    # The slow build derives the vertex normals (with every face's vertices split, they come out flat); the fast
    # one would copy the description's zero normals.
    mesh.build_from_static_mesh_descriptions([description], False, False)
    mesh.get_num_lods()  # GetNumLODs reads the render data, which waits for the async build

    collisions = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if not collisions.set_convex_decomposition_collisions(mesh, 1, HULL_CONVEX_VERTICES, HULL_HULL_PRECISION):
        raise RuntimeError(f"could not build the convex collision of {HULL_PATH}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(mesh, False):
        raise RuntimeError(f"could not save {HULL_PATH}")
    return mesh


def _make_ship(actions, context, tuning, hull):
    ship_bp = _blueprint(SHIP_NAME, unreal.FlightShipPawn, SHIP_DIR)
    ship_cdo = unreal.get_default_object(ship_bp.generated_class())
    ship_cdo.set_editor_property("body_mesh", hull)
    ship_cdo.set_editor_property("tuning", tuning)
    wiring = unreal.FlightInputActions()
    for field, action in actions.items():
        wiring.set_editor_property(field, action)
    wiring.set_editor_property("context", context)
    ship_cdo.set_editor_property("input_actions", wiring)
    body = ship_cdo.get_editor_property("body")
    body.set_editor_property("relative_scale3d", unreal.Vector(*SHIP_SCALE))  # the hull is sized in its mesh
    # Compile after setting: instances only copy CDO values that differ from the native parent at compile time.
    unreal.BlueprintEditorLibrary.compile_blueprint(ship_bp)
    return ship_bp


def _make_mode(ship_bp):
    mode_bp = _blueprint(MODE_NAME, unreal.GameModeBase, GAME_DIR)
    mode_cdo = unreal.get_default_object(mode_bp.generated_class())
    mode_cdo.set_editor_property("default_pawn_class", ship_bp.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(mode_bp)
    return mode_bp


def _spawn_actor(actors, actor_class, label, location, rotation=(0.0, 0.0, 0.0)):
    actor = actors.spawn_actor_from_class(actor_class, unreal.Vector(*location), unreal.Rotator(*rotation))
    if actor is None:
        raise RuntimeError(f"could not spawn {label}")
    actor.set_actor_label(label)
    return actor


def _static_mesh_component(actor):
    return actor.get_component_by_class(unreal.StaticMeshComponent)


def _actor_mesh_path(actor):
    component = _static_mesh_component(actor)
    mesh = component.get_editor_property("static_mesh") if component else None
    return mesh.get_path_name() if mesh else None


def _make_map(mode_bp):
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        # NewLevelFromTemplate cannot overwrite an asset, and the map cannot be deleted while it is the open one:
        # open the template first, which closes the old map without saving it.
        if not levels.load_level(TEMPLATE_MAP):
            raise RuntimeError(f"could not close {MAP_PATH} before replacing it")
        if not unreal.EditorAssetLibrary.delete_asset(MAP_PATH):
            raise RuntimeError(f"could not delete {MAP_PATH}")
    unreal.EditorAssetLibrary.make_directory(MAPS_DIR)
    if not levels.new_level_from_template(MAP_PATH, TEMPLATE_MAP):
        raise RuntimeError(f"could not create {MAP_PATH} from {TEMPLATE_MAP}")

    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in actors.get_all_level_actors():
        # The template's floor is the map's only ground; the planets are the only references in the sky.
        if isinstance(actor, unreal.StaticMeshActor) and _actor_mesh_path(actor) == FLOOR_MESH:
            actors.destroy_actor(actor)

    starts = [actor for actor in actors.get_all_level_actors() if isinstance(actor, unreal.PlayerStart)]
    if not starts:
        raise RuntimeError(f"{MAP_PATH} has no PlayerStart")
    starts[0].set_actor_location(unreal.Vector(*PLAYER_START), False, False)
    starts[0].set_actor_rotation(unreal.Rotator(0.0, 0.0, 0.0), False)
    for extra in starts[1:]:
        actors.destroy_actor(extra)

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_bp.generated_class())
    sphere = unreal.load_asset(SPHERE)
    material = unreal.load_asset(BASIC_MATERIAL)
    for label, centre, radius in PLANETS:
        actor = _spawn_actor(actors, unreal.StaticMeshActor, label, tuple(value * 100.0 for value in centre))
        component = _static_mesh_component(actor)
        component.set_mobility(unreal.ComponentMobility.STATIC)
        component.set_static_mesh(sphere)
        component.set_material(0, material)
        actor.set_actor_scale3d(unreal.Vector(*(2.0 * radius,) * 3))
    return world, bool(levels.save_current_level())


def _path(obj):
    return obj.get_path_name() if obj else None


def _scale(vector):
    return [round(float(vector.x), 6), round(float(vector.y), 6), round(float(vector.z), 6)]


def _rotation(rotator):
    return [round(float(rotator.roll), 6), round(float(rotator.pitch), 6), round(float(rotator.yaw), 6)]


def _near(a, b, tolerance=0.5):
    return all(abs(x - y) <= tolerance for x, y in zip(a, b))


def _mapping_name(mapping):
    settings = mapping.get_editor_property("player_mappable_key_settings")
    return str(settings.get_editor_property("name")) if settings else None


def _chord_name(mapping):
    for trigger in mapping.get_editor_property("triggers"):
        if isinstance(trigger, unreal.InputTriggerChordAction):
            chord = trigger.get_editor_property("chord_action")
            return chord.get_name() if chord else None
    return None


def _mapping_row(mapping):
    row = (f"{mapping.get_editor_property('action').get_name()} "
           f"{mapping.get_editor_property('key').get_editor_property('key_name')}")
    name = _mapping_name(mapping)
    if name:
        row += f" as {name}"
    chord = _chord_name(mapping)
    if chord:
        row += f" chord {chord}"
    return row


def _mappings_readback(name):
    mappings = unreal.load_asset(f"{INPUT_DIR}/{name}").get_editor_property(
        "default_key_mappings").get_editor_property("mappings")
    return [_mapping_row(mapping) for mapping in mappings]


def _ship_readback():
    ship_cdo = unreal.get_default_object(unreal.load_asset(f"{SHIP_DIR}/{SHIP_NAME}").generated_class())
    wiring = ship_cdo.get_editor_property("input_actions")
    tuning = unreal.load_asset(f"{TUNING_DIR}/{TUNING_NAME}")
    return {
        "body_mesh": _path(ship_cdo.get_editor_property("body_mesh")),
        "root_scale": _scale(ship_cdo.get_editor_property("body").get_editor_property("relative_scale3d")),
        "tuning": _path(ship_cdo.get_editor_property("tuning")),
        "input_actions_complete": all(wiring.get_editor_property(field) for field in list(ACTIONS) + ["context"]),
        "tuning_ground_clearance": tuning.get_editor_property("body").get_editor_property("ground_clearance"),
    }


def _hull_readback():
    # Read the asset through the static mesh and its body setup, not through a mesh description: a description
    # taken from a built mesh and queried from Python has crashed UE 5.7.
    mesh = unreal.load_asset(HULL_PATH)
    body_setup = mesh.get_editor_property("body_setup")
    aggregate = body_setup.get_editor_property("agg_geom") if body_setup else None
    elements = {name: len(aggregate.get_editor_property(name)) for name in AGGREGATE_PROPERTIES} \
        if aggregate else {}
    material = mesh.get_material(0) if mesh.get_num_sections(0) else None
    bounds = mesh.get_bounding_box()
    nanite = mesh.get_editor_property("nanite_settings")
    return {
        # Each face keeps its own three vertices, so the eight flat-shaded faces come out as 24 render vertices.
        "vertices": mesh.get_num_vertices(0),
        "triangles": mesh.get_num_triangles(0),
        # Informational: the faces the builder reversed (the design winding is not trusted). The built asset's
        # outward normals are checked in FlightAssets.spec.cpp; a Python description read-back is ruled out.
        "flipped_faces": sum(1 for face in HULL_FACES if not _outward(face)),
        "min": _scale(bounds.min),
        "max": _scale(bounds.max),
        "convex_elems": elements.get("convex_elems"),
        "other_simple_elems": sum(count for name, count in elements.items() if name != "convex_elems"),
        "material": _path(material),
        "material_slots": len(mesh.get_editor_property("static_materials")),
        "lods": mesh.get_num_lods(),
        "nanite": bool(nanite.get_editor_property("enabled")),
    }


def _map_readback(world):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    classes = {}
    sky_spheres = []
    floors = []
    for actor in actors:
        name = actor.get_class().get_name()
        classes[name] = classes.get(name, 0) + 1
        if isinstance(actor, unreal.StaticMeshActor):
            path = _actor_mesh_path(actor)
            if path == SKY_SPHERE_MESH:
                sky_spheres.append(actor.get_actor_label())
            elif path == FLOOR_MESH:
                floors.append(actor.get_actor_label())
    starts = [actor for actor in actors if isinstance(actor, unreal.PlayerStart)]
    starts.sort(key=lambda actor: actor.get_actor_label())
    planets = []
    for label, centre, radius in PLANETS:
        actor = next((a for a in actors if a.get_actor_label() == label), None)
        if actor is None:
            planets.append({"label": label})
            continue
        component = _static_mesh_component(actor)
        planets.append({
            "label": label,
            "location": _scale(actor.get_actor_location()),
            "scale": _scale(actor.get_actor_scale3d()),
            "mesh": _path(component.get_editor_property("static_mesh")) if component else None,
            "mobility": component.get_editor_property("mobility").name if component else None,
            "material": _path(component.get_material(0)) if component else None,
        })
    readback = {
        "world_game_mode": _path(world.get_world_settings().get_editor_property("default_game_mode")),
        "template_classes": classes,
        "sky_spheres": sky_spheres,
        "floors": floors,
        "player_starts": [{"location": _scale(actor.get_actor_location()),
                           "rotation": _rotation(actor.get_actor_rotation())} for actor in starts],
        "planets": planets,
    }
    rotation = readback["player_starts"][0]["rotation"] if len(starts) == 1 else None
    checks = {
        "map_template_actors": all(classes.get(name, 0) == 1 for name in TEMPLATE_CLASSES)
                               and len(sky_spheres) == 1,
        "map_no_floor": not floors,
        "map_player_start": len(starts) == 1 and _near(readback["player_starts"][0]["location"], PLAYER_START)
                            and _near(rotation, (0.0, 0.0, 0.0), 0.1),
        "map_world_game_mode": readback["world_game_mode"] == f"{GAME_DIR}/{MODE_NAME}.{MODE_NAME}_C",
        "map_planets": len(planets) == len(PLANETS) and all(
            "location" in planet
            and _near(planet["location"], [value * 100.0 for value in centre])
            and _near(planet["scale"], [2.0 * radius] * 3, 1e-4)
            and planet["mesh"] == SPHERE
            and planet["mobility"] == "STATIC"
            and planet["material"] == BASIC_MATERIAL
            for planet, (_, centre, radius) in zip(planets, PLANETS)),
    }
    return readback, checks


def _setup():
    out = {"ok": False}
    actions = _make_actions()
    context = _make_context(actions)
    tuning = _make_tuning()
    hull = _make_hull()
    ship_bp = _make_ship(actions, context, tuning, hull)
    mode_bp = _make_mode(ship_bp)
    for asset in (context, tuning, ship_bp, mode_bp):
        if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
            raise RuntimeError(f"could not save {asset.get_path_name()}")
    for action in actions.values():
        if not unreal.EditorAssetLibrary.save_loaded_asset(action, False):
            raise RuntimeError(f"could not save {action.get_path_name()}")

    world, map_saved = _make_map(mode_bp)

    # Read back what was saved.
    imc = _mappings_readback("IMC_Flight")
    ship = _ship_readback()
    ship_hull = _hull_readback()
    mode_cdo = unreal.get_default_object(unreal.load_asset(f"{GAME_DIR}/{MODE_NAME}").generated_class())
    mode = {"default_pawn": _path(mode_cdo.get_editor_property("default_pawn_class"))}
    map_readback, map_checks = _map_readback(world)
    map_readback["saved"] = map_saved
    checks = {
        "imc_mappings": len(imc) == len(FLIGHT_MAPPINGS),
        "imc_named": sum(" as " in row for row in imc) == sum(1 for *_, name, _ in FLIGHT_MAPPINGS if name),
        "imc_chord": any(row.startswith("IA_FlightAfterburner Gamepad_FaceButton_Bottom ")
                         and row.endswith(" chord IA_FlightThrottle") for row in imc),
        "ship_body_mesh": ship["body_mesh"] == f"{HULL_PATH}.{HULL_NAME}",
        "ship_root_scale": _near(ship["root_scale"], SHIP_SCALE, 1e-4),
        "ship_tuning": ship["tuning"] == f"{TUNING_DIR}/{TUNING_NAME}.{TUNING_NAME}",
        "ship_input_actions": ship["input_actions_complete"],
        "tuning_ground_clearance": abs(ship["tuning_ground_clearance"] - 0.5) <= 1e-6,
        "mode_default_pawn": str(mode["default_pawn"]).endswith(f"{SHIP_NAME}_C"),
        "hull_vertices": ship_hull["vertices"] == 24,
        "hull_faces": ship_hull["triangles"] == 8,
        "hull_bounds": _near(ship_hull["min"], HULL_MIN) and _near(ship_hull["max"], HULL_MAX),
        "hull_convex_element": ship_hull["convex_elems"] == 1 and ship_hull["other_simple_elems"] == 0,
        "hull_material": ship_hull["material"] == BASIC_MATERIAL and ship_hull["material_slots"] == 1,
        "hull_one_lod": ship_hull["lods"] == 1,
        "hull_nanite_off": not ship_hull["nanite"],
        "map_saved": map_saved,
    }
    checks.update(map_checks)
    out.update({"readback": {"imc_flight": imc, "ship": ship, "hull": ship_hull, "mode": mode, "map": map_readback},
                "checks": checks})
    out["ok"] = all(checks.values())
    return out


def _run():
    try:
        out = _setup()
    except Exception:
        out = {"ok": False, "error": traceback.format_exc()}
    try:
        os.makedirs(os.path.dirname(RESULT), exist_ok=True)
        with open(RESULT, "w", encoding="utf-8") as f:
            json.dump(out, f, indent=1, default=str)
    finally:
        # Quit even when the result could not be written, so the runner reports NO RESULT instead of a timeout.
        if os.environ.get("FLIGHT_QUIT_WHEN_DONE") == "1":
            unreal.SystemLibrary.quit_editor()


_state = {"handle": None, "ticks": 0}


def _tick(_delta):
    _state["ticks"] += 1
    if _state["ticks"] < 2:  # let the script call unwind first
        return
    unreal.unregister_slate_post_tick_callback(_state["handle"])
    _run()


builtins._flight_assets_setup_state = _state
_state["handle"] = unreal.register_slate_post_tick_callback(_tick)
print("SCHEDULED setup_flight_assets")
