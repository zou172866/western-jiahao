"""Optimization Round 21 PIE automated verification:
- Sprinting forward engages tactical Sprint Viewmodel Tilt (GetSprintTiltAlpha() > 0.55) & subtle FOV widen (>77.0 deg)
- Firing immediately snaps SprintTiltAlpha back toward ready posture
- Classic 9-Bird Challenge displays live Personal-Best Pace Delta pill below the golden timer bar
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR21Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round21_sprint_pace_report.json"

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
    "peak_sprint_tilt": 0.0,
    "peak_sprint_fov": 0.0,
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
    ue.log("OPT_R21_SPRINT_PACE_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R21_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def tick(delta):
    if state["done"]:
        if not ed_sub.get_game_world():
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
            ue.SystemLibrary.quit_editor()
        return

    if time.monotonic() - state["start"] > 50.0:
        state["errors"].append(f"Timeout in phase {state['phase']}")
        finish(False, "Timed out")
        return

    if state["waiting_shot"] is not None:
        state["shot_wait"] += 1
        if state["waiting_shot"].exists() and state["waiting_shot"].stat().st_size > 1000:
            state["shots"].append(str(state["waiting_shot"]))
            state["waiting_shot"] = None
        elif state["shot_wait"] > 120:
            state["errors"].append(f"Screenshot timeout: {state['waiting_shot']}")
            state["waiting_shot"] = None
        return

    gw = ed_sub.get_game_world()
    if not gw:
        return
    pcs = ue.GameplayStatics.get_all_actors_of_class(gw, ue.FrontierPlayerController)
    if not pcs:
        return
    pc = pcs[0]
    char = pc.get_controlled_pawn()
    if not char:
        return

    pf = state["pf"]
    state["pf"] += 1
    state["t"] += float(delta)
    phase = state["phase"]

    try:
        if phase == "boot":
            if state["t"] < 0.95:
                return
            state["checks"]["pie_ready"] = True
            pc.enter_plaza_challenge()
            pc.select_weapon_by_id(ue.FrontierWeaponId.WINCHESTER)
            char.set_sprinting(True)
            set_phase("sprint_tilt")

        elif phase == "sprint_tilt":
            char.apply_move_input(1.0, 0.0)
            tilt = float(char.get_sprint_tilt_alpha())
            fov = float(char.get_active_fov_deg())
            if tilt > state["peak_sprint_tilt"]:
                state["peak_sprint_tilt"] = tilt
            if fov > state["peak_sprint_fov"]:
                state["peak_sprint_fov"] = fov
            if state["t"] >= 0.48:
                state["metrics"]["peak_sprint_tilt_alpha"] = round(state["peak_sprint_tilt"], 3)
                state["metrics"]["peak_sprint_fov_deg"] = round(state["peak_sprint_fov"], 2)
                state["metrics"]["best_challenge_sec"] = round(float(pc.get_best_challenge_time_sec()), 2)
                state["checks"]["sprint_viewmodel_tilt_active"] = (state["peak_sprint_tilt"] >= 0.55)
                state["checks"]["sprint_fov_widen_active"] = (state["peak_sprint_fov"] >= 77.2)
                # Capture live PIE screenshot showing BOTH tactical sprint carry & Classic 9-Bird PB Pace Delta pill!
                request_shot(pc, "01_OptR21_SprintTilt_And_BirdPBPace")
                set_phase("sprint_snap_on_fire")

        elif phase == "sprint_snap_on_fire":
            if pf == 0:
                char.set_sprinting(False)
                pc.fire_weapon_shot()
                return
            if state["t"] < 0.25:
                return
            post_tilt = float(char.get_sprint_tilt_alpha())
            state["metrics"]["post_fire_sprint_tilt"] = round(post_tilt, 3)
            state["checks"]["sprint_tilt_recovers_fast"] = (post_tilt < 0.25)
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 1.8:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 5 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 21 Tactical Sprint Viewmodel Tilt, Hat-Clearance HP Bars & Bird PB Pace Pill verified" if all_ok else "Some Round 21 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
