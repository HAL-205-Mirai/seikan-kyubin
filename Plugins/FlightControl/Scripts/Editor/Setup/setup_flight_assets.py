"""Creates the flight's input, tuning, sample ship and test-map assets under /FlightControl.

Creates the ship's input actions and IMC_Flight (the Jet4 key layout: the left stick's X and A/D turn, Y and W/S
pitch, RT and Shift thrust, under the Jet4_ rebindable names) in /FlightControl/Input; creates
DA_FlightControlTuning_Default with the code defaults and a 0.5 m ground clearance for the 1 m sample ship;
creates BP_FlightSampleShip (the engine cube stretched into a ship, nose +X) wired to the tuning and the input
assets; creates BP_FlightTestGameMode, whose default pawn is the sample ship; and creates L_FlightTest, a plain
level with a 20 km ground plate, a PlayerStart 30 m up, sunlight, sky and eight 100 m pillars on the 300 m ring
(offset half a step from the axes, so the smoke's full-thrust run leaves the nose clear). Idempotent: existing
assets are reused and their settings and mappings reset. Runs on the next Slate post-tick (creating assets or
editing levels inside the Python commandlet's call stack can crash UE 5.7) and writes FLIGHT_RESULT, or
Saved/FlightSetup/setup_result.json, with read-back values. With FLIGHT_QUIT_WHEN_DONE=1 it quits the editor once
the result is written.
"""
import builtins
import json
import math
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
MAP_NAME = "L_FlightTest"
MAP_PATH = f"{MAPS_DIR}/{MAP_NAME}"
CUBE = "/Engine/BasicShapes/Cube.Cube"
RESULT = os.environ.get("FLIGHT_RESULT") or os.path.join(
    unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
    "FlightSetup", "setup_result.json")

# The sample ship: a 100 cm cube stretched to 4 m x 2.5 m x 1 m, nose +X (the mesh frame has no yaw offset).
SHIP_SCALE = (4.0, 2.5, 1.0)
# The test map: a 20 km plate whose top face sits at z = 0, a start 30 m up, and 100 m pillars on the 300 m ring
# at 22.5 + k * 45 degrees, so no pillar sits on the axes the smoke's full-thrust run follows.
GROUND_SCALE = (20000.0, 20000.0, 1.0)
GROUND_LOCATION = (0.0, 0.0, -50.0)
PLAYER_START = (0.0, 0.0, 3000.0)
PILLAR_SCALE = (10.0, 10.0, 100.0)
PILLAR_RADIUS = 30000.0
PILLAR_ANGLES = [22.5 + 45.0 * k for k in range(8)]

VT = unreal.InputActionValueType
# FFlightInputActions field -> (asset name, value type, cumulative). The axes accumulate so opposite keys cancel.
ACTIONS = {
    "pitch": ("IA_FlightPitch", VT.AXIS1D, True),
    "turn": ("IA_FlightTurn", VT.AXIS1D, True),
    "throttle": ("IA_FlightThrottle", VT.AXIS1D, True),
    "afterburner": ("IA_FlightAfterburner", VT.BOOLEAN, False),
    "auto_level": ("IA_FlightAutoLevel", VT.BOOLEAN, False),
    "free_look": ("IA_FlightFreeLook", VT.BOOLEAN, False),
    "look": ("IA_FlightLook", VT.AXIS2D, False),
    "look_stick": ("IA_FlightLookStick", VT.AXIS2D, False),
}

# (action field, key, negate (True: every axis, "Y": Y only), player-mappable name or None for a fixed axis).
# The engine reports the right stick's Y as + down (the left stick's as + up), so "Y" makes pushing it up +Y.
FLIGHT_MAPPINGS = [
    # Gamepad
    ("pitch", "Gamepad_LeftY", True, None),          # stick pushed forward = nose down
    ("turn", "Gamepad_LeftX", False, None),
    ("throttle", "Gamepad_RightTriggerAxis", False, "Jet4_Thrust_Pad"),
    ("afterburner", "Gamepad_FaceButton_Bottom", False, "Jet4_Afterburner_Pad"),
    ("auto_level", "Gamepad_FaceButton_Top", False, "Jet4_AutoLevel_Pad"),
    ("look_stick", "Gamepad_Right2D", "Y", None),
    # Keyboard / mouse
    ("pitch", "S", False, "Jet4_PitchUp_KBM"),
    ("pitch", "W", True, "Jet4_PitchDown_KBM"),
    ("turn", "D", False, "Jet4_TurnRight_KBM"),
    ("turn", "A", True, "Jet4_TurnLeft_KBM"),
    ("throttle", "LeftShift", False, "Jet4_Thrust_KBM"),
    ("afterburner", "SpaceBar", False, "Jet4_Afterburner_KBM"),
    ("auto_level", "R", False, "Jet4_AutoLevel_KBM"),
    ("free_look", "RightMouseButton", False, "Jet4_FreeLook_KBM"),
    ("look", "Mouse2D", False, None),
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


def _mapping(context, action, key_name, negate, mapping_name=None):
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
    data.set_editor_property("mappings", [_mapping(context, actions[field], key, negate, name)
                                          for field, key, negate, name in FLIGHT_MAPPINGS])
    context.set_editor_property("default_key_mappings", data)
    return context


def _make_tuning():
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.FlightControlTuning)
    tuning = _load_or_create(TUNING_NAME, unreal.FlightControlTuning, factory, TUNING_DIR)
    body = tuning.get_editor_property("body")
    body.set_editor_property("ground_clearance", 0.5)  # the sample ship is 1 m tall, its origin at the centre
    tuning.set_editor_property("body", body)
    return tuning


def _make_ship(actions, context, tuning):
    ship_bp = _blueprint(SHIP_NAME, unreal.FlightShipPawn, SHIP_DIR)
    ship_cdo = unreal.get_default_object(ship_bp.generated_class())
    ship_cdo.set_editor_property("body_mesh", unreal.load_asset(CUBE))
    ship_cdo.set_editor_property("tuning", tuning)
    wiring = unreal.FlightInputActions()
    for field, action in actions.items():
        wiring.set_editor_property(field, action)
    wiring.set_editor_property("context", context)
    ship_cdo.set_editor_property("input_actions", wiring)
    body = ship_cdo.get_editor_property("body")
    body.set_editor_property("relative_scale3d", unreal.Vector(*SHIP_SCALE))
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


def _spawn_static_mesh(actors, mesh, label, location, scale):
    actor = _spawn_actor(actors, unreal.StaticMeshActor, label, location)
    actor.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    return actor


def _make_map(mode_bp):
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        opened = levels.load_level(MAP_PATH)
    else:
        unreal.EditorAssetLibrary.make_directory(MAPS_DIR)
        opened = levels.new_level(MAP_PATH, False)  # a plain level, not a World Partition one
    if not opened:
        raise RuntimeError(f"could not open {MAP_PATH}")

    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in actors.get_all_level_actors():
        actors.destroy_actor(actor)  # rebuild from scratch, so a rerun leaves no stale actor behind

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_bp.generated_class())
    cube = unreal.load_asset(CUBE)
    _spawn_static_mesh(actors, cube, "Ground", GROUND_LOCATION, GROUND_SCALE)
    _spawn_actor(actors, unreal.PlayerStart, "PlayerStart", PLAYER_START)
    for index, angle in enumerate(PILLAR_ANGLES):
        radians = math.radians(angle)
        location = (PILLAR_RADIUS * math.cos(radians), PILLAR_RADIUS * math.sin(radians), PILLAR_SCALE[2] * 50.0)
        _spawn_static_mesh(actors, cube, f"Pillar_{index}", location, PILLAR_SCALE)
    _spawn_actor(actors, unreal.DirectionalLight, "Sun", (0.0, 0.0, 2000.0), (-45.0, -30.0, 0.0))
    sky_light = _spawn_actor(actors, unreal.SkyLight, "SkyLight", (0.0, 0.0, 0.0))
    sky_component = sky_light.get_component_by_class(unreal.SkyLightComponent)
    sky_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_component.set_editor_property("real_time_capture", True)  # the project has no baked lighting
    _spawn_actor(actors, unreal.SkyAtmosphere, "SkyAtmosphere", (0.0, 0.0, 0.0))
    return world, bool(levels.save_current_level())


def _path(obj):
    return obj.get_path_name() if obj else None


def _scale(vector):
    return [round(float(vector.x), 6), round(float(vector.y), 6), round(float(vector.z), 6)]


def _near(a, b, tolerance=0.5):
    return all(abs(x - y) <= tolerance for x, y in zip(a, b))


def _mapping_name(mapping):
    settings = mapping.get_editor_property("player_mappable_key_settings")
    return str(settings.get_editor_property("name")) if settings else None


def _mappings_readback(name):
    mappings = unreal.load_asset(f"{INPUT_DIR}/{name}").get_editor_property(
        "default_key_mappings").get_editor_property("mappings")
    return [
        f"{m.get_editor_property('action').get_name()} {m.get_editor_property('key').get_editor_property('key_name')}"
        + (f" as {_mapping_name(m)}" if _mapping_name(m) else "")
        for m in mappings]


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


def _map_readback(world):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    starts = [a for a in actors if isinstance(a, unreal.PlayerStart)]
    ground = next((a for a in actors if isinstance(a, unreal.StaticMeshActor)
                   and a.get_actor_label() == "Ground"), None)
    pillars = [a for a in actors if isinstance(a, unreal.StaticMeshActor)
               and a.get_actor_label().startswith("Pillar_")]
    pillars.sort(key=lambda a: a.get_actor_label())
    locations = [a.get_actor_location() for a in pillars]
    ground_scale = ground.get_actor_scale3d() if ground else None
    ground_location = ground.get_actor_location() if ground else None
    angles = sorted(math.degrees(math.atan2(v.y, v.x)) % 360.0 for v in locations)
    lights = {
        "directional": sum(1 for a in actors if isinstance(a, unreal.DirectionalLight)),
        "sky": sum(1 for a in actors if isinstance(a, unreal.SkyLight)),
        "atmosphere": sum(1 for a in actors if isinstance(a, unreal.SkyAtmosphere)),
    }
    readback = {
        "world_game_mode": _path(world.get_world_settings().get_editor_property("default_game_mode")),
        "player_starts": [_scale(a.get_actor_location()) for a in starts],
        "ground": {
            "scale": _scale(ground_scale) if ground_scale else None,
            "top_z": round(ground_location.z + 50.0 * ground_scale.z, 3) if ground else None,
        },
        "pillars": [{"label": a.get_actor_label(), "location": _scale(v)} for a, v in zip(pillars, locations)],
        "lights": lights,
    }
    checks = {
        "map_player_start": len(starts) == 1 and _near(_scale(starts[0].get_actor_location()), PLAYER_START),
        "map_ground": bool(ground and _near(_scale(ground_scale), GROUND_SCALE)
                           and abs(ground_location.z + 50.0 * ground_scale.z) <= 0.5),
        "map_pillars": len(pillars) == 8
                       and all(abs(math.hypot(v.x, v.y) - PILLAR_RADIUS) <= 0.5 for v in locations)
                       and all(abs((got - want + 180.0) % 360.0 - 180.0) <= 0.1
                               for got, want in zip(angles, PILLAR_ANGLES)),
        "map_lights": all(lights.values()),
    }
    return readback, checks


def _setup():
    out = {"ok": False}
    actions = _make_actions()
    context = _make_context(actions)
    tuning = _make_tuning()
    ship_bp = _make_ship(actions, context, tuning)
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
    mode_cdo = unreal.get_default_object(unreal.load_asset(f"{GAME_DIR}/{MODE_NAME}").generated_class())
    mode = {"default_pawn": _path(mode_cdo.get_editor_property("default_pawn_class"))}
    map_readback, map_checks = _map_readback(world)
    map_readback["saved"] = map_saved
    checks = {
        "imc_mappings": len(imc) == len(FLIGHT_MAPPINGS),
        "imc_named": sum(" as " in row for row in imc) == sum(1 for *_, name in FLIGHT_MAPPINGS if name),
        "ship_body_mesh": ship["body_mesh"] == CUBE,
        "ship_root_scale": _near(ship["root_scale"], SHIP_SCALE, 1e-4),
        "ship_tuning": ship["tuning"] == f"{TUNING_DIR}/{TUNING_NAME}.{TUNING_NAME}",
        "ship_input_actions": ship["input_actions_complete"],
        "tuning_ground_clearance": abs(ship["tuning_ground_clearance"] - 0.5) <= 1e-6,
        "mode_default_pawn": str(mode["default_pawn"]).endswith(f"{SHIP_NAME}_C"),
        "map_saved": map_saved,
    }
    checks.update(map_checks)
    out.update({"readback": {"imc_flight": imc, "ship": ship, "mode": mode, "map": map_readback},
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
