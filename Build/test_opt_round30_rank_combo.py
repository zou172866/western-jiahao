"""Optimization Round 30 PIE automated verification:
- Live Bottom-Right Kill-Streak Combo Chip ('连破 ×N' + depleting combo timer underline) renders cleanly above 8-slot weapon dock on consecutive rapid kills
- Per-Run Western Bounty Rank Medal ('S 级 · 黄金神枪手') appears cleanly on Finished screen after clearing 9-bird challenge
- Non-progression per-run reset verified when restarting a new run
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR30Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round30_rank_combo_report.json"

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
    ue.log("OPT_R30_RANK_COMBO_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R30_PHASE " + name)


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

    if time.monotonic() - state["start"] > 55.0:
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
    mgr = pc.get_challenge_manager()
    if not mgr:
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
            pc.enter_enemy_wave_challenge()
            pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
            set_phase("build_kill_streak")

        elif phase == "build_kill_streak":
            streak_now = int(pc.get_kill_streak_count())
            win_frac = float(pc.get_kill_streak_window_fraction())
            if streak_now >= 3 and win_frac > 0.35:
                state["metrics"]["active_kill_streak"] = streak_now
                state["metrics"]["kill_streak_window_frac"] = round(win_frac, 3)
                state["checks"]["kill_streak_combo_chip_active"] = True
                request_shot(pc, "01_OptR30_KillStreakComboChip")
                set_phase("clear_classic_for_s_rank")
                return
            if pc.aim_at_first_active_enemy(True):
                pc.fire_weapon_shot()

        elif phase == "clear_classic_for_s_rank":
            if pf == 0:
                pc.enter_plaza_challenge()
                pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
                return
            if pc.get_play_mode() == ue.FrontierPlayMode.FINISHED:
                rank_title = str(pc.get_run_rank_title())
                elapsed_s = float(pc.get_challenge_elapsed_sec())
                state["metrics"]["classic_finish_elapsed_s"] = round(elapsed_s, 2)
                state["metrics"]["classic_rank_title"] = rank_title
                state["checks"]["western_bounty_s_rank_earned"] = bool(pc.did_win_last_challenge() and ("S 级" in rank_title))
                request_shot(pc, "02_OptR30_FinishedSRankBounty")
                set_phase("verify_per_run_reset")
                return
            if pc.aim_at_first_active_drone():
                pc.fire_weapon_shot()

        elif phase == "verify_per_run_reset":
            if pf == 0:
                pc.enter_plaza_roam()
                state["metrics"]["streak_after_reset"] = int(pc.get_kill_streak_count())
                state["metrics"]["rank_after_reset"] = str(pc.get_run_rank_title())
                state["checks"]["non_progression_per_run_reset"] = (int(pc.get_kill_streak_count()) == 0 and str(pc.get_run_rank_title()) == "")
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 1.6:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 5 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 30 Live Kill-Streak Combo Chip & Per-Run Western Bounty S-Rank Medal verified" if all_ok else "Some Round 30 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
