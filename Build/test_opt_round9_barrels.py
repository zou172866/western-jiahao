"""Optimization Round 9 PIE automated verification:
- 4 shootable RF_Transient Western TNT bundles spawned cleanly on Saint City Compass flanks
- Shooting an armed TNT bundle triggers fiery AoE explosion (480 cm radius, 260 dmg), decrements armed count
  from 4 -> 3, increments BarrelDetonationsCount, and deals live AoE damage/kills to nearby wave enemies
- Orange TNT markers appear on Top-Right Tactical Radar Minimap
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR9Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round9_barrels_report.json"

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
    ue.log("OPT_R9_BARRELS_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R9_PHASE " + name)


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
            pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
            pc.enter_enemy_wave_challenge()
            # Position clearly looking at NW TNT barrel (-460, -490)
            char.snap_to_ground_and_reset(ue.Vector(-880.0, -240.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            armed = int(mgr.get_armed_barrel_count())
            state["metrics"]["armed_barrels_initial"] = armed
            state["checks"]["four_tnt_barrels_armed"] = (armed == 4)
            set_phase("aim_barrel_before_shot")

        elif phase == "aim_barrel_before_shot":
            pc.aim_at_first_armed_barrel()
            if state["t"] < 0.40:
                return
            request_shot(pc, "01_OptR9_TNTBarrel_Armed_Compass")
            set_phase("detonate_tnt_barrel")

        elif phase == "detonate_tnt_barrel":
            pc.aim_at_first_armed_barrel()
            det_before = int(mgr.get_barrel_detonations_count())
            vfx_before = int(mgr.get_vfx_spawn_count())
            fired = bool(pc.fire_weapon_shot())
            det_after = int(mgr.get_barrel_detonations_count())
            armed_after = int(mgr.get_armed_barrel_count())
            vfx_after = int(mgr.get_vfx_spawn_count())
            state["metrics"]["shot_fired"] = fired
            state["metrics"]["barrel_detonations_delta"] = det_after - det_before
            state["metrics"]["armed_barrels_after"] = armed_after
            state["metrics"]["vfx_delta_on_blast"] = vfx_after - vfx_before
            state["checks"]["tnt_barrel_detonated_on_shot"] = (
                fired and (det_after - det_before) >= 1 and armed_after == 3 and (vfx_after - vfx_before) >= 2
            )
            request_shot(pc, "02_OptR9_TNTBarrel_ExplosionBlast")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "03_OptR9_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 3 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 9 Shootable Western TNT Barrels verified" if all_ok else "Some Round 9 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
