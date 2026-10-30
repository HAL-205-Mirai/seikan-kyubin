"""PIE smoke test for the flight control plugin's sample ship; result in Saved/FlightTests/pie_flight_smoke.json.

Runs in /FlightControl/Maps/L_FlightTest, whose test game mode brings the test player controller and its debug HUD
(both checked at spawn). The map has no floor, so the altitude trace has no ground to find
(AltitudeM stays 0) and the run must never touch one of its five planet spheres. The ship spawns 30 m up, at rest,
with no gravity; it hovers with no input, turns with the left stick while standing still (the body turns flat
without moving and the model banks) and lets go (the turn stops and the model rolls back), pitches with the left
stick (the nose stops at MaxPitch in place and the model adds no pitch there) and lets go (the nose levels and the
model too), pitches and turns at once (the body stays level) and lets go again (the nose and the model level),
accelerates on a full trigger to the top speed and lights the afterburner, turns while thrusting (the velocity
follows the nose and the body stays flat), lets the trigger go mid-turn with the stick still held (the turn goes on
while the ship slows), stops (level and at rest, the model level), has its throttle input blocked (the ship stays
put), takes a velocity impulse (it moves), thrusts again once the block is lifted, and resets to the spawn point
from that speed (back at rest). The world's frame time is recorded every tick; the frame_time_kept_physics_in_step
check requires both its minimum and maximum to be exactly 1/120 s, so it fails unless the runner's fixed step is
the one the phases were measured on (an interactive editor or dropped flags), alongside the phase checks rather
than instead of them.
"""
import importlib
import math
import os
import sys

import unreal

_LIB_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                        "Plugins", "FlightControl", "Scripts", "Editor", "Lib")
if _LIB_DIR not in sys.path:
    sys.path.append(_LIB_DIR)
import flight_pie  # noqa: E402
importlib.reload(flight_pie)

MAP = "/FlightControl/Maps/L_FlightTest"
# The ship's spawn transform and location, read when the spawn phase starts.
SPAWN = {}
# The test game mode's player controller and HUD classes, read at spawn.
DEBUG_TOOLS = {}
# The distance the ship flew before the reset and how far from the spawn it came back; the reset event count.
RESET = {}
# The delegate counts the checks read: "reset", "contact", and where each contact happened in "contacts".
EVENTS = {}
# The ship's effective tuning, read when the full-thrust phase starts.
TUNING = {}
# The world frame time seen during the phases: {"min": ..., "max": ...} seconds.
FRAME = {}
# Values seen while a phase runs: phase -> {"max_abs_roll", "max_pitch", "max_total_pitch", "max_speed",
# "max_throttle", "turned", "start_com", "com", "start_speed", "visual_roll", "visual_pitch", "heading"}.
TRACK = {}

PHASES = [
    ("spawn", 0.5, {}),
    ("hover", 3.0, {}),                                    # spawned 30 m up, at rest, no gravity
    ("turn_in_place", 2.0, {"turn": 1.0}),                 # standing still, no trigger
    ("let_go", 1.5, {}),                                   # the turn stops, the model rolls back
    ("pitch_in_place", 3.0, {"pitch": 1.0}),               # the nose stops at MaxPitch, the model adding none
    ("level", 3.0, {}),                                    # the pitch levels, the model too
    ("diagonal", 2.5, {"turn": 1.0, "pitch": 1.0}),        # pitching and turning at once: the body stays level
    ("level_again", 3.0, {}),
    ("full_thrust", 9.0, {"throttle": 1.0}),
    ("afterburner", 6.0, {"throttle": 1.0, "afterburner": True}),
    ("thrust_turn", 2.0, {"throttle": 1.0, "turn": 1.0}),
    ("turn_slowing", 4.0, {"turn": 1.0}),                  # trigger let go, still turning
    ("stop", 8.0, {}),
    ("blocked_throttle", 2.0, {"throttle": 1.0}),          # BlockInput("smoke", Throttle) at the start, lifted at the end
    ("impulse", 1.0, {}),                                  # AddVelocityImpulse((0, 10, 0)) at the start
    ("unblocked_thrust", 1.0, {"throttle": 1.0}),         # the block is lifted: the ship moves again before the reset
    ("reset", 1.0, {}),                                    # ResetTo(the spawn transform) at the start
]


def _on_reset():
    EVENTS["reset"] = EVENTS.get("reset", 0) + 1


def _on_contact(contact):
    EVENTS["contact"] = EVENTS.get("contact", 0) + 1
    # Where the hit happened, so a failed flies_clear_without_contacts check can be read without rerunning the smoke.
    world = flight_pie.game_world()
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0) if world else None
    forward = flight_pie.nose(pawn) if pawn else None
    location = pawn.get_actor_location() if pawn else None
    EVENTS.setdefault("contacts", []).append({
        "location": [location.x, location.y, location.z] if location else None,
        "heading": math.degrees(math.atan2(forward.y, forward.x)) if forward else None,
        "impact_speed": contact.impact_speed_ms,
        "impact_point": [contact.impact_point.x, contact.impact_point.y, contact.impact_point.z],
    })


def on_phase_start(name):
    world = flight_pie.game_world()
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    if name == "spawn":
        SPAWN["transform"] = pawn.get_actor_transform()
        SPAWN["location"] = pawn.get_actor_location()
        # The test game mode's classes, so a setup that forgot them fails here rather than at a missing reset key.
        controller = unreal.GameplayStatics.get_player_controller(world, 0)
        hud = controller.get_hud() if controller else None
        DEBUG_TOOLS["controller_class"] = controller.get_class().get_name() if controller else None
        DEBUG_TOOLS["hud_class"] = hud.get_class().get_name() if hud else None
        pawn.on_reset.add_callable(_on_reset)
        pawn.on_contact.add_callable(_on_contact)
    elif name == "full_thrust":
        params = pawn.get_effective_control_params()
        for field in ("top_speed", "afterburner_multiplier", "max_pitch", "max_visual_roll", "max_visual_pitch"):
            TUNING[field] = params.get_editor_property(field)
    elif name == "blocked_throttle":
        pawn.block_input("smoke", 4)  # EFlightInputMask::Throttle
    elif name == "impulse":
        pawn.unblock_input("smoke")
        pawn.add_velocity_impulse(unreal.Vector(0.0, 10.0, 0.0))
    elif name == "reset":
        RESET["travelled"] = (pawn.get_actor_location() - SPAWN["location"]).length()
        # The body's speed in m/s just before the jump, so the check proves ResetTo stopped a moving ship.
        RESET["speed_before"] = pawn.get_body().get_physics_linear_velocity().length() / 100.0
        pawn.reset_to(SPAWN["transform"])
        RESET["from_spawn"] = (pawn.get_actor_location() - SPAWN["location"]).length()


def on_tick(name, pawn):
    world = flight_pie.game_world()
    if world:
        delta = unreal.GameplayStatics.get_world_delta_seconds(world)
        FRAME["min"] = delta if "min" not in FRAME else min(FRAME["min"], delta)
        FRAME["max"] = max(FRAME.get("max", 0.0), delta)
    t = pawn.get_telemetry()
    com = pawn.get_body().get_center_of_mass()
    track = TRACK.get(name)
    if track is None:
        track = TRACK[name] = {"max_abs_roll": 0.0, "max_pitch": -90.0, "max_total_pitch": 0.0, "max_speed": 0.0,
                               "max_throttle": 0.0, "turned": 0.0, "start_com": (com.x, com.y, com.z),
                               "start_speed": t.speed_ms, "visual_roll": t.visual_roll_deg,
                               "visual_pitch": t.visual_pitch_deg, "heading": None}
    track["com"] = (com.x, com.y, com.z)
    track["max_abs_roll"] = max(track["max_abs_roll"], abs(t.roll_deg))
    track["max_pitch"] = max(track["max_pitch"], t.pitch_deg)
    # The visible nose: the body's pitch plus the model's extra pitch, which the plugin holds inside MaxPitch.
    track["max_total_pitch"] = max(track["max_total_pitch"], abs(t.pitch_deg + t.visual_pitch_deg))
    track["max_speed"] = max(track["max_speed"], t.speed_ms)
    track["max_throttle"] = max(track["max_throttle"], t.throttle)
    forward = flight_pie.nose(pawn)
    heading = math.degrees(math.atan2(forward.y, forward.x))
    if track["heading"] is not None:
        track["turned"] += flight_pie.heading_change(track["heading"], heading)
    track["heading"] = heading
    track["visual_roll"] = t.visual_roll_deg
    track["visual_pitch"] = t.visual_pitch_deg


def evaluate(state):
    s = state["samples"]
    s["track"] = TRACK  # reported with the samples
    s["tuning"] = TUNING
    s["events"] = EVENTS
    s["frame_time"] = FRAME
    s["debug_tools"] = DEBUG_TOOLS
    s["reset_measurements"] = RESET  # not "reset": that is the last phase's end sample
    t = TRACK
    top = TUNING.get("top_speed", math.nan)  # missing: the check fails
    mult = TUNING.get("afterburner_multiplier", math.nan)
    pitch_limit = TUNING.get("max_pitch", math.nan)
    vis_roll = TUNING.get("max_visual_roll", math.nan)

    def moved(name):
        """Distance the body's centre of mass moved while `name` ran, cm: the body turns about its centre, so the
        model that pivots on it stays put."""
        start = t[name]["start_com"]
        end = t[name]["com"]
        return math.sqrt(sum((b - a) ** 2 for a, b in zip(start, end)))

    return {
        "spawned_sample_ship": s["spawn"]["class_name"] == "BP_FlightSampleShip_C",
        # The test game mode's own classes: the debug panel and the reset key live there, not on the sample ships.
        "test_map_has_debug_tools": DEBUG_TOOLS.get("controller_class") == "FlightTestPlayerController"
                                    and DEBUG_TOOLS.get("hud_class") == "FlightDebugHUD",
        "hovers_without_gravity": s["hover"]["speed"] < 0.5 and abs(s["hover"]["v_speed"]) < 0.5,
        "turns_in_place": t["turn_in_place"]["turned"] > 60.0 and moved("turn_in_place") < 100.0
                          and t["turn_in_place"]["max_abs_roll"] < 1.0
                          and abs(t["turn_in_place"]["visual_roll"] - vis_roll) < 3.0,
        "letting_go_stops_the_turn_and_the_model": abs(t["let_go"]["turned"]) < 20.0
                                                   and abs(t["let_go"]["visual_roll"]) < 3.0
                                                   and s["let_go"]["ang_speed"] < 1.0,
        "pitches_in_place": t["pitch_in_place"]["max_pitch"] < pitch_limit + 2.0
                            and abs(s["pitch_in_place"]["pitch"] - pitch_limit) < 2.0
                            and moved("pitch_in_place") < 100.0
                            and abs(t["pitch_in_place"]["visual_pitch"]) < 2.0
                            and t["pitch_in_place"]["max_total_pitch"] < pitch_limit + 1.0,
        "centred_stick_levels_pitch_and_model": abs(s["level"]["pitch"]) < 3.0
                                                and abs(t["level"]["visual_pitch"]) < 2.0,
        "diagonal_stick_keeps_the_wings_level": t["diagonal"]["max_abs_roll"] < 1.0
                                                and t["diagonal"]["turned"] > 60.0
                                                and t["diagonal"]["max_pitch"] > 20.0,
        "full_thrust_reaches_top_speed": abs(s["full_thrust"]["speed"] - top) < 0.03 * top,
        "afterburner_goes_faster": top * 1.3 < s["afterburner"]["speed"] <= top * mult * 1.02,
        "thrust_turn_follows_the_nose": t["thrust_turn"]["turned"] > 60.0
                                        and s["thrust_turn"]["sideslip"] is not None
                                        and s["thrust_turn"]["sideslip"] < 10.0
                                        and t["thrust_turn"]["max_abs_roll"] < 1.0,
        "turns_while_slowing": t["turn_slowing"]["turned"] > 150.0
                               and s["turn_slowing"]["speed"] < t["turn_slowing"]["start_speed"] - 20.0,
        "stops_and_levels": s["stop"]["speed"] < 1.0 and abs(s["stop"]["pitch"]) < 3.0
                            and abs(s["stop"]["roll"]) < 3.0 and s["stop"]["ang_speed"] < 1.0
                            and abs(t["stop"]["visual_roll"]) < 2.0
                            and abs(t["stop"]["visual_pitch"]) < 2.0,
        "blocked_throttle_holds_still": t["blocked_throttle"]["max_speed"] < 0.5
                                        and s["blocked_throttle"]["throttle"] < 0.01
                                        and t["blocked_throttle"]["max_throttle"] == 0.0,
        "impulse_moves_the_ship": t["impulse"]["max_speed"] > 5.0,
        "reset_returns_at_rest": RESET.get("travelled", 0.0) > 1000.0
                                 and RESET.get("from_spawn", 1e9) < 100.0
                                 and RESET.get("speed_before", 0.0) > 5.0
                                 and s["reset"]["speed"] < 0.5 and s["reset"]["throttle"] < 0.01
                                 and t["reset"]["max_speed"] < 0.5
                                 and EVENTS.get("reset", 0) == 1,
        # The map has no floor, so there is no altitude to keep clear of; the ship must simply touch nothing.
        "flies_clear_without_contacts": EVENTS.get("contact", 0) == 0,
        # The runner's fixed step must be exactly 1/120 s: any other step means the physics and the phases are not
        # in step and the measured flight cannot be trusted. Missing data fails the check.
        "frame_time_kept_physics_in_step": abs(FRAME.get("min", 0.0) - 1.0 / 120.0) < 1e-6
                                           and abs(FRAME.get("max", 0.0) - 1.0 / 120.0) < 1e-6,
    }


flight_pie.run_phases("flight_smoke", MAP, PHASES, evaluate,
                      flight_pie.saved_path("FlightTests", "pie_flight_smoke.json"),
                      on_phase_start, on_tick=on_tick, expected_checks=18)
print("SCHEDULED pie_flight_smoke")
