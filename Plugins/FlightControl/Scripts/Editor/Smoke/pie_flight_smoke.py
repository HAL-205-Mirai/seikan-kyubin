"""PIE smoke test for the flight control plugin's sample ship; result in Saved/FlightTests/pie_flight_smoke.json.

Runs in /FlightControl/Maps/L_FlightTest, whose test game mode brings the test player controller and its debug HUD
(both checked at spawn). The map has no floor, so the altitude trace has no ground to find
(AltitudeM stays 0) and the run must never touch one of its five planet spheres. The ship spawns 30 m up, at rest,
with no gravity; it hovers with no input, turns with the left stick while standing still (the body turns flat
without moving and the model banks) and lets go (the turn stops and the model rolls back), pitches with the left
stick (the nose stops at MaxPitch in place and the model adds no pitch there) and lets go (the nose levels and the
model too), pitches and turns at once (the body stays level) and lets go again (the nose and the model level),
accelerates on a full trigger to the top speed, holds the handbrake straight (the speed brakes toward the drift
speed but no side is picked, so the ship does not drift), drifts on a full-turn handbrake (the stick picks the side,
the nose is held DriftAngleDeg, 35 +-5 deg, off the path and the ship slides at the drift speed while the release
boost charges and the camera banks into the turn), releases the
handbrake (the drift ends and the charged release boost lights), settles back to the top speed, drifts again into
a blocked handbrake (silencing the handbrake input cancels the drift without a boost) and settles to the top speed
again, lights the afterburner, turns while thrusting (the velocity follows the nose and the body stays flat),
lets the trigger go mid-turn with the stick still held (the turn goes on while the ship slows), stops (level and at
rest, the model level), has its throttle input blocked (the ship stays put), takes a velocity impulse (it moves),
thrusts again once the block is lifted, drifts once more at low speed and resets to the spawn point from that drift
(the reset closes it: the drift-off, then OnReset, and no drift or boost event after). The drift edges and the
release boost are counted where they came, next to the reset and contact events. The world's frame time is
recorded every tick; the frame_time_kept_physics_in_step check requires both its minimum and maximum to be exactly
1/120 s, so it fails unless the runner's fixed step is the one the phases were measured on (an interactive editor
or dropped flags), alongside the phase checks rather than instead of them.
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
# The delegate counts and where each one came from: "reset", "contact" (and each contact in "contacts"), the drift
# edges "drift_on" / "drift_off", and "boost" with the "boost_level" it was granted with. Every event appends its
# kind to "order" in turn, so a check can read what led into the reset and what followed it.
EVENTS = {}
# The ship's effective tuning, read when the full-thrust phase starts.
TUNING = {}
# The delegate counts as each phase ended: phase -> {"drift_on", "drift_off", "boost", "boost_level"}. The phase
# checks read these, not the run's final counts: later drift phases legitimately add more of the same events.
PHASE_ENDS = {}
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
    ("handbrake_straight", 0.5, {"throttle": 1.0, "handbrake": True}),   # braking toward the drift speed, no side picked: no drift
    ("drift", 3.5, {"throttle": 1.0, "turn": 1.0, "handbrake": True}),   # stick picks the side: slide, charge, camera banks
    ("drift_release", 0.5, {"throttle": 1.0}),             # the handbrake let go: the charge becomes the boost
    ("drift_settle", 7.0, {"throttle": 1.0}),              # the boost spent, the speed back to the top speed
    ("drift_for_block", 1.5, {"throttle": 1.0, "turn": 1.0, "handbrake": True}),   # drifting again, charge ~0.5
    ("drift_blocked", 0.5, {"throttle": 1.0, "turn": 1.0, "handbrake": True}),   # BlockInput("smoke_hb", Handbrake) at the start: the held handbrake is silenced, so the drift cancels
    ("drift_block_settle", 3.0, {"throttle": 1.0}),        # UnblockInput("smoke_hb") at the start: back to the top speed
    ("afterburner", 6.0, {"throttle": 1.0, "afterburner": True}),
    ("thrust_turn", 2.0, {"throttle": 1.0, "turn": 1.0}),
    ("turn_slowing", 4.0, {"turn": 1.0}),                  # trigger let go, still turning
    ("stop", 8.0, {}),
    ("blocked_throttle", 2.0, {"throttle": 1.0}),          # BlockInput("smoke", Throttle) at the start, lifted at the end
    ("impulse", 1.0, {}),                                  # AddVelocityImpulse((0, 10, 0)) at the start
    ("unblocked_thrust", 1.0, {"throttle": 1.0}),         # the block is lifted: the ship moves again before the reset
    ("drift_before_reset", 1.0, {"throttle": 1.0, "turn": 1.0, "handbrake": True}),   # a fresh drift: the reset runs from a drifting ship
    ("reset", 1.0, {}),                                    # ResetTo(the spawn transform) at the start
]

# The pawn's event delegates, kept in this module for the whole run: one `add_callable` per event, bound at spawn.
# The binding builds a transient proxy object that the delegate itself holds only weakly, and the engine keeps the
# proxy alive only while its Python delegate wrapper is referenced (UE 5.7 PyWrapperDelegate.cpp / PyReferenceCollector.cpp;
# a wrapper dropped at once is GC'd at the next sweep, ~61 engine seconds, and the delivery quietly ends there). The
# held wrappers keep their proxies alive, so the bindings survive the run; a duplicate delivery of one event in one
# tick would be a plugin double broadcast, and the events_delivered_once_each check fails the run on it.
DELEGATES = None  # set at spawn


def _game_time():
    world = flight_pie.game_world()
    when = unreal.GameplayStatics.get_time_seconds(world) if world else None
    return round(when, 4) if when is not None else None


def _record(kind):
    """Records a delivery as its [kind, tick] on "order"; every delivery is recorded, so a duplicate delivery of one
    event in one tick shows up as a repeated pair for the check to fail on."""
    EVENTS.setdefault("order", []).append([kind, _game_time()])


def _on_reset():
    _record("reset")
    EVENTS["reset"] = EVENTS.get("reset", 0) + 1


def _on_drift_changed(drifting):
    kind = "drift_on" if drifting else "drift_off"
    _record(kind)
    EVENTS[kind] = EVENTS.get(kind, 0) + 1


def _on_drift_boost(level):
    _record("boost")
    EVENTS["boost"] = EVENTS.get("boost", 0) + 1
    EVENTS["boost_level"] = level


def _on_contact(contact):
    _record("contact")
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


def _repeated_deliveries():
    """True when one event was delivered more than once at the same tick: a duplicate broadcast."""
    seen = set()
    for row in EVENTS.get("order", []):
        pair = (row[0], row[1])
        if pair in seen:
            return True
        seen.add(pair)
    return False


def on_phase_end(name, pawn):
    """The delegate counts as this phase ended: read alongside the phase's own sample."""
    PHASE_ENDS[name] = {
        "drift_on": EVENTS.get("drift_on", 0),
        "drift_off": EVENTS.get("drift_off", 0),
        "boost": EVENTS.get("boost", 0),
        "boost_level": EVENTS.get("boost_level", 0),
    }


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
        # Binding once at spawn and holding the wrappers this long is what keeps the proxies alive past the GC
        # sweeps; see DELEGATES above.
        global DELEGATES
        DELEGATES = [pawn.on_reset, pawn.on_contact, pawn.on_drift_changed, pawn.on_drift_boost]
        for delegate, handler in zip(DELEGATES, (_on_reset, _on_contact, _on_drift_changed, _on_drift_boost)):
            delegate.add_callable(handler)
    elif name == "full_thrust":
        params = pawn.get_effective_control_params()
        for field in ("top_speed", "afterburner_multiplier", "max_pitch", "max_visual_roll", "max_visual_pitch"):
            TUNING[field] = params.get_editor_property(field)
    elif name == "blocked_throttle":
        pawn.block_input("smoke", 4)  # EFlightInputMask::Throttle
    elif name == "impulse":
        pawn.unblock_input("smoke")
        pawn.add_velocity_impulse(unreal.Vector(0.0, 10.0, 0.0))
    elif name == "drift_blocked":
        pawn.block_input("smoke_hb", 64)  # EFlightInputMask::Handbrake
    elif name == "drift_block_settle":
        pawn.unblock_input("smoke_hb")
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


def drift_level(drift_charge):
    """The charge level 0-3 of a DriftCharge fraction, with the epsilon of FlightDriftState's Level."""
    return math.floor(drift_charge * 3 + 1e-4)


def evaluate(state):
    s = state["samples"]
    s["track"] = TRACK  # reported with the samples
    s["tuning"] = TUNING
    s["events"] = EVENTS
    s["phase_ends"] = PHASE_ENDS
    s["frame_time"] = FRAME
    s["debug_tools"] = DEBUG_TOOLS
    s["reset_measurements"] = RESET  # not "reset": that is the last phase's end sample
    t = TRACK
    ends = PHASE_ENDS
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

    order = EVENTS.get("order", [])

    def order_kinds():
        """The event order's kinds, in turn, so a check can read what led into the reset."""
        return [row[0] if isinstance(row, list) else row for row in order]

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
        "straight_handbrake_brakes_without_drifting": not s["handbrake_straight"]["drifting"]
                                                       and s["handbrake_straight"]["drift_charge"] == 0.0
                                                       and s["handbrake_straight"]["speed"] < 115.0,
        "handbrake_turn_drifts_charges_and_banks_the_camera": s["drift"]["drifting"]
                                                               and 30.0 <= s["drift"]["slip_deg"] <= 40.0
                                                               and s["drift"]["drift_charge"] > 0.9
                                                               and s["drift"]["speed"] <= 81.0
                                                               and s["drift"]["camera_roll"] > 13.0
                                                               and ends.get("drift", {}).get("drift_on", 0) == 1,
        "releasing_the_handbrake_boosts": ends.get("drift_release", {}).get("boost", 0) == 1
                                           and ends.get("drift_release", {}).get("boost_level", 0) == 3
                                           and ends.get("drift_release", {}).get("drift_off", 0) == 1
                                           and s["drift_release"]["speed"] > 230.0
                                           and s["drift_release"]["slip_deg"] < 5.0,
        "drift_settle_returns_to_top_speed": abs(s["drift_settle"]["speed"] - top) <= 0.03 * top,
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
        # A boost was due (the charge reached level 1, DriftCharge 1/3, while drifting) and the block took it away: one
        # drift end and no new boost across the blocked phase, the charge dropped and the handbrake silenced.
        "blocked_handbrake_cancels_the_drift_without_a_boost": s["drift_for_block"]["drifting"]
                                                                and drift_level(s["drift_for_block"]["drift_charge"]) >= 1
                                                                and ends.get("drift_blocked", {}).get("drift_off", 0)
                                                                    - ends.get("drift_for_block", {}).get("drift_off", 0) == 1
                                                                and ends.get("drift_blocked", {}).get("boost", 0)
                                                                    - ends.get("drift_for_block", {}).get("boost", 0) == 0
                                                                and s["drift_blocked"]["drift_charge"] == 0.0
                                                                and not s["drift_blocked"]["handbrake"],
        "drift_block_settle_returns_to_top_speed": abs(s["drift_block_settle"]["speed"] - top) <= 0.03 * top,
        "blocked_throttle_holds_still": t["blocked_throttle"]["max_speed"] < 0.5
                                        and s["blocked_throttle"]["throttle"] < 0.01
                                        and t["blocked_throttle"]["max_throttle"] == 0.0,
        "impulse_moves_the_ship": t["impulse"]["max_speed"] > 5.0,
        "reset_returns_at_rest": RESET.get("travelled", 0.0) > 1000.0
                                 and RESET.get("from_spawn", 1e9) < 100.0
                                 and RESET.get("speed_before", 0.0) > 5.0
                                 and s["reset"]["speed"] < 0.5 and s["reset"]["throttle"] < 0.01
                                 and t["reset"]["max_speed"] < 0.5
                                 and EVENTS.get("reset", 0) == 1
                                 # the ship the reset caught must be drifting, and the reset closes it in the same
                                 # tick: its on, its off sharing the reset's tick, then the reset, and nothing after
                                 and s["drift_before_reset"]["drifting"]
                                 and len(order) >= 3 and order_kinds()[-3:] == ["drift_on", "drift_off", "reset"]
                                 and order[-2] == ["drift_off", order[-1][1]],
        # One binding per delegate, and every delivery recorded as it came: a repeated pair of the same kind at the
        # same tick can only mean the plugin broadcast one event twice. And the run's final totals are the flown
        # phases' own, so a stray drift pair or a second boost outside the handbrake phases fails here: three drifts
        # (drift, drift_for_block, drift_before_reset) each ended once (the release, the block, the reset), one boost
        # (the release) and one reset.
        "events_delivered_once_each": not _repeated_deliveries()
                                      and (EVENTS.get("drift_on", 0), EVENTS.get("drift_off", 0),
                                           EVENTS.get("boost", 0), EVENTS.get("reset", 0)) == (3, 3, 1, 1),
        # The map has no floor, so there is no altitude to keep clear of; the ship must simply touch nothing.
        "flies_clear_without_contacts": EVENTS.get("contact", 0) == 0,
        # The runner's fixed step must be exactly 1/120 s: any other step means the physics and the phases are not
        # in step and the measured flight cannot be trusted. Missing data fails the check.
        "frame_time_kept_physics_in_step": abs(FRAME.get("min", 0.0) - 1.0 / 120.0) < 1e-6
                                           and abs(FRAME.get("max", 0.0) - 1.0 / 120.0) < 1e-6,
    }


flight_pie.run_phases("flight_smoke", MAP, PHASES, evaluate,
                      flight_pie.saved_path("FlightTests", "pie_flight_smoke.json"),
                      on_phase_start, on_phase_end=on_phase_end, on_tick=on_tick, expected_checks=25)
print("SCHEDULED pie_flight_smoke")
