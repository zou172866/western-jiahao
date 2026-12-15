"""Optimization Round 1 PIE automated verification:
- Confirms /Game/Frontier/Materials/M_FrontierVfxEmissive exists
- Verifies per-weapon 3D tracer beams (RailRifle cyan beam, Shotgun multi-pellet tracers,
  Gatling gold bolts, AWM amber sniper beam) & PlungerDetonator C4 shockwave explosion VFX
- Verifies floating 3D-projected damage numbers + golden headshot crit markers
- Verifies classic 9-bird challenge tracer compatibility & Key-4 Jiahao JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR1Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round1_vfx_report.json"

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
    ue.log("OPT_R1_VFX_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R1_PHASE " + name)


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
            vfx_mat_ok = (ue.load_object(None, "/Game/Frontier/Materials/M_FrontierVfxEmissive.M_FrontierVfxEmissive") is not None)
            state["checks"]["emissive_vfx_material_exists"] = bool(vfx_mat_ok)
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            pc.enter_enemy_wave_challenge()
            char.snap_to_ground_and_reset(ue.Vector(-840.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            set_phase("rail_headshot")

        elif phase == "rail_headshot":
            if state["t"] < 0.45:
                return
            if not pc.aim_at_first_active_enemy(True):
                return finish(False, "No alive enemy in wave 1 for RailRifle headshot")
            vfx_before = int(mgr.get_vfx_spawn_count())
            fired = bool(pc.fire_weapon_shot())
            vfx_after = int(mgr.get_vfx_spawn_count())
            popups = int(mgr.get_active_damage_popup_count())
            hs = int(mgr.get_last_shot_headshots())
            state["metrics"]["rail_fired"] = fired
            state["metrics"]["rail_vfx_delta"] = vfx_after - vfx_before
            state["metrics"]["rail_popups"] = popups
            state["metrics"]["rail_headshots"] = hs
            state["checks"]["rail_beam_vfx_spawned"] = fired and (vfx_after - vfx_before) >= 1
            state["checks"]["damage_popup_created"] = popups >= 1
            state["checks"]["headshot_crit_detected"] = hs >= 1
            request_shot(pc, "01_OptR1_RailBeam_HeadshotPopup")
            set_phase("shotgun_spread")

        elif phase == "shotgun_spread":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
                return
            if state["t"] < 0.70:
                return
            if int(pc.get_alive_enemy_count()) == 0:
                pc.enter_enemy_wave_challenge()
                return
            pc.aim_at_first_active_enemy(False)
            vfx_before = int(mgr.get_vfx_spawn_count())
            fired = bool(pc.fire_weapon_shot())
            vfx_after = int(mgr.get_vfx_spawn_count())
            state["metrics"]["shotgun_fired"] = fired
            state["metrics"]["shotgun_vfx_delta"] = vfx_after - vfx_before
            state["checks"]["shotgun_multi_tracer_spawned"] = fired and (vfx_after - vfx_before) >= 4
            request_shot(pc, "02_OptR1_Shotgun_Tracers")
            set_phase("gatling_burst")

        elif phase == "gatling_burst":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.GATLING)
                return
            if state["t"] < 0.80:
                return
            if int(pc.get_alive_enemy_count()) == 0:
                pc.enter_enemy_wave_challenge()
                return
            pc.aim_at_first_active_enemy(False)
            vfx_before = int(mgr.get_vfx_spawn_count())
            fired = bool(pc.fire_weapon_shot())
            vfx_after = int(mgr.get_vfx_spawn_count())
            state["metrics"]["gatling_fired"] = fired
            state["metrics"]["gatling_vfx_delta"] = vfx_after - vfx_before
            state["checks"]["gatling_tracer_spawned"] = fired and (vfx_after - vfx_before) >= 1
            request_shot(pc, "03_OptR1_Gatling_Tracers")
            set_phase("c4_explosion")

        elif phase == "c4_explosion":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.PLUNGER_DETONATOR)
                return
            if state["t"] < 0.55:
                return
            if int(pc.get_alive_enemy_count()) == 0:
                pc.enter_enemy_wave_challenge()
                return
            pc.aim_at_first_active_enemy(False)
            vfx_before = int(mgr.get_vfx_spawn_count())
            fired = bool(pc.fire_weapon_shot())
            vfx_after = int(mgr.get_vfx_spawn_count())
            popups = int(mgr.get_active_damage_popup_count())
            state["metrics"]["c4_fired"] = fired
            state["metrics"]["c4_vfx_delta"] = vfx_after - vfx_before
            state["metrics"]["c4_popups"] = popups
            state["checks"]["c4_explosion_vfx_spawned"] = fired and (vfx_after - vfx_before) >= 1
            request_shot(pc, "04_OptR1_C4_Explosion")
            set_phase("classic_awm_tracer")

        elif phase == "classic_awm_tracer":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
                pc.enter_plaza_challenge()
                return
            if state["t"] < 0.65:
                return
            pc.aim_at_first_active_drone()
            vfx_before = int(mgr.get_vfx_spawn_count())
            fired = bool(pc.fire_weapon_shot())
            vfx_after = int(mgr.get_vfx_spawn_count())
            state["metrics"]["awm_classic_fired"] = fired
            state["metrics"]["awm_classic_vfx_delta"] = vfx_after - vfx_before
            state["checks"]["classic_awm_tracer_ok"] = fired and (vfx_after - vfx_before) >= 1
            request_shot(pc, "05_OptR1_AWM_ClassicTracer")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                state["jumpshot_start_loc"] = char.get_actor_location()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            js_active = bool(pc.is_jump_shot_active())
            state["checks"]["jiahao_jumpshot_active"] = js_active
            request_shot(pc, "06_OptR1_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 1 VFX & Damage Popups verified" if all_ok else "Some checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
