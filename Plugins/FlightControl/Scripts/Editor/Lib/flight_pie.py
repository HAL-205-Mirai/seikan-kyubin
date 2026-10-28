"""Shared PIE driver: opens the test map and runs timed input phases against the player ship on the Slate post-tick.

The editor quits as soon as an -ExecutePythonScript script returns, so run_phases keeps the script alive before it
registers its callbacks, and with FLIGHT_QUIT_WHEN_DONE=1 quits the editor itself once the result is written (on
errors too), so a failed run reports instead of waiting for the runner's timeout.
"""
import builtins
import importlib
import json
import math
import os
import time
import traceback

import unreal

import save_guard
importlib.reload(save_guard)  # the editor keeps modules loaded between runs


# The player's saved settings (key bindings), set aside for every run.
SAVE_SLOTS = ("EnhancedInputUserSettings.sav",)
# Wall seconds PIE gets to spawn the player's pawn before the run fails.
PAWN_TIMEOUT_S = 90.0


def nose(pawn):
    """World forward of the control frame: the mesh yawed by MeshYawOffsetDeg, as FlightCoreMath::ControlToWorld."""
    return pawn.get_flight_forward()


def heading_change(a, b):
    """Signed heading change from a to b, deg, in [-180, 180): negative is a turn to the left."""
    return (b - a + 180.0) % 360.0 - 180.0


def saved_path(*parts):
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), *parts)


def _editor():
    return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def game_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()


def _pawn(world):
    return unreal.GameplayStatics.get_player_pawn(world, 0) if world else None


def sample(pawn):
    t = pawn.get_telemetry()
    body = pawn.get_body()  # the physics body, not the visible mesh that only shows the ship
    velocity = body.get_physics_linear_velocity()
    forward = nose(pawn)
    speed = velocity.length()
    cos = unreal.MathLibrary.dot_vector_vector(velocity, forward) / speed if speed > 1.0 else 1.0
    location = pawn.get_actor_location()
    com = body.get_center_of_mass()
    return {
        "alt": t.altitude_m, "speed": t.speed_ms, "v_speed": t.v_speed_ms,
        "pitch": t.pitch_deg, "roll": t.roll_deg, "landed": t.landed,
        "ang_speed": body.get_physics_angular_velocity_in_degrees().length(),
        "throttle": t.throttle, "max_pitch_rate": t.max_pitch_rate_deg,
        "sideslip": math.degrees(math.acos(max(-1.0, min(1.0, cos)))),
        "heading": math.degrees(math.atan2(forward.y, forward.x)),
        "location": [location.x, location.y, location.z],
        "com": [com.x, com.y, com.z],
        "visual_roll": t.visual_roll_deg, "visual_pitch": t.visual_pitch_deg,
        "class_name": pawn.get_class().get_name(),
    }


def _override(pawn, values):
    """values: FlightRawInput fields, applied while the phase runs; None restores the player."""
    raw = unreal.FlightRawInput()
    for key, value in (values or {}).items():
        raw.set_editor_property(key, value)
    pawn.set_debug_input_override(values is not None, raw)


def _set_background_throttle(enabled):
    """Returns the previous 'Use Less CPU when in Background' value, or None if unavailable.

    The settings class is not exposed to Python, so it is reached through its CDO path, and its
    property only answers to the raw C++ name (the snake_case alias does not exist).
    """
    perf = unreal.find_object(None, "/Script/UnrealEd.Default__EditorPerformanceSettings")
    if perf is None:
        return None
    try:
        previous = perf.get_editor_property("bThrottleCPUWhenNotForeground")
        perf.set_editor_property("bThrottleCPUWhenNotForeground", enabled)
        return previous
    except Exception:
        return None


def run_phases(name, map_path, phases, evaluate, result_path, on_phase_start=None, on_finish=None, on_tick=None):
    """Opens map_path, starts PIE and flies phases: [(phase_name, game_seconds, override dict or None)];
    evaluate(state) -> {check: bool}.

    on_tick(phase_name, pawn) runs on every editor tick while a phase is running, for checks that must hold
    throughout a phase rather than at its end.

    on_finish() runs once PIE end has been requested, before evaluate (clean-up whose result evaluate may check).
    The player's saved settings (SAVE_SLOTS) are set aside first, so every run flies with the defaults, and put
    back before on_finish runs.

    The result goes to the runner's FLIGHT_RESULT when it sets one, else to result_path; with
    FLIGHT_QUIT_WHEN_DONE=1 the editor quits once it is written.
    """
    unreal.EditorPythonScripting.set_keep_python_script_alive(True)  # the phases run after this script returns
    result_path = os.environ.get("FLIGHT_RESULT") or result_path
    if os.path.exists(result_path):
        os.remove(result_path)
    save_dir, backup_dir = saved_path("SaveGames"), saved_path("FlightTests", "save_backup")
    save_guard.backup(save_dir, backup_dir, SAVE_SLOTS)
    # A background editor is throttled to a few fps; phases use game time, this just keeps them fast.
    state = {"stage": "start", "samples": {}, "index": -1, "ticks": 0,
             "throttle": _set_background_throttle(False)}

    def finish(error=None):
        unreal.unregister_slate_post_tick_callback(state["handle"])
        if state["throttle"] is not None:
            _set_background_throttle(state["throttle"])
        if _editor().is_in_play_in_editor():
            _editor().editor_request_end_play()
        try:
            save_guard.restore(save_dir, backup_dir)
        except Exception:
            error = (error or "") + traceback.format_exc()
        if on_finish:
            try:
                on_finish()
            except Exception:
                error = (error or "") + traceback.format_exc()
        out = {"ok": False, "pawn_class": state.get("pawn_class"), "samples": state["samples"]}
        if error:
            out["error"] = error
        else:
            out["checks"] = evaluate(state)
            out["ok"] = all(out["checks"].values())
        try:
            os.makedirs(os.path.dirname(result_path), exist_ok=True)
            with open(result_path, "w", encoding="utf-8") as f:
                json.dump(out, f, indent=1, default=str)
        finally:
            # Quit even when the result could not be written, so the runner reports NO RESULT instead of a timeout.
            if os.environ.get("FLIGHT_QUIT_WHEN_DONE") == "1":
                unreal.SystemLibrary.quit_editor()

    def tick(_delta):
        try:
            if state["stage"] == "start":
                # Level editor work waits for the next ticks, after this script's call has unwound: opening a level
                # from the Python commandlet's call stack can crash UE 5.7.
                state["ticks"] += 1
                if state["ticks"] < 2:
                    return
                if not _editor().load_level(map_path):
                    raise RuntimeError("could not open %s" % map_path)
                _editor().editor_request_begin_play()
                state.update(stage="wait_pawn", wall=time.time())
                return
            world = game_world()
            pawn = _pawn(world)
            if state["stage"] == "wait_pawn":
                if pawn is not None:
                    state.update(stage="phases", pawn_class=pawn.get_class().get_name())
                elif time.time() - state["wall"] > PAWN_TIMEOUT_S:
                    raise RuntimeError("PIE pawn did not appear within %.0f s" % PAWN_TIMEOUT_S)
                return
            if pawn is None:
                raise RuntimeError("PIE ended before the phases finished")
            now = unreal.GameplayStatics.get_time_seconds(world)
            index = state["index"]
            if index >= 0 and now - state["t0"] < phases[index][1]:
                if on_tick:
                    on_tick(phases[index][0], pawn)
                return
            if index >= 0:
                state["samples"][phases[index][0]] = sample(pawn)
            index += 1
            if index == len(phases):
                _override(pawn, None)
                finish()
                return
            _override(pawn, phases[index][2])
            state.update(index=index, t0=now)
            if on_phase_start:
                on_phase_start(phases[index][0])
        except Exception:
            finish(traceback.format_exc())

    setattr(builtins, "_flight_pie_" + name, state)  # keep the state alive between ticks
    state["handle"] = unreal.register_slate_post_tick_callback(tick)
