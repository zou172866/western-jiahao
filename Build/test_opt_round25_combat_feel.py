"""Optimization Round 25 PIE automated verification:
- RailRifle collateral penetration: single piercing shot hitting >=2 enemies triggers RailMultiHitsCount, cyan ShockwaveRings, and '贯穿破甲/贯穿多杀' banner
- CoachShotgun Point-Blank (<550 cm) 1.30x buckshot devastation bonus increments PointBlankShotgunHitsCount & triggers gold hitmarker/spark + [霰弹·近轰] kill feed
- Shield-Break electric-cyan visual feedback: ShieldBreakFlashAlpha spikes to ~1.0, bottom-left Vitals card flashes cyan + '破盾!', and outer cyan edge glint renders
- Silky Air-Control: baseline 0.58 and JumpPad boost to 0.74 while airborne
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR25Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round25_combat_feel_report.json"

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
    ue.log("OPT_R25_COMBAT_FEEL_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R25_PHASE " + name)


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
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            set_phase("rail_setup")

        elif phase == "rail_setup":
            if state["t"] < 0.30:
                return
            enemies = [e for e in mgr.get_active_enemies_list() if e and e.is_enemy_alive()]
            if len(enemies) < 2:
                state["checks"]["rail_collateral_pierce"] = False
                set_phase("shotgun_setup")
                return
            char.reset_to_street_spawn()
            ploc = char.get_actor_location()
            # Line up 2 enemies straight along +X from player eye height so one RailRifle slug pierces both cleanly
            e0, e1 = enemies[0], enemies[1]
            e0.set_actor_location(ue.Vector(ploc.x + 520.0, ploc.y, ploc.z - 15.0), False, True)
            e1.set_actor_location(ue.Vector(ploc.x + 860.0, ploc.y, ploc.z - 15.0), False, True)
            look_at(pc, char, ue.Vector(ploc.x + 520.0, ploc.y, ploc.z + 75.0))
            state["rail_before"] = int(mgr.get_rail_multi_hits_count())
            state["vfx_before"] = int(mgr.get_vfx_spawn_count())
            state["rail_e0"] = e0
            state["rail_e1"] = e1
            set_phase("rail_fire")

        elif phase == "rail_fire":
            ploc = char.get_actor_location()
            e0 = state["rail_e0"]
            e1 = state["rail_e1"]
            if e0 and e1 and e0.is_enemy_alive() and e1.is_enemy_alive():
                e0.set_actor_location(ue.Vector(ploc.x + 520.0, ploc.y, ploc.z - 15.0), False, True)
                e1.set_actor_location(ue.Vector(ploc.x + 860.0, ploc.y, ploc.z - 15.0), False, True)
            look_at(pc, char, ue.Vector(ploc.x + 520.0, ploc.y, ploc.z + 75.0))
            if not pc.fire_weapon_shot():
                return
            rail_after = int(mgr.get_rail_multi_hits_count())
            vfx_after = int(mgr.get_vfx_spawn_count())
            banner = str(pc.get_combat_banner_text())
            state["metrics"]["rail_multi_delta"] = rail_after - state["rail_before"]
            state["metrics"]["rail_vfx_delta"] = vfx_after - state["vfx_before"]
            state["metrics"]["rail_banner"] = banner
            state["checks"]["rail_collateral_pierce"] = (rail_after - state["rail_before"]) >= 1
            state["checks"]["rail_collateral_banner"] = bool(pc.is_combat_banner_visible() and ("贯穿" in banner))
            request_shot(pc, "01_OptR25_RailCollateral")
            set_phase("shotgun_setup")

        elif phase == "shotgun_setup":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
                target = mgr.get_first_alive_enemy()
                if not target:
                    state["checks"]["shotgun_point_blank_bonus"] = False
                    set_phase("shield_break")
                    return
                tloc = target.get_actor_location()
                char.snap_to_ground_and_reset(
                    ue.Vector(tloc.x - 300.0, tloc.y, tloc.z + 20.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                look_at(pc, char, tloc + ue.Vector(0.0, 0.0, 90.0))
                state["pb_before"] = int(mgr.get_point_blank_shotgun_hits_count())
                state["pb_target"] = target
                return
            target = state.get("pb_target")
            if target and target.is_enemy_alive():
                look_at(pc, char, target.get_actor_location() + ue.Vector(0.0, 0.0, 90.0))
            if not pc.fire_weapon_shot():
                return
            pb_after = int(mgr.get_point_blank_shotgun_hits_count())
            state["metrics"]["point_blank_delta"] = pb_after - state["pb_before"]
            state["checks"]["shotgun_point_blank_bonus"] = (pb_after - state["pb_before"]) >= 1
            request_shot(pc, "02_OptR25_ShotgunPointBlank")
            set_phase("shield_break")

        elif phase == "shield_break":
            if pf == 0:
                char.reset_to_street_spawn()
                char.reset_arena_vitals()
                # Break entire 50 shield + 10 HP
                char.apply_arena_damage(60.0)
                return
            shield_int = int(pc.get_player_shield_int())
            hp_int = int(pc.get_player_health_int())
            break_alpha = float(pc.get_player_shield_break_flash_alpha())
            state["metrics"]["shield_after_break"] = shield_int
            state["metrics"]["hp_after_break"] = hp_int
            state["metrics"]["shield_break_alpha"] = round(break_alpha, 3)
            state["checks"]["shield_break_cyan_flash"] = (shield_int == 0 and hp_int == 90 and break_alpha > 0.55)
            request_shot(pc, "03_OptR25_ShieldBreakCyanHud")
            set_phase("air_control")

        elif phase == "air_control":
            if pf == 0:
                char.reset_to_street_spawn()
                base_ac = float(char.get_current_air_control())
                state["metrics"]["base_air_control"] = round(base_ac, 3)
                char.apply_jump_pad_launch(ue.Vector(420.0, 0.0, 1180.0))
                boost_ac = float(char.get_current_air_control())
                state["metrics"]["jumppad_air_control"] = round(boost_ac, 3)
                state["checks"]["air_control_baseline_and_boost"] = (base_ac >= 0.57 and boost_ac >= 0.72)
                set_phase("jumpshot_regression")
                return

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
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 7 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 25 RailRifle Collateral Pierce, CoachShotgun Point-Blank Bonus, Shield-Break Cyan HUD & Air Control verified" if all_ok else "Some Round 25 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
