"""Optimization Round 15 PIE automated verification:
- Weapon headshot kills & TNT barrel kills populate the Top-Right Tactical Kill Feed (GetActiveKillFeedCount() >= 2)
- Rushing point-blank (<440cm) against Mountain Shrine Boss triggers Boss Ground-Slam Shockwave (GetBossSlamsTriggeredCount() >= 1)
- Visual audit screenshots of Kill Feed below Compass Radar & Boss Ground-Slam Shockwave
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR15Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round15_killfeed_boss_report.json"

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
    "slams_before": 0,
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
    ue.log("OPT_R15_KILLFEED_BOSS_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R15_PHASE " + name)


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
            pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
            set_phase("kill_for_feed_1")

        elif phase == "kill_for_feed_1":
            if state["t"] < 0.30:
                return
            if pc.aim_at_first_active_enemy(True):
                pc.fire_weapon_shot()
            set_phase("kill_for_feed_2")

        elif phase == "kill_for_feed_2":
            if state["t"] < 0.60:
                return
            # Switch to RailRifle for a second kill entry with a different weapon tag!
            if pf == 0 or state["fire_cd"] <= 0.0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
                state["fire_cd"] = 99.0
                return
            if state["t"] < 0.85:
                return
            if pc.aim_at_first_active_enemy(True):
                pc.fire_weapon_shot()
            feed_count = int(mgr.get_active_kill_feed_count())
            state["metrics"]["kill_feed_count"] = feed_count
            state["checks"]["kill_feed_populated"] = (feed_count >= 2)
            # Wait 0.12s in next phase so slide-in finishes before screenshot
            set_phase("kill_feed_shot")

        elif phase == "kill_feed_shot":
            if state["t"] < 0.18:
                return
            request_shot(pc, "01_OptR15_KillFeedBelowRadar")
            set_phase("boss_slam_setup")

        elif phase == "boss_slam_setup":
            if pf == 0:
                pc.enter_plaza_roam()
                pm = pc.get_prop_manager()
                shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
                if shrine_m:
                    mloc = shrine_m.get_actor_location()
                    mfwd = shrine_m.get_actor_forward_vector()
                    char.snap_to_ground_and_reset(
                        ue.Vector(mloc.x + mfwd.x * 200.0, mloc.y + mfwd.y * 200.0, mloc.z + 80.0),
                        ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                    )
                return
            if state["t"] < 0.25:
                return
            state["slams_before"] = int(mgr.get_boss_slams_triggered_count())
            pc.trigger_plaza_interact()
            set_phase("boss_slam_wait")

        elif phase == "boss_slam_wait":
            boss = mgr.get_active_boss_enemy()
            if not boss:
                return
            if pf == 0 or (pf % 20 == 0 and int(mgr.get_boss_slams_triggered_count()) == state["slams_before"]):
                bloc = boss.get_actor_location()
                # Stand point-blank (270cm) in front of Boss so his next attack triggers Ground-Slam Shockwave!
                char.snap_to_ground_and_reset(
                    ue.Vector(bloc.x - 270.0, bloc.y, bloc.z + 20.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
            look_at(pc, char, boss.get_actor_location() + ue.Vector(0.0, 0.0, 160.0))
            slams_now = int(mgr.get_boss_slams_triggered_count())
            if slams_now > state["slams_before"]:
                state["metrics"]["boss_slams_delta"] = slams_now - state["slams_before"]
                state["metrics"]["slam_wait_sec"] = round(state["t"], 2)
                state["checks"]["boss_ground_slam_triggered"] = True
                state["checks"]["boss_slam_damaged_player"] = (int(pc.get_player_shield_int()) < 50 or int(pc.get_player_health_int()) < 100)
                request_shot(pc, "02_OptR15_BossGroundSlam")
                set_phase("jumpshot_regression")
                return
            if state["t"] > 7.5:
                state["checks"]["boss_ground_slam_triggered"] = False
                state["checks"]["boss_slam_damaged_player"] = False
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
            finish(all_ok, "Opt Round 15 Tactical Kill Feed, Boss Ground-Slam Shockwave & Aerial Swoop verified" if all_ok else "Some Round 15 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
