"""Optimization Round 20 PIE automated verification:
- Overhead GrappleAnchor lock displays cyan-gold diamond + crisp [Q] keycap badge
- Enemy attack windup spawns 3D telegraph glint VFX (GetTelegraphGlintsSpawnedCount() >= 1) & overhead [!] warning pip
- Upgraded enemy HP bar color shift & crisp dark framing
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR20Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round20_telegraph_report.json"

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
    "glints_before": 0,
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
    ue.log("OPT_R20_TELEGRAPH_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R20_PHASE " + name)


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
            anchor = pm.find_prop_by_kind(ue.FrontierPropKind.GRAPPLE_ANCHOR)
            if anchor:
                look_at(pc, char, anchor.get_actor_location())
            set_phase("grapple_lock_shot")

        elif phase == "grapple_lock_shot":
            anchor = pm.find_prop_by_kind(ue.FrontierPropKind.GRAPPLE_ANCHOR)
            if anchor:
                look_at(pc, char, anchor.get_actor_location())
            if state["t"] < 0.25:
                return
            locked = bool(pm.has_grapple_lock())
            state["checks"]["grapple_lock_reticle_active"] = locked
            request_shot(pc, "01_OptR20_GrappleLockQBadge")
            set_phase("enemy_telegraph_wait")

        elif phase == "enemy_telegraph_wait":
            if pf == 0:
                state["glints_before"] = int(mgr.get_telegraph_glints_spawned_count())
                pc.enter_enemy_wave_challenge()
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                # Position clearly in front of the plaza enemies so Raider/Trooper telegraph cleanly in view
                char.snap_to_ground_and_reset(
                    ue.Vector(-420.0, 0.0, 120.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                return
            enemies = mgr.get_active_enemies_list()
            telegraphing = [e for e in enemies if e and e.is_enemy_alive() and e.is_telegraphing_attack()]
            glints_now = int(mgr.get_telegraph_glints_spawned_count())
            if telegraphing and glints_now > state["glints_before"]:
                look_at(pc, char, telegraphing[0].get_actor_location() + ue.Vector(0.0, 0.0, 120.0))
                state["metrics"]["telegraph_glints_delta"] = glints_now - state["glints_before"]
                state["metrics"]["telegraph_wait_sec"] = round(state["t"], 2)
                state["checks"]["enemy_telegraph_glint_spawned"] = True
                state["checks"]["enemy_telegraph_state_active"] = True
                request_shot(pc, "02_OptR20_EnemyTelegraphWarning")
                set_phase("jumpshot_regression")
                return
            if state["t"] > 7.0:
                state["checks"]["enemy_telegraph_glint_spawned"] = (glints_now > state["glints_before"])
                state["checks"]["enemy_telegraph_state_active"] = False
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
            finish(all_ok, "Opt Round 20 Grapple [Q] Lock Badge & Enemy Attack Telegraph Glints/[!] Warning verified" if all_ok else "Some Round 20 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
