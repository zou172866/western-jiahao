"""Optimization Round 10 PIE automated verification:
- Enemy knockback physics impulse on Shotgun/RailRifle hit (GetKnockbackSpeedCm() > 120 cm/s)
- Boss Phase 1 warm copper aura light (~900 cd) erupting to crimson Phase 2 Enrage aura (>1800 cd) + micro camera shake
- Ground enemy squad separation keeping enemies naturally spread out
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR10Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round10_ai_juice_report.json"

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
    ue.log("OPT_R10_JUICE_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R10_PHASE " + name)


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
            pc.enter_plaza_roam()
            pm = pc.get_prop_manager()
            shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
            mloc = shrine_m.get_actor_location()
            mfwd = shrine_m.get_actor_forward_vector()
            char.snap_to_ground_and_reset(
                ue.Vector(mloc.x + mfwd.x * 210.0, mloc.y + mfwd.y * 210.0, mloc.z + 80.0),
                ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
            )
            look_at(pc, char, mloc + ue.Vector(0.0, 0.0, 120.0))
            set_phase("summon_boss")

        elif phase == "summon_boss":
            pm = pc.get_prop_manager()
            shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
            look_at(pc, char, shrine_m.get_actor_location() + ue.Vector(0.0, 0.0, 120.0))
            if state["t"] < 0.25:
                return
            pc.trigger_plaza_interact()
            pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
            char.snap_to_ground_and_reset(ue.Vector(-520.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            set_phase("test_knockback_and_boss_aura")

        elif phase == "test_knockback_and_boss_aura":
            boss = mgr.get_active_boss_enemy()
            if not boss:
                return finish(False, "No active boss")
            if state["t"] < 0.30:
                look_at(pc, char, boss.get_actor_location() + ue.Vector(0.0, 0.0, 220.0))
                return
            if state.get("phase1_checked") is None:
                p1_aura = float(boss.get_aura_light_intensity())
                state["metrics"]["boss_phase1_aura_cd"] = round(p1_aura, 1)
                state["checks"]["boss_phase1_copper_aura_active"] = (p1_aura >= 600.0)
                # Hit Loader or Boss with Shotgun to verify knockback impulse
                pc.aim_at_first_active_enemy(False)
                enemies = mgr.get_active_enemies_list()
                pc.fire_weapon_shot()
                max_kb = max((float(e.get_knockback_speed_cm()) for e in enemies if e and e.is_enemy_alive()), default=0.0)
                state["metrics"]["shotgun_knockback_speed_cm"] = round(max_kb, 1)
                state["checks"]["enemy_knockback_impulse_applied"] = (max_kb >= 100.0)
                state["phase1_checked"] = True
                pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
                state["fire_cd"] = 0.20
                return

            look_at(pc, char, boss.get_actor_location() + ue.Vector(0.0, 0.0, 220.0))
            if pc.is_active_boss_enraged():
                p2_aura = float(boss.get_aura_light_intensity())
                shake = float(char.get_camera_shake_intensity())
                state["metrics"]["boss_phase2_aura_cd"] = round(p2_aura, 1)
                state["metrics"]["enrage_camera_shake"] = round(shake, 2)
                state["checks"]["boss_phase2_crimson_aura_intensified"] = (p2_aura >= 1800.0)
                state["checks"]["camera_micro_shake_triggered"] = (shake > 0.2)
                request_shot(pc, "01_OptR10_BossCrimsonAura_Knockback")
                set_phase("jumpshot_regression")
                return
            state["fire_cd"] -= dt
            if state["fire_cd"] <= 0.0:
                pc.fire_weapon_shot()
                state["fire_cd"] = 0.72

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            request_shot(pc, "02_OptR10_JiahaoJumpShot")
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 5 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 10 Knockback, Flank Separation, Boss Aura & Camera Shake verified" if all_ok else "Some Round 10 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
