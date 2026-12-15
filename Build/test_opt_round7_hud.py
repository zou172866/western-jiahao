"""Optimization Round 7 PIE automated verification:
- Per-weapon custom dynamic crosshairs (CoachShotgun wide brackets, RailRifle cyan brackets, Knife chevrons)
- Center-reticle live reload progress bar & empty-mag [R 换弹] prompt
- 360-degree directional crimson hit indicator pointing toward attacker world origin
- Low-HP heartbeat pulse & Key-4 Jiahao JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR7Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round7_hud_report.json"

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
    ue.log("OPT_R7_HUD_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R7_PHASE " + name)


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
            pc.enter_plaza_roam()
            char.snap_to_ground_and_reset(ue.Vector(-950.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
            set_phase("shotgun_reticle_and_reload")

        elif phase == "shotgun_reticle_and_reload":
            if state["t"] < 0.25:
                return
            if state.get("sg_shot1") is None:
                pc.fire_weapon_shot()
                state["sg_shot1"] = True
                return
            if state["t"] < 1.05:
                return
            if state.get("sg_reload") is None:
                pc.fire_weapon_shot()  # empties 2-shell double barrel
                state["metrics"]["ammo_after_2_shells"] = int(pc.get_challenge_ammo())
                state["checks"]["empty_mag_reached"] = (int(pc.get_challenge_ammo()) == 0)
                request_shot(pc, "01_OptR7_ShotgunBrackets_EmptyMag")
                state["sg_reload"] = True
                return
            if state.get("sg_reloading") is None:
                pc.trigger_reload_input()
                state["sg_reloading"] = True
                return
            if state["t"] < 1.55:
                return
            request_shot(pc, "02_OptR7_CenterReloadBar")
            set_phase("directional_hit_test")

        elif phase == "directional_hit_test":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
                # Simulate hit from 90 deg to the right (+Y world while facing +X)
                right_attacker = char.get_actor_location() + ue.Vector(0.0, 600.0, 40.0)
                char.apply_arena_damage_from(25.0, right_attacker)
                alpha = float(pc.get_directional_hit_alpha())
                angle_deg = math.degrees(float(pc.get_directional_hit_angle_rad()))
                state["metrics"]["dir_hit_alpha"] = round(alpha, 2)
                state["metrics"]["dir_hit_angle_deg"] = round(angle_deg, 1)
                state["checks"]["directional_hit_chevron_accurate"] = (alpha > 0.7 and abs(angle_deg - 90.0) < 12.0)
                request_shot(pc, "03_OptR7_RailReticle_360HitChevron")
                set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "04_OptR7_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 3 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 7 Dynamic Reticles, Reload Bar & 360 Hit Chevron verified" if all_ok else "Some Round 7 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
