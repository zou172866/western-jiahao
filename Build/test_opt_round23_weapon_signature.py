"""Optimization Round 23 PIE automated verification:
- Revolver Deadeye 2.35x Headshot Crit deals ~136 damage on Boss headshot (vs old 116)
- Winchester Lever-Action Chamber Flick triggers LeverCycleAlpha > 0.75 on fire
- Gatling sustained burst builds GatlingHeatAlpha >= 0.45 & displays amber-crimson reticle heat bar
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR23Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round23_weapon_signature_report.json"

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
    "gat_shots": 0,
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
    ue.log("OPT_R23_WEAPON_SIG_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R23_PHASE " + name)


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

    if time.monotonic() - state["start"] > 50.0:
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
    pm = pc.get_prop_manager()
    if not mgr or not pm:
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
            shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
            if shrine_m:
                mloc = shrine_m.get_actor_location()
                mfwd = shrine_m.get_actor_forward_vector()
                char.snap_to_ground_and_reset(
                    ue.Vector(mloc.x + mfwd.x * 200.0, mloc.y + mfwd.y * 200.0, mloc.z + 80.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
            set_phase("summon_boss")

        elif phase == "summon_boss":
            if state["t"] < 0.25:
                return
            pc.trigger_plaza_interact()
            pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
            set_phase("revolver_deadeye")

        elif phase == "revolver_deadeye":
            boss = mgr.get_active_boss_enemy()
            if not boss:
                return
            if pf == 0:
                bloc = boss.get_actor_location()
                char.snap_to_ground_and_reset(
                    ue.Vector(bloc.x - 420.0, bloc.y, bloc.z + 20.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                return
            if state["t"] < 0.25:
                return
            hp_before = float(boss.get_current_hp())
            pc.aim_at_first_active_enemy(True)
            if pc.fire_weapon_shot():
                hp_after = float(boss.get_current_hp())
                dmg = hp_before - hp_after
                state["metrics"]["revolver_headshot_dmg"] = round(dmg, 1)
                state["checks"]["revolver_deadeye_235x_crit"] = (dmg >= 134.0)
                pc.select_weapon_by_id(ue.FrontierWeaponId.WINCHESTER)
                set_phase("winchester_lever")

        elif phase == "winchester_lever":
            if state["t"] < 0.25:
                return
            if pc.fire_weapon_shot():
                lever = float(char.get_lever_cycle_alpha())
                state["metrics"]["winchester_lever_alpha"] = round(lever, 3)
                state["checks"]["winchester_lever_flick_active"] = (lever >= 0.75)
                pc.select_weapon_by_id(ue.FrontierWeaponId.GATLING)
                state["gat_shots"] = 0
                set_phase("gatling_heat")

        elif phase == "gatling_heat":
            if pc.fire_weapon_shot():
                state["gat_shots"] += 1
            heat = float(pc.get_gatling_heat_alpha())
            if state["gat_shots"] >= 6 or state["t"] > 2.4:
                state["metrics"]["gatling_shots_fired"] = state["gat_shots"]
                state["metrics"]["gatling_heat_alpha"] = round(heat, 3)
                state["checks"]["gatling_heat_bar_active"] = (heat >= 0.45)
                request_shot(pc, "01_OptR23_GatlingHeatBar")
                set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 1.8:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 5 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 23 Revolver Deadeye 2.35x Crit, Winchester Lever Flick & Gatling Heat Bar verified" if all_ok else "Some Round 23 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
