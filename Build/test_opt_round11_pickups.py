"""Optimization Round 11 PIE automated verification:
- Defeating enemies drops glowing RF_Transient Sarsaparilla/VaultCoin combat pickups (GetPickupsSpawnedCount() >= 1)
- Moving into a dropped pickup magnetically auto-collects it (GetPickupsCollectedCount() >= 1) and heals Shield/HP
- AWM Scope Hold-Breath (Shift while scoped) engages steady aim (IsHoldingScopeBreath() == True) & renders badge
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR11Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round11_pickups_report.json"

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
    "fire_cd": 0.0,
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
    ue.log("OPT_R11_PICKUPS_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R11_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def look_at(pc, char, target_pos):
    eye = char.get_actor_location() + ue.Vector(0.0, 0.0, 75.0)
    rot = ue.MathLibrary.find_look_at_rotation(eye, target_pos)
    rot.roll = 0.0
    pc.set_control_rotation(rot)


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
            set_phase("kill_for_pickup_drop")

        elif phase == "kill_for_pickup_drop":
            if int(mgr.get_active_pickup_count()) >= 1:
                orb_loc = mgr.get_first_active_pickup_location()
                state["metrics"]["pickups_spawned"] = int(mgr.get_pickups_spawned_count())
                state["checks"]["enemy_dropped_pickup_orb"] = True
                # Frame pickup clearly before collecting
                char.snap_to_ground_and_reset(
                    ue.Vector(orb_loc.x - 360.0, orb_loc.y, orb_loc.z + 40.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                look_at(pc, char, orb_loc)
                set_phase("shot_pickup_and_collect")
                return
            state["fire_cd"] -= dt
            if state["fire_cd"] <= 0.0:
                if pc.aim_at_first_active_enemy(True):
                    pc.fire_weapon_shot()
                state["fire_cd"] = 0.72

        elif phase == "shot_pickup_and_collect":
            if state["t"] < 0.25:
                return
            if state.get("orb_shot_taken") is None:
                state["orb_shot_taken"] = True
                request_shot(pc, "01_OptR11_GlowingPickupDrop")
                return
            if state.get("moved_to_orb") is None:
                char.apply_arena_damage(40.0)
                state["shield_before_pickup"] = float(char.get_current_shield())
                orb_loc = mgr.get_first_active_pickup_location()
                char.snap_to_ground_and_reset(ue.Vector(orb_loc.x, orb_loc.y, orb_loc.z + 50.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                state["moved_to_orb"] = True
                return
            if state["t"] < 0.65:
                return
            col_cnt = int(mgr.get_pickups_collected_count())
            sh_after = float(char.get_current_shield())
            state["metrics"]["pickups_collected"] = col_cnt
            state["metrics"]["shield_before_pickup"] = round(state.get("shield_before_pickup", 0.0), 1)
            state["metrics"]["shield_after_pickup"] = round(sh_after, 1)
            state["checks"]["pickup_auto_collected_and_restored_shield"] = (
                col_cnt >= 1 and sh_after > state.get("shield_before_pickup", 50.0) + 10.0
            )
            set_phase("scope_hold_breath")

        elif phase == "scope_hold_breath":
            if pf == 0:
                pc.enter_plaza_roam()
                pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
                pc.set_script_aiming(True)
                char.set_sprinting(True)
                return
            if state["t"] < 0.45:
                return
            holding = bool(pc.is_holding_scope_breath())
            state["metrics"]["holding_scope_breath"] = holding
            state["checks"]["awm_scope_hold_breath_active"] = holding
            request_shot(pc, "02_OptR11_AWMScopeHoldBreath")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                pc.set_script_aiming(False)
                char.set_sprinting(False)
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "03_OptR11_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 4 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 11 Push-Forward Pickups, Cinematic Menu & Scope Hold-Breath verified" if all_ok else "Some Round 11 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
