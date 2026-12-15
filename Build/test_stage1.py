"""Stage 1 PIE automated verification: MainMenu, grounded FPS walk/jump/crouch/sprint,
compass ramp ascent, saloon porch steps, Esc pause/resume/return/re-enter, and FP screenshots."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "Stage1Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "stage1_report.json"

level_sub = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed_sub = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)

state = {
    "phase": "boot",
    "frame": 0,
    "phase_frame": 0,
    "start": time.monotonic(),
    "done": False,
    "waiting_shot": None,
    "shot_wait_frames": 0,
    "shots": [],
    "metrics": {
        "walk_samples": [],
        "max_foot_gap_cm": -999.0,
        "min_foot_gap_cm": 999.0,
        "stuck_frames": 0,
    },
    "checks": {},
    "errors": [],
    "last_loc": None,
    "wp_idx": 0,
}

# Waypoints from street entrance (-1750, 0) -> West compass ramp -> Compass center ->
# around mid-street bunker -> Copper Sun Saloon porch steps (+3080, 50)
WAYPOINTS_TO_COMPASS = [
    (-900.0, 0.0, 90.0),
    (-620.0, 0.0, 80.0),
    (0.0, 0.0, 90.0),
]

WAYPOINTS_TO_PORCH = [
    (860.0, 0.0, 95.0),
    (1580.0, -420.0, 120.0),
    (2350.0, -160.0, 120.0),
    (2840.0, 50.0, 95.0),
    (3090.0, 50.0, 85.0),
]


def finish(ok, summary):
    payload = {
        "success": bool(ok),
        "summary": summary,
        "checks": state["checks"],
        "metrics": {k: v for k, v in state["metrics"].items() if k != "walk_samples"},
        "walk_sample_count": len(state["metrics"]["walk_samples"]),
        "walk_samples_preview": state["metrics"]["walk_samples"][::10][:40],
        "shots": state["shots"],
        "errors": state["errors"],
    }
    report_path.write_text(json.dumps(payload, indent=2, ensure_ascii=False), encoding="utf-8")
    ue.log("STAGE1_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["phase_frame"] = 0
    state["last_loc"] = None
    ue.log("STAGE1_PHASE " + name)


def request_shot(pc, game, name, with_ui=True):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    if with_ui:
        pc.capture_viewport_screenshot(out.as_posix(), True)
    else:
        ue.AutomationLibrary.take_high_res_screenshot(1600, 900, out.as_posix(), delay=0.1, force_game_view=True)
    state["waiting_shot"] = out
    state["shot_wait_frames"] = 0


def steer_and_walk(pc, char, target_x, target_y, sprint=True):
    loc = char.get_actor_location()
    dx = target_x - loc.x
    dy = target_y - loc.y
    dist = math.hypot(dx, dy)
    yaw = math.degrees(math.atan2(dy, dx))
    pc.set_control_rotation(ue.Rotator(pitch=0.0, yaw=yaw, roll=0.0))
    char.set_sprinting(sprint)
    char.apply_move_input(1.0, 0.0)
    return dist, loc


def record_walk_sample(char, tag):
    loc = char.get_actor_location()
    gap = float(char.get_foot_to_ground_gap_cm())
    grounded = bool(char.is_grounded_on_floor())
    eye_z = float(char.get_eye_world_z_cm())
    m = state["metrics"]
    if grounded and abs(gap) < 500.0:
        m["max_foot_gap_cm"] = max(m["max_foot_gap_cm"], gap)
        m["min_foot_gap_cm"] = min(m["min_foot_gap_cm"], gap)
    m["walk_samples"].append({
        "tag": tag,
        "x": round(loc.x, 1),
        "y": round(loc.y, 1),
        "z": round(loc.z, 1),
        "foot_z": round(loc.z - 91.0, 1),
        "eye_z": round(eye_z, 1),
        "gap": round(gap, 2),
        "grounded": grounded,
    })
    return loc, gap, grounded


def tick(dt):
    if state["done"]:
        if not ed_sub.get_game_world() or time.monotonic() - state["start"] > 140:
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return

    try:
        if time.monotonic() - state["start"] > 120:
            return finish(False, f"Timeout during phase {state['phase']}")

        game = ed_sub.get_game_world()
        if not game:
            return

        pc = ue.GameplayStatics.get_player_controller(game, 0)
        char = ue.GameplayStatics.get_player_character(game, 0)
        if not pc or not char:
            return

        # Wait for pending screenshot file to hit disk
        if state["waiting_shot"] is not None:
            f = state["waiting_shot"]
            state["shot_wait_frames"] += 1
            if f.exists() and f.stat().st_size > 16384:
                state["shots"].append(f.name)
                state["waiting_shot"] = None
                return
            if state["shot_wait_frames"] > 90:
                state["errors"].append(f"Screenshot timeout: {f.name}")
                state["waiting_shot"] = None
            return

        phase = state["phase"]
        pf = state["phase_frame"]
        state["frame"] += 1
        state["phase_frame"] += 1

        if phase == "boot":
            if pf < 20:
                return
            mode_val = pc.get_play_mode()
            cursor_val = bool(pc.get_editor_property("show_mouse_cursor"))
            paused_val = bool(ue.GameplayStatics.is_game_paused(game))
            state["checks"]["main_menu_initial"] = (
                mode_val == ue.FrontierPlayMode.MAIN_MENU
                and cursor_val is True
                and paused_val is False
            )
            state["metrics"]["main_menu_state"] = {
                "mode": str(mode_val),
                "cursor": cursor_val,
                "paused": paused_val,
                "pawn_class": char.get_class().get_name(),
                "pc_class": pc.get_class().get_name(),
            }
            request_shot(pc, game, "01_MainMenu", with_ui=True)
            set_phase("enter_plaza")

        elif phase == "enter_plaza":
            if pf == 0:
                pc.enter_plaza_roam()
                return
            if pf < 15:
                return
            loc, gap, grounded = record_walk_sample(char, "spawn")
            mode_val = pc.get_play_mode()
            cursor_val = bool(pc.get_editor_property("show_mouse_cursor"))
            paused_val = bool(ue.GameplayStatics.is_game_paused(game))
            state["checks"]["enter_plaza_state"] = (
                mode_val == ue.FrontierPlayMode.ROAM
                and cursor_val is False
                and paused_val is False
            )
            state["checks"]["spawn_grounded"] = (
                abs(loc.x + 1750.0) < 25.0
                and grounded
                and abs(gap) < 4.0
            )
            state["metrics"]["spawn"] = {
                "x": round(loc.x, 1),
                "y": round(loc.y, 1),
                "z": round(loc.z, 1),
                "eye_z": round(float(char.get_eye_world_z_cm()), 1),
                "gap_cm": round(gap, 2),
                "grounded": grounded,
            }
            request_shot(pc, game, "02_FP_StreetSpawn", with_ui=True)
            set_phase("test_look_jump_crouch")

        elif phase == "test_look_jump_crouch":
            if pf == 0:
                # Test mouse look degrees
                pc.apply_look_input_degrees(30.0, 10.0)
                rot = pc.get_control_rotation()
                state["checks"]["mouse_look"] = (abs(rot.yaw - 30.0) < 2.0 and abs(rot.pitch - 10.0) < 2.0)
                state["metrics"]["look_after_delta"] = {"yaw": round(rot.yaw, 2), "pitch": round(rot.pitch, 2)}
                # Reset facing +X and test jump
                pc.set_control_rotation(ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                state["jump_base_z"] = char.get_actor_location().z
                state["jump_max_z"] = state["jump_base_z"]
                char.trigger_jump_input()
                return
            loc = char.get_actor_location()
            state["jump_max_z"] = max(state["jump_max_z"], loc.z)
            if pf < 95:
                if pf > 15 and char.is_grounded_on_floor():
                    # Landed cleanly, test crouch now
                    state["metrics"]["jump_rise_cm"] = round(state["jump_max_z"] - state["jump_base_z"], 1)
                    state["checks"]["jump_and_land"] = state["metrics"]["jump_rise_cm"] > 110.0
                    set_phase("test_crouch")
                return
            state["metrics"]["jump_rise_cm"] = round(state["jump_max_z"] - state["jump_base_z"], 1)
            state["checks"]["jump_and_land"] = state["metrics"]["jump_rise_cm"] > 110.0 and char.is_grounded_on_floor()
            set_phase("test_crouch")

        elif phase == "test_crouch":
            if pf == 0:
                state["stand_eye_z"] = float(char.get_eye_world_z_cm())
                char.set_crouch_held(True)
                return
            if pf < 20:
                char.set_crouch_held(True)
                return
            if pf == 20:
                state["crouch_eye_z"] = float(char.get_eye_world_z_cm())
                char.set_crouch_held(False)
                return
            if pf < 38:
                char.set_crouch_held(False)
                return
            recovered_eye_z = float(char.get_eye_world_z_cm())
            drop = state["stand_eye_z"] - state["crouch_eye_z"]
            state["metrics"]["crouch"] = {
                "stand_eye_z": round(state["stand_eye_z"], 1),
                "crouch_eye_z": round(state["crouch_eye_z"], 1),
                "recovered_eye_z": round(recovered_eye_z, 1),
                "drop_cm": round(drop, 1),
            }
            state["checks"]["crouch_transition"] = drop > 35.0 and abs(recovered_eye_z - state["stand_eye_z"]) < 8.0
            state["wp_idx"] = 0
            set_phase("walk_to_compass")

        elif phase == "walk_to_compass":
            tx, ty, tol = WAYPOINTS_TO_COMPASS[state["wp_idx"]]
            dist, loc = steer_and_walk(pc, char, tx, ty, sprint=True)
            _, gap, grounded = record_walk_sample(char, "compass")
            if state["last_loc"] is not None:
                step_d = math.hypot(loc.x - state["last_loc"].x, loc.y - state["last_loc"].y)
                if pf > 5 and step_d < 0.5:
                    state["metrics"]["stuck_frames"] += 1
            state["last_loc"] = loc

            if dist <= tol:
                state["wp_idx"] += 1
                if state["wp_idx"] >= len(WAYPOINTS_TO_COMPASS):
                    char.set_sprinting(False)
                    pc.set_control_rotation(ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                    foot_z = loc.z - 91.0
                    state["metrics"]["compass_top"] = {
                        "x": round(loc.x, 1),
                        "y": round(loc.y, 1),
                        "foot_z": round(foot_z, 1),
                        "gap_cm": round(gap, 2),
                        "grounded": grounded,
                    }
                    state["checks"]["walk_up_compass"] = grounded and 55.0 <= foot_z <= 75.0 and abs(gap) < 5.0
                    request_shot(pc, game, "03_FP_CompassTop", with_ui=True)
                    set_phase("turn_back_inn")
            elif pf > 450:
                state["errors"].append(f"Failed to reach compass wp {state['wp_idx']} at ({loc.x:.1f},{loc.y:.1f})")
                state["checks"]["walk_up_compass"] = False
                set_phase("walk_to_porch")

        elif phase == "turn_back_inn":
            if pf == 0:
                pc.set_control_rotation(ue.Rotator(pitch=4.0, yaw=180.0, roll=0.0))
                return
            if pf == 8:
                request_shot(pc, game, "03b_FP_TurnBack_Inn", with_ui=True)
                state["wp_idx"] = 0
                set_phase("walk_to_porch")

        elif phase == "walk_to_porch":
            tx, ty, tol = WAYPOINTS_TO_PORCH[state["wp_idx"]]
            dist, loc = steer_and_walk(pc, char, tx, ty, sprint=True)
            _, gap, grounded = record_walk_sample(char, "porch")
            if state["last_loc"] is not None:
                step_d = math.hypot(loc.x - state["last_loc"].x, loc.y - state["last_loc"].y)
                if pf > 5 and step_d < 0.5:
                    state["metrics"]["stuck_frames"] += 1
            state["last_loc"] = loc

            if dist <= tol:
                state["wp_idx"] += 1
                if state["wp_idx"] >= len(WAYPOINTS_TO_PORCH):
                    char.set_sprinting(False)
                    pc.set_control_rotation(ue.Rotator(pitch=3.0, yaw=0.0, roll=0.0))
                    foot_z = loc.z - 91.0
                    state["metrics"]["saloon_porch"] = {
                        "x": round(loc.x, 1),
                        "y": round(loc.y, 1),
                        "foot_z": round(foot_z, 1),
                        "gap_cm": round(gap, 2),
                        "grounded": grounded,
                    }
                    state["checks"]["walk_to_saloon_porch"] = grounded and 34.0 <= foot_z <= 52.0 and abs(gap) < 5.0
                    request_shot(pc, game, "04_FP_SaloonPorch", with_ui=True)
                    set_phase("test_pause_flow")
            elif pf > 700:
                state["errors"].append(f"Failed to reach porch wp {state['wp_idx']} at ({loc.x:.1f},{loc.y:.1f},z={loc.z:.1f})")
                state["checks"]["walk_to_saloon_porch"] = False
                set_phase("test_pause_flow")

        elif phase == "test_pause_flow":
            if pf == 0:
                pc.toggle_pause()
                return
            if pf == 6:
                mode_val = pc.get_play_mode()
                cursor_val = bool(pc.get_editor_property("show_mouse_cursor"))
                paused_val = bool(ue.GameplayStatics.is_game_paused(game))
                state["checks"]["pause_state"] = (
                    mode_val == ue.FrontierPlayMode.PAUSED
                    and cursor_val is True
                    and paused_val is True
                )
                request_shot(pc, game, "05_PauseMenu", with_ui=True)
                set_phase("test_resume_and_reenter")

        elif phase == "test_resume_and_reenter":
            if pf == 0:
                pc.toggle_pause()
                state["resume_x0"] = char.get_actor_location().x
                state["resume_t"] = 0.0
                return
            if "resume_done" not in state:
                state["resume_t"] += dt
                # Walk backward (-X) from porch for 0.35s to prove controls resumed cleanly at any FPS
                pc.set_control_rotation(ue.Rotator(pitch=0.0, yaw=180.0, roll=0.0))
                char.apply_move_input(1.0, 0.0)
                if state["resume_t"] < 0.35:
                    return
                moved = abs(char.get_actor_location().x - state["resume_x0"])
                state["metrics"]["resume_move_cm"] = round(moved, 1)
                state["checks"]["resume_control"] = (
                    pc.get_play_mode() == ue.FrontierPlayMode.ROAM
                    and bool(pc.get_editor_property("show_mouse_cursor")) is False
                    and bool(ue.GameplayStatics.is_game_paused(game)) is False
                    and moved > 40.0
                )
                state["resume_done"] = True
                # Pause -> Return to Main Menu
                pc.pause_plaza()
                pc.execute_menu_action(2)
                state["menu_wait_t"] = 0.0
                return
            if "reenter_started" not in state:
                state["menu_wait_t"] += dt
                if state["menu_wait_t"] < 0.12:
                    return
                state["checks"]["return_to_menu"] = (
                    pc.get_play_mode() == ue.FrontierPlayMode.MAIN_MENU
                    and bool(pc.get_editor_property("show_mouse_cursor")) is True
                    and bool(ue.GameplayStatics.is_game_paused(game)) is False
                )
                # Re-enter plaza from Main Menu
                pc.execute_menu_action(0)
                state["reenter_started"] = True
                state["reenter_t"] = 0.0
                return
            state["reenter_t"] += dt
            pc.set_control_rotation(ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            char.apply_move_input(1.0, 0.0)
            if state["reenter_t"] < 0.35:
                return
            loc = char.get_actor_location()
            gap = float(char.get_foot_to_ground_gap_cm())
            state["metrics"]["reenter_after_walk"] = {
                "x": round(loc.x, 1),
                "y": round(loc.y, 1),
                "gap_cm": round(gap, 2),
                "grounded": bool(char.is_grounded_on_floor()),
            }
            state["checks"]["reenter_plaza"] = (
                pc.get_play_mode() in (ue.FrontierPlayMode.ROAM, ue.FrontierPlayMode.CHALLENGE)
                and bool(pc.get_editor_property("show_mouse_cursor")) is False
                and loc.x > -1700.0
                and char.is_grounded_on_floor()
            )
            request_shot(pc, game, "06_FP_Reentered", with_ui=True)
            set_phase("complete")

        elif phase == "complete":
            all_ok = all(state["checks"].values()) and len(state["checks"]) >= 9
            finish(all_ok, "Stage 1 PIE verification complete" if all_ok else "Some Stage 1 checks failed")

    except Exception:
        finish(False, traceback.format_exc())


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
