"""Optimization Round 29 PIE automated verification:
- Airborne Trickshot Bonus: firing while airborne deals 1.25x damage, increments AirborneTrickshotsCount, restores +10 Shield on aerial kill, logs [AWM·凌空] Kill Feed & displays '凌空绝杀' banner
- Sniper Scope Live Target-Lock Glow: aiming AWM ADS directly at an enemy head locks both IsScopeTargetLocked() & IsScopeHeadshotLocked() with luminous gold diamond + '锁定 · 爆头' reticle callout
- Peripheral Kinetic Speed Lines: Frontier Slide ramps SpeedLinesAlpha > 0.65 and paints clean radial corner speed streaks
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR29Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round29_air_scope_speed_report.json"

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
    ue.log("OPT_R29_AIR_SCOPE_SPEED_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R29_PHASE " + name)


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
            pc.set_script_aiming(True)
            set_phase("scope_target_lock")

        elif phase == "scope_target_lock":
            pc.aim_at_first_active_enemy(True)
            if state["t"] < 0.35:
                return
            locked = bool(pc.is_scope_target_locked())
            head_locked = bool(pc.is_scope_headshot_locked())
            zoom_a = float(pc.get_sniper_scope_overlay_alpha())
            state["metrics"]["scope_zoom_alpha"] = round(zoom_a, 3)
            state["metrics"]["scope_target_locked"] = locked
            state["metrics"]["scope_headshot_locked"] = head_locked
            state["checks"]["scope_headshot_target_lock"] = bool(zoom_a > 0.7 and locked and head_locked)
            request_shot(pc, "01_OptR29_ScopeHeadshotLock")
            set_phase("airborne_trickshot")

        elif phase == "airborne_trickshot":
            if pf == 0:
                pc.set_script_aiming(False)
                char.reset_arena_vitals()
                char.apply_arena_damage(20.0)  # Shield -> 30/50
                state["air_before"] = int(mgr.get_airborne_trickshots_count())
                char.apply_jump_pad_launch(ue.Vector(0.0, 0.0, 1250.0))
                return
            if state["t"] < 0.14:
                return
            pc.aim_at_first_active_enemy(True)
            if not pc.fire_weapon_shot():
                return
            air_after = int(mgr.get_airborne_trickshots_count())
            sh_after = int(pc.get_player_shield_int())
            banner = str(pc.get_combat_banner_text())
            state["metrics"]["airborne_trickshots_delta"] = air_after - state["air_before"]
            state["metrics"]["shield_after_air_kill"] = sh_after
            state["metrics"]["air_banner"] = banner
            state["checks"]["airborne_trickshot_kill_and_shield"] = (
                (air_after - state["air_before"]) >= 1
                and sh_after >= 40
                and ("凌空" in banner)
            )
            request_shot(pc, "02_OptR29_AirborneTrickshot")
            set_phase("slide_speed_lines")

        elif phase == "slide_speed_lines":
            if pf == 0:
                pc.enter_plaza_roam()
                char.reset_to_street_spawn()
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                char.trigger_frontier_slide()
                return
            if state["t"] < 0.16:
                return
            sl_alpha = float(pc.get_speed_lines_alpha())
            state["metrics"]["slide_speed_lines_alpha"] = round(sl_alpha, 3)
            state["checks"]["slide_kinetic_speed_lines"] = (sl_alpha >= 0.65)
            request_shot(pc, "03_OptR29_SlideSpeedLines")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 1.6:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 5 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 29 Sniper Target-Lock Glow, Airborne Trickshot Bonus & Peripheral Slide Speed Lines verified" if all_ok else "Some Round 29 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
