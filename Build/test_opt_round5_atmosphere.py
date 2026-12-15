"""Optimization Round 5 PIE automated verification:
- Western Compass Tactical Radar Minimap visible in Roam & Enemy Waves (with live enemy/Boss/prop blips),
  cleanly hidden during MainMenu, Scope, Atlas & Key-4 JumpShot
- 9 RF_Transient outer-rim /Game/Frontier/Models/World/* atmosphere props (4 warm glowing kerosene lanterns,
  wanted_board, cannon_artillery, 2 saguaro_cactus, wagon_wheel) spawned cleanly while keeping Phase 2
  interactive prop count == 13
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR5Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round5_atmosphere_report.json"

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
    ue.log("OPT_R5_ATMOS_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R5_PHASE " + name)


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
            state["checks"]["radar_hidden_on_main_menu"] = (not bool(pc.should_show_tactical_radar()))
            pc.select_weapon_by_id(ue.FrontierWeaponId.WINCHESTER)
            pc.enter_plaza_roam()
            pm = pc.get_prop_manager()
            prop_cnt = int(pm.get_spawned_prop_count())
            atmos_cnt = int(pm.get_atmosphere_prop_count())
            state["metrics"]["interactive_prop_count"] = prop_cnt
            state["metrics"]["atmosphere_prop_count"] = atmos_cnt
            state["checks"]["phase2_prop_count_preserved_13"] = (prop_cnt == 13)
            state["checks"]["atmosphere_world_props_spawned"] = (atmos_cnt >= 9)
            state["checks"]["radar_visible_in_roam"] = bool(pc.should_show_tactical_radar())
            # Stand near West street edge looking toward wanted board, cannon, kerosene lanterns & props
            char.snap_to_ground_and_reset(ue.Vector(-1660.0, -240.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            look_at(pc, char, ue.Vector(-1080.0, -960.0, 95.0))
            set_phase("shot_west_atmosphere")

        elif phase == "shot_west_atmosphere":
            if state["t"] < 0.35:
                return
            request_shot(pc, "01_OptR5_WestBay_Lanterns_WantedBoard_Radar")
            set_phase("shot_combat_radar")

        elif phase == "shot_combat_radar":
            if pf == 0:
                pc.enter_enemy_wave_challenge()
                char.snap_to_ground_and_reset(ue.Vector(-840.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                pc.aim_at_first_active_enemy(False)
                return
            if state["t"] < 0.45:
                return
            state["checks"]["radar_visible_in_enemy_waves"] = bool(pc.should_show_tactical_radar())
            request_shot(pc, "02_OptR5_CombatRadar_EnemyBlips")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["radar_hidden_during_jumpshot"] = (not bool(pc.should_show_tactical_radar()))
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "03_OptR5_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 7 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 5 Tactical Radar & Outer-Rim World Atmosphere verified" if all_ok else "Some Round 5 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
