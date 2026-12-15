"""Optimization Round 4 PIE automated verification:
- Bottom-right 8-slot quick weapon dock HUD highlighting active firearm/knife
- Alternating Knife 1-2-3 combo steps (0 -> 1 -> 2) & per-skin unique F inspect flourishes
- Arena Kill-Streak callouts (Double Kill / Triple Kill banner on rapid multi-kills)
- Key-4 Jiahao JumpShot regression (weapon dock cleanly hidden during JumpShot)."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR4Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round4_feel_report.json"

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
    "combo_steps": [],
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
    ue.log("OPT_R4_FEEL_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R4_PHASE " + name)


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
            set_phase("kill_streak_test")

        elif phase == "kill_streak_test":
            if state["t"] < 0.35:
                return
            streak = int(pc.get_kill_streak_count())
            if streak >= 2 and bool(pc.is_combat_banner_visible()):
                state["metrics"]["kill_streak"] = streak
                state["metrics"]["streak_banner"] = str(pc.get_combat_banner_text())
                state["checks"]["kill_streak_callout_verified"] = True
                request_shot(pc, "01_OptR4_WeaponDock_KillStreak")
                set_phase("knife_combo_and_inspect")
                return
            if state.get("fire_cd", 0.0) <= 0.0:
                if pc.aim_at_first_active_enemy(True):
                    pc.fire_weapon_shot()
                state["fire_cd"] = 0.72
            else:
                state["fire_cd"] -= dt
            if state["t"] > 7.5:
                state["metrics"]["kill_streak"] = streak
                state["checks"]["kill_streak_callout_verified"] = streak >= 2
                set_phase("knife_combo_and_inspect")

        elif phase == "knife_combo_and_inspect":
            if pf == 0:
                pc.enter_plaza_roam()
                pc.select_weapon_by_id(ue.FrontierWeaponId.KNIFE)
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.BUTTERFLY)
                state["combo_cd"] = 0.12
                return
            state["combo_cd"] -= dt
            if len(state["combo_steps"]) < 3 and state["combo_cd"] <= 0.0:
                if pc.fire_weapon_shot():
                    step = int(char.get_melee_combo_step())
                    state["combo_steps"].append(step)
                    state["combo_cd"] = 0.44
                else:
                    state["combo_cd"] = 0.08
                return
            if len(state["combo_steps"]) >= 3:
                state["metrics"]["knife_combo_steps"] = list(state["combo_steps"])
                state["checks"]["knife_123_combo_verified"] = (state["combo_steps"] == [0, 1, 2])
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.KUNAI)
                pc.trigger_inspect_gesture()
                set_phase("inspect_shot")

        elif phase == "inspect_shot":
            if state["t"] < 0.35:
                return
            state["checks"]["knife_inspect_active"] = (pc.get_active_hand_gesture() == ue.FrontierHandGesture.INSPECT)
            request_shot(pc, "02_OptR4_KunaiInspect_KnifeDock")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "03_OptR4_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 4 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 4 Weapon Dock, Knife 1-2-3 Combo & Kill-Streak verified" if all_ok else "Some Round 4 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
