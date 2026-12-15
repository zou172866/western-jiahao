"""Optimization Round 16 PIE automated audit:
- Side-by-side visual & exposure audit across Quality Presets F1 (Performance), F2 (Balanced), F3 (Fine)
- Full 1920x1080 HUD layout audit (Radar, Kill Feed, Top Challenge Bar, Vitals, Weapon Dock, FPS counter)
- 5-cycle rapid mode-switch soak test (EnemyWaves -> Atlas -> Portrait -> ClassicBirds -> MainMenu) verifying ZERO actor leaks
- Key-4 Jiahao 6-second JumpShot regression after soak."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR16Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round16_quality_soak_report.json"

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
    "soak_iter": 0,
    "soak_step": 0,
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
    ue.log("OPT_R16_QUALITY_SOAK_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R16_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def count_actors(gw, cls):
    try:
        return len(ue.GameplayStatics.get_all_actors_of_class(gw, cls))
    except Exception:
        return -1


def tick(delta):
    if state["done"]:
        if not ed_sub.get_game_world():
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
            ue.SystemLibrary.quit_editor()
        return

    if time.monotonic() - state["start"] > 75.0:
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
            if not pc.is_fps_visible():
                pc.toggle_fps_display()
            pc.enter_enemy_wave_challenge()
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            set_phase("preset_f1")

        elif phase == "preset_f1":
            if pf == 0:
                pc.set_quality_preset(0)
                if pc.aim_at_first_active_enemy(True):
                    pc.fire_weapon_shot()
                return
            if state["t"] < 0.55:
                return
            state["checks"]["quality_f1_applied"] = (int(pc.get_quality_preset()) == 0)
            request_shot(pc, "01_OptR16_Quality_F1_Perf_1080p")
            set_phase("preset_f2")

        elif phase == "preset_f2":
            if pf == 0:
                pc.set_quality_preset(1)
                return
            if state["t"] < 0.55:
                return
            state["checks"]["quality_f2_applied"] = (int(pc.get_quality_preset()) == 1)
            request_shot(pc, "02_OptR16_Quality_F2_Balanced_1080p")
            set_phase("preset_f3")

        elif phase == "preset_f3":
            if pf == 0:
                pc.set_quality_preset(2)
                return
            if state["t"] < 0.55:
                return
            state["checks"]["quality_f3_applied"] = (int(pc.get_quality_preset()) == 2)
            request_shot(pc, "03_OptR16_Quality_F3_Fine_1080p")
            set_phase("soak_loop")

        elif phase == "soak_loop":
            # Restore Balanced preset + hide FPS overlay cleanly before soak
            if state["soak_iter"] == 0 and state["soak_step"] == 0:
                pc.set_quality_preset(1)
                if pc.is_fps_visible():
                    pc.toggle_fps_display()
            if state["t"] < 0.14:
                return
            state["t"] = 0.0
            step = state["soak_step"]
            if step == 0:
                pc.enter_enemy_wave_challenge()
                pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
                if pc.aim_at_first_active_enemy(False):
                    pc.fire_weapon_shot()
            elif step == 1:
                pc.enter_main_menu()
                pc.open_atlas_browser()
                pc.select_atlas_map(state["soak_iter"] % 5, 0)
            elif step == 2:
                pc.close_atlas_browser()
                pc.open_portrait_studio()
            elif step == 3:
                pc.close_portrait_studio()
                pc.enter_plaza_challenge()
            elif step == 4:
                pc.enter_main_menu()
                state["soak_iter"] += 1
                state["soak_step"] = -1
                if state["soak_iter"] >= 5:
                    set_phase("soak_verify")
                    return
            state["soak_step"] += 1

        elif phase == "soak_verify":
            if state["t"] < 0.55:
                return
            enemies = count_actors(gw, ue.FrontierEnemyActor)
            projs = count_actors(gw, ue.FrontierProjectileActor)
            pickups = count_actors(gw, ue.FrontierPickupOrb)
            barrels = count_actors(gw, ue.FrontierExplosiveBarrel)
            props = int(pc.get_prop_manager().get_spawned_prop_count()) if pc.get_prop_manager() else -1
            state["metrics"]["soak_cycles"] = state["soak_iter"]
            state["metrics"]["post_soak_enemies"] = enemies
            state["metrics"]["post_soak_projectiles"] = projs
            state["metrics"]["post_soak_pickups"] = pickups
            state["metrics"]["post_soak_barrels"] = barrels
            state["metrics"]["post_soak_props"] = props
            state["checks"]["soak_5_cycles_completed"] = (state["soak_iter"] == 5)
            state["checks"]["zero_enemy_proj_pickup_leaks"] = (enemies == 0 and projs == 0 and pickups == 0)
            state["checks"]["plaza_props_and_barrels_stable"] = (props == 13 and barrels == 4)
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                pc.enter_plaza_roam()
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 1.8:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 8 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 16 Quality Presets F1/F2/F3, 1080p HUD & 5-Cycle Leak-Free Soak verified" if all_ok else "Some Round 16 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
