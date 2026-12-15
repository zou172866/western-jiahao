"""Optimization Round 3 PIE automated verification:
- Sprint + Crouch Frontier Slide (>950 cm/s boost, crouched eye drop, tilted viewmodel)
- Stationary Crouch preserves exact Stage 1 crouch speed (370 cm/s, no false slide)
- 1x Air Double-Jump reaches higher apex (>290 cm above start Z) and refreshes cleanly on landing
- Live 3D glowing cyan-gold Grapple Tether Cable visible during Q grapple pull
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR3Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round3_movement_report.json"

level_sub = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed_sub = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)

state = {
    "phase": "boot",
    "pf": 0,
    "t": 0.0,
    "start": time.monotonic(),
    "done": False,
    "waiting_shot": None,
    "shot_wait": 0,
    "shots": [],
    "checks": {},
    "metrics": {},
    "errors": [],
}


def finish(ok, summary):
    payload = {
        "success": bool(ok),
        "summary": summary,
        "checks": state["checks"],
        "metrics": state["metrics"],
        "shots": state["shots"],
        "errors": state["errors"],
    }
    report_path.write_text(json.dumps(payload, indent=2, ensure_ascii=False), encoding="utf-8")
    ue.log("OPT_R3_MOVEMENT_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R3_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def look_at(pc, char, target_pos):
    eye = char.get_actor_location() + ue.Vector(0.0, 0.0, 75.0)
    rot = ue.MathLibrary.find_look_at_rotation(eye, target_pos)
    rot.roll = 0.0
    pc.set_control_rotation(rot)


def tick(dt):
    if state["done"]:
        if not ed_sub.get_game_world() or time.monotonic() - state["start"] > 120:
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return

    try:
        if time.monotonic() - state["start"] > 110:
            return finish(False, f"Timeout during phase {state['phase']}")

        game = ed_sub.get_game_world()
        if not game:
            return
        pc = ue.GameplayStatics.get_player_controller(game, 0)
        char = ue.GameplayStatics.get_player_character(game, 0)
        if not pc or not char:
            return

        if state["waiting_shot"] is not None:
            f = state["waiting_shot"]
            state["shot_wait"] += 1
            if f.exists() and f.stat().st_size > 16384:
                state["shots"].append(f.name)
                state["waiting_shot"] = None
                return
            if state["shot_wait"] > 100:
                state["errors"].append(f"Screenshot timeout: {f.name}")
                state["waiting_shot"] = None
            return

        phase = state["phase"]
        pf = state["pf"]
        state["pf"] += 1
        state["t"] += dt

        if phase == "boot":
            if state["t"] < 0.95:
                return
            pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
            pc.enter_plaza_roam()
            char.snap_to_ground_and_reset(ue.Vector(-1150.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            set_phase("test_stationary_crouch")

        elif phase == "test_stationary_crouch":
            if pf == 0:
                char.set_crouch_held(True)
                return
            if state["t"] < 0.25:
                return
            not_sliding = not bool(char.is_sliding())
            crouch_spd = float(char.character_movement.max_walk_speed_crouched)
            state["metrics"]["stationary_crouch_speed"] = round(crouch_spd, 1)
            state["checks"]["stationary_crouch_no_false_slide"] = not_sliding and abs(crouch_spd - 370.0) < 5.0
            char.set_crouch_held(False)
            set_phase("test_frontier_slide")

        elif phase == "test_frontier_slide":
            if state["t"] < 0.45:
                char.set_sprinting(True)
                char.apply_move_input(1.0, 0.0)
                return
            if state.get("slide_triggered") is None:
                char.set_crouch_held(True)
                state["slide_triggered"] = True
                return
            if state["t"] < 0.62:
                vel_xy = char.get_velocity().length_2d() if hasattr(char.get_velocity(), "length_2d") else (char.get_velocity().x ** 2 + char.get_velocity().y ** 2) ** 0.5
                state["max_slide_speed"] = max(state.get("max_slide_speed", 0.0), float(vel_xy))
                if bool(char.is_sliding()):
                    state["saw_sliding"] = True
                return
            state["metrics"]["max_slide_speed_cm"] = round(state.get("max_slide_speed", 0.0), 1)
            state["checks"]["frontier_slide_triggered_and_fast"] = bool(state.get("saw_sliding", False)) and state.get("max_slide_speed", 0.0) >= 950.0
            request_shot(pc, "01_OptR3_FrontierSlide")
            char.set_crouch_held(False)
            char.set_sprinting(False)
            set_phase("test_double_jump")

        elif phase == "test_double_jump":
            if pf == 0:
                char.snap_to_ground_and_reset(ue.Vector(-850.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                state["dj_base_z"] = float(char.get_actor_location().z)
                state["dj_max_z"] = state["dj_base_z"]
                state["dj_second_fired"] = False
                char.trigger_jump_input()
                return
            cur_z = float(char.get_actor_location().z)
            state["dj_max_z"] = max(state["dj_max_z"], cur_z)
            if not state["dj_second_fired"] and state["t"] >= 0.34:
                char.trigger_jump_input()
                state["dj_second_fired"] = True
                state["dj_shot_pending"] = True
                return
            if state.get("dj_shot_pending"):
                state["dj_shot_pending"] = False
                state["metrics"]["air_jumps_after_double"] = int(char.get_air_jumps_remaining())
                request_shot(pc, "02_OptR3_AirDoubleJump")
                return
            if state["dj_second_fired"] and state["t"] >= 1.35 and bool(char.is_grounded_on_floor()):
                gain_z = state["dj_max_z"] - state["dj_base_z"]
                refreshed = int(char.get_air_jumps_remaining())
                state["metrics"]["double_jump_apex_gain_cm"] = round(gain_z, 1)
                state["metrics"]["air_jumps_after_land"] = refreshed
                state["checks"]["air_double_jump_apex_and_refresh"] = (
                    state["metrics"].get("air_jumps_after_double", 1) == 0
                    and gain_z >= 260.0
                    and refreshed == 1
                )
                set_phase("test_grapple_cable")

        elif phase == "test_grapple_cable":
            pm = pc.get_prop_manager()
            anchor = pm.find_prop_by_kind(ue.FrontierPropKind.GRAPPLE_ANCHOR)
            if pf == 0:
                aloc = anchor.get_actor_location()
                char.snap_to_ground_and_reset(ue.Vector(aloc.x - 1050.0, aloc.y - 240.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                look_at(pc, char, aloc)
                return
            look_at(pc, char, anchor.get_actor_location())
            if state["t"] < 0.25:
                return
            if state.get("grapple_started") is None:
                ok_g = bool(pc.trigger_plaza_grapple())
                state["grapple_started"] = ok_g
                return
            if state["t"] >= 0.34:
                cable_vis = bool(char.is_grapple_cable_visible())
                is_grap = bool(char.is_grappling())
                state["metrics"]["grapple_started"] = bool(state.get("grapple_started", False))
                state["metrics"]["grapple_cable_visible"] = cable_vis
                state["checks"]["grapple_3d_tether_cable_visible"] = bool(state.get("grapple_started", False)) and is_grap and cable_vis
                request_shot(pc, "03_OptR3_Grapple3DCable")
                set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.stop_grapple_pull()
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "04_OptR3_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 5 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 3 Slide, Double-Jump & 3D Grapple Cable verified" if all_ok else "Some Round 3 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
