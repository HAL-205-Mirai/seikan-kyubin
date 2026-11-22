"""Place or update the Home asteroid belt in L_SolarSystem.

Run from the project root with the UE 5.7 editor executable:
  UnrealEditor.exe SeikanKyubin.uproject /Game/World/L_SolarSystem -ExecutePythonScript=Tools/AsteroidBelt/place_belt.py

The script saves the level only if the preview contains 300 rocks. It writes a result to
Saved/AsteroidBelt/place_belt.json and closes the editor. Run it on the map version that will be kept after a merge.
Set SKKB_BELT_DRY_RUN=1 to verify placement without saving the map.
"""
import json
import os
import traceback

import unreal


LABEL = "AsteroidBelt_Home"
LOOKS = (
    ("/Game/Asteroids/SM_SKKBAsteroidSmall.SM_SKKBAsteroidSmall", (0.3072, 0.2360, 0.1942)),
    ("/Game/Asteroids/SM_SKKBAsteroidMedium.SM_SKKBAsteroidMedium", (0.2285, 0.1787, 0.1563)),
    ("/Game/Asteroids/SM_SKKBAsteroidLarge.SM_SKKBAsteroidLarge", (0.1122, 0.1146, 0.1366)),
)
_state = {"handle": None, "ticks": 0, "belt": None}


def make_looks():
    looks = []
    for path, colour in LOOKS:
        mesh = unreal.EditorAssetLibrary.load_asset(path)
        if not mesh:
            raise RuntimeError("Missing asteroid mesh: " + path)
        look = unreal.SKKBRockLook()
        look.set_editor_property("mesh", mesh)
        look.set_editor_property("material", None)
        look.set_editor_property("burst_color", unreal.LinearColor(*colour, 1.0))
        looks.append(look)
    return looks


def make_sizes():
    sizes = []
    for radius in (50.0, 150.0, 250.0):
        size = unreal.SKKBRockSize()
        size.set_editor_property("radius_cm", radius)
        size.set_editor_property("weight", 1.0)
        sizes.append(size)
    return sizes


def configure():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not world or "L_SolarSystem" not in world.get_path_name():
        raise RuntimeError("Open /Game/World/L_SolarSystem before running this script")
    systems = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StellarSystemActor)
    homes = []
    for system in systems:
        definition = system.get_editor_property("definition")
        if definition and "DA_StellarSystem_Home" in definition.get_path_name():
            homes.append(system)
    if len(homes) != 1:
        raise RuntimeError("Expected one Home stellar system; found %d" % len(homes))
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    belts = [belt for belt in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.SKKBAsteroidBelt)
             if belt.get_actor_label() == LABEL]
    if len(belts) > 1:
        raise RuntimeError("Multiple actors are labelled " + LABEL)
    belt = belts[0] if belts else actors.spawn_actor_from_class(
        unreal.SKKBAsteroidBelt, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if not belt:
        raise RuntimeError("Could not spawn the Home belt")
    belt.set_actor_label(LABEL)
    # Setting Count last avoids rebuilding an incomplete layout after each property change.
    belt.set_editor_property("count", 0)
    belt.set_editor_property("stellar_system", homes[0])
    belt.set_editor_property("star_id", unreal.Name("star-0"))
    belt.set_editor_property("shape", unreal.SKKBBeltShape.RING)
    belt.set_editor_property("inner_radius_cm", 0.0)
    belt.set_editor_property("outer_radius_cm", 18400.0)
    belt.set_editor_property("inner_radius_cm", 17000.0)
    belt.set_editor_property("half_height_cm", 1500.0)
    belt.set_editor_property("seed", 12345)
    belt.set_editor_property("sizes", make_sizes())
    belt.set_editor_property("dense_arc_count", 3)
    belt.set_editor_property("dense_arc_rocks", 7)
    belt.set_editor_property("dense_arc_spacing_cm", 520.0)
    belt.set_editor_property("clearance_cm", 0.0)
    belt.set_editor_property("max_placement_tries", 600)
    belt.set_editor_property("player_start_clearance_cm", 1000.0)
    belt.set_editor_property("orbit_period_s", 600.0)
    belt.set_editor_property("looks", make_looks())
    belt.set_editor_property("draw_preview", True)
    belt.set_editor_property("draw_range", True)
    belt.set_editor_property("count", 300)
    return belt


def finish(result):
    output = os.environ.get("FLIGHT_RESULT") or os.path.join(
        unreal.Paths.project_saved_dir(), "AsteroidBelt", "place_belt.json")
    os.makedirs(os.path.dirname(output), exist_ok=True)
    with open(output, "w", encoding="utf-8") as handle:
        json.dump(result, handle, indent=2)
    unreal.log("Home belt result: " + output)
    unreal.unregister_slate_post_tick_callback(_state["handle"])
    unreal.SystemLibrary.quit_editor()


def tick(_delta):
    _state["ticks"] += 1
    if _state["ticks"] < 12:
        return
    try:
        if _state["belt"] is None:
            _state["belt"] = configure()
            return
        belt = _state["belt"]
        previews = belt.get_components_by_class(unreal.InstancedStaticMeshComponent)
        placed = sum(component.get_instance_count() for component in previews)
        if placed != 300:
            raise RuntimeError("Expected 300 placed and 0 skipped; found %d placed" % placed)
        dry_run = os.environ.get("SKKB_BELT_DRY_RUN") == "1"
        if not dry_run and not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
            raise RuntimeError("Could not save the level")
        finish({"ok": True, "placed": placed, "skipped": 300 - placed,
                "map_save": "skipped (dry run)" if dry_run else "saved"})
    except Exception:
        finish({"ok": False, "error": traceback.format_exc()})


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
_state["handle"] = unreal.register_slate_post_tick_callback(tick)
