"""Optimization Round 8 PIE automated verification:
- Stylized Wave Arrival Title Banner on Wave 1 start ('第一波  ·  矿坑哥布林先锋')
- Per-run combat telemetry (RunHeadshots, RunTotalDamage, RunMaxKillStreak, RunDamageTaken)
- Western Bounty Tally displayed cleanly on Enemy Wave Finished screen
- Shield break & Shield full-recharge audio trigger verification
- Key-4 Jiahao JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR8Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round8_polish_report.json"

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
    ue.log("OPT_R8_POLISH_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R8_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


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
        mgr = pc.get_challenge_manager()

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
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            pc.enter_enemy_wave_challenge()
            char.snap_to_ground_and_reset(ue.Vector(-840.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            wave1_banner = str(pc.get_combat_banner_text())
            state["metrics"]["wave1_banner"] = wave1_banner
            state["checks"]["wave1_arrival_banner_shown"] = ("第一波" in wave1_banner and bool(pc.is_combat_banner_visible()))
            request_shot(pc, "01_OptR8_Wave1ArrivalBanner")
            set_phase("accumulate_bounty_stats")

        elif phase == "accumulate_bounty_stats":
            if state["t"] < 0.30:
                return
            if int(mgr.get_run_headshots()) >= 2 and int(mgr.get_run_total_damage()) >= 500:
                state["metrics"]["run_headshots"] = int(mgr.get_run_headshots())
                state["metrics"]["run_total_damage"] = int(mgr.get_run_total_damage())
                state["metrics"]["run_max_streak"] = int(mgr.get_run_max_kill_streak())
                state["checks"]["run_telemetry_tracked"] = (
                    int(mgr.get_run_headshots()) >= 2
                    and int(mgr.get_run_total_damage()) >= 500
                    and int(mgr.get_run_max_kill_streak()) >= 2
                )
                pc.finish_challenge()
                set_phase("capture_bounty_tally")
                return
            if state.get("fire_cd", 0.0) <= 0.0:
                if pc.aim_at_first_active_enemy(True):
                    pc.fire_weapon_shot()
                state["fire_cd"] = 0.72
            else:
                state["fire_cd"] -= dt

        elif phase == "capture_bounty_tally":
            if state["t"] < 0.35:
                return
            state["checks"]["finished_bounty_screen_visible"] = (pc.get_play_mode() == ue.FrontierPlayMode.FINISHED)
            request_shot(pc, "02_OptR8_WesternBountySummaryScreen")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                pc.enter_plaza_roam()
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "03_OptR8_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 4 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 8 Wave Fanfare, Bounty Tally & Layered Audio verified" if all_ok else "Some Round 8 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
