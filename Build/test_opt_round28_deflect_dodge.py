"""Optimization Round 28 PIE automated verification:
- High-Noon Projectile Deflection/Intercept: shooting an incoming Boss fireball shatters it mid-air, restores +8 Shield, spawns cyan-gold shockwave VFX & shows '弹幕拦截' banner
- Agile Assassin Sidestep Dodge: hitting Wave-2 Stalker with a non-lethal Revolver shot triggers 820 cm/s lateral evasive dodge-step + departure spark
- VaultPortal Tactical Warp Polish: teleports to Street Spawn, restores +25 Shield, applies warp FOV surge & cyan arrival shockwave
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR28Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round28_deflect_dodge_report.json"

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
    ue.log("OPT_R28_DEFLECT_DODGE_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R28_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def look_at(pc, char, target_loc):
    eye = char.get_actor_location() + ue.Vector(0.0, 0.0, 75.0)
    d = target_loc - eye
    horiz = max(1.0, math.hypot(d.x, d.y))
    yaw = math.degrees(math.atan2(d.y, d.x))
    pitch = math.degrees(math.atan2(d.z, horiz))
    pc.set_control_rotation(ue.Rotator(pitch=pitch, yaw=yaw, roll=0.0))


def tick(delta):
    if state["done"]:
        if not ed_sub.get_game_world():
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
            ue.SystemLibrary.quit_editor()
        return

    if time.monotonic() - state["start"] > 60.0:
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
            pc.enter_plaza_roam()
            pm = pc.get_prop_manager()
            shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN) if pm else None
            if shrine_m:
                mloc = shrine_m.get_actor_location()
                mfwd = shrine_m.get_actor_forward_vector()
                char.snap_to_ground_and_reset(
                    ue.Vector(mloc.x + mfwd.x * 190.0, mloc.y + mfwd.y * 190.0, mloc.z + 80.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
            set_phase("spawn_boss_for_intercept")

        elif phase == "spawn_boss_for_intercept":
            if state["t"] < 0.22:
                return
            pc.trigger_plaza_interact()
            # Stand ~1150cm away from Boss so Boss fires 3-fireball barrage cleanly
            char.snap_to_ground_and_reset(ue.Vector(-520.0, 260.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            char.reset_arena_vitals()
            char.apply_arena_damage(25.0)  # Leave shield at 25/50 so intercept +8 shield is verifiable
            pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
            state["intercept_before"] = int(mgr.get_projectiles_intercepted_count())
            set_phase("wait_and_intercept_bolt")

        elif phase == "wait_and_intercept_bolt":
            if int(mgr.get_active_projectile_count()) > 0:
                bolt_loc = mgr.get_first_active_projectile_location()
                look_at(pc, char, bolt_loc)
                shield_before = int(pc.get_player_shield_int())
                if pc.fire_weapon_shot():
                    inc_after = int(mgr.get_projectiles_intercepted_count())
                    shield_after = int(pc.get_player_shield_int())
                    banner = str(pc.get_combat_banner_text())
                    if inc_after > state["intercept_before"]:
                        state["metrics"]["intercepted_delta"] = inc_after - state["intercept_before"]
                        state["metrics"]["shield_before_intercept"] = shield_before
                        state["metrics"]["shield_after_intercept"] = shield_after
                        state["metrics"]["intercept_banner"] = banner
                        state["checks"]["projectile_intercept_and_shield_gain"] = (
                            (inc_after - state["intercept_before"]) >= 1
                            and shield_after >= min(50, shield_before + 8)
                            and ("拦截" in banner)
                        )
                        request_shot(pc, "01_OptR28_ProjectileIntercept")
                        set_phase("setup_stalker_wave")
                        return
            if state["t"] > 7.5:
                state["checks"]["projectile_intercept_and_shield_gain"] = False
                set_phase("setup_stalker_wave")

        elif phase == "setup_stalker_wave":
            if pf == 0:
                pc.enter_enemy_wave_challenge()
                pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
                char.snap_to_ground_and_reset(ue.Vector(-880.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                return
            # Clear Wave 1 (4 enemies) quickly so Wave 2 spawns with Stalker
            if int(pc.get_challenge_wave_index()) >= 1 and int(pc.get_alive_enemy_count()) > 0:
                set_phase("test_stalker_dodge")
                return
            if pc.aim_at_first_active_enemy(True):
                pc.fire_weapon_shot()

        elif phase == "test_stalker_dodge":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                state["stalker"] = None
                for e in mgr.get_active_enemies_list():
                    if e and e.is_enemy_alive() and e.get_enemy_kind() == ue.FrontierEnemyKind.STALKER:
                        state["stalker"] = e
                        break
                if not state["stalker"]:
                    state["checks"]["stalker_agile_dodge"] = False
                    set_phase("test_vault_portal")
                    return
                sloc = state["stalker"].get_actor_location()
                char.snap_to_ground_and_reset(
                    ue.Vector(sloc.x - 420.0, sloc.y, sloc.z + 20.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                look_at(pc, char, sloc + ue.Vector(0.0, 0.0, 82.0))
                return
            stalker = state.get("stalker")
            if stalker and stalker.is_enemy_alive():
                look_at(pc, char, stalker.get_actor_location() + ue.Vector(0.0, 0.0, 82.0))
            if not pc.fire_weapon_shot():
                return
            dodges = int(stalker.get_dodges_triggered_count()) if stalker else 0
            dodging_now = bool(stalker.is_dodging()) if stalker else False
            state["metrics"]["stalker_dodges_triggered"] = dodges
            state["metrics"]["stalker_is_dodging_now"] = dodging_now
            state["checks"]["stalker_agile_dodge"] = (dodges >= 1 and dodging_now)
            request_shot(pc, "02_OptR28_StalkerAgileDodge")
            set_phase("test_vault_portal")

        elif phase == "test_vault_portal":
            if pf == 0:
                pc.enter_plaza_roam()
                char.reset_arena_vitals()
                char.apply_arena_damage(35.0)  # Shield -> 15/50
                pm = pc.get_prop_manager()
                portal = pm.find_prop_by_kind(ue.FrontierPropKind.VAULT_PORTAL) if pm else None
                if portal:
                    ploc = portal.get_actor_location()
                    char.snap_to_ground_and_reset(ue.Vector(ploc.x - 160.0, ploc.y + 120.0, ploc.z + 80.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                state["portal_used"] = False
                return
            if not state.get("portal_used"):
                if state["t"] < 0.22:
                    return
                sh_before = int(pc.get_player_shield_int())
                used = bool(pc.trigger_plaza_interact())
                sh_after = int(pc.get_player_shield_int())
                loc_after = char.get_actor_location()
                toast = str(pc.get_prop_toast_text())
                state["metrics"]["portal_used"] = used
                state["metrics"]["portal_shield_before"] = sh_before
                state["metrics"]["portal_shield_after"] = sh_after
                state["metrics"]["portal_arrival_x"] = round(float(loc_after.x), 1)
                state["metrics"]["portal_toast"] = toast
                state["checks"]["vault_portal_shield_and_warp"] = bool(used and float(loc_after.x) < -1400.0 and sh_after >= sh_before + 25 and ("护盾 +25" in toast))
                state["portal_used"] = True
                state["t"] = 0.0
                return
            if state["t"] >= 0.06:
                state["metrics"]["portal_warp_fov_deg"] = round(float(char.get_active_fov_deg()), 2)
                request_shot(pc, "03_OptR28_VaultPortalWarp")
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
            finish(all_ok, "Opt Round 28 High-Noon Projectile Intercept, Stalker Agile Dodge & VaultPortal Tactical Warp verified" if all_ok else "Some Round 28 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
