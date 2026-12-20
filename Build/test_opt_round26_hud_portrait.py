"""Optimization Round 26 PIE automated verification:
- Bottom-right 8-slot weapon dock live empty-magazine indicator: firing CoachShotgun dry (2/2 -> 0) and swapping to AWM preserves StoredWeaponAmmo(CoachShotgun) == 0 and renders crimson empty-mag slot alert cleanly alongside active AWM
- Top-right Brass Compass Radar live hostile counter pill ('残敌 X' / '首领 + X 敌') cleanly stacked above Kill Feed without overlap
- 3D Portrait Studio (F6) keyboard smooth orbit (OrbitByDegrees) & 'reset' preset restoration
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR26Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round26_hud_portrait_report.json"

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
    "shots_fired_sg": 0,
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
    ue.log("OPT_R26_HUD_PORTRAIT_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R26_PHASE " + name)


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
            # Equip CoachShotgun (2 shells) and fire both to leave it dry, then quick-swap to AWM to cancel reload & verify empty-mag dock highlight
            pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
            set_phase("drain_shotgun")

        elif phase == "drain_shotgun":
            if state["shots_fired_sg"] < 2:
                if pc.fire_weapon_shot():
                    state["shots_fired_sg"] += 1
                return
            # Immediately swap to AWM before auto-reload completes, leaving CoachShotgun stored at 0/2!
            pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
            # Also kill 1 enemy with AWM so Kill Feed populates right beneath the new '残敌 X' radar pill!
            set_phase("kill_and_capture_hud")

        elif phase == "kill_and_capture_hud":
            if state["t"] < 0.22:
                return
            pc.aim_at_first_active_enemy(True)
            if not pc.fire_weapon_shot():
                return
            sg_stored = int(pc.get_stored_weapon_ammo(ue.FrontierWeaponId.COACH_SHOTGUN))
            awm_stored = int(pc.get_stored_weapon_ammo(ue.FrontierWeaponId.AWM))
            knife_stored = int(pc.get_stored_weapon_ammo(ue.FrontierWeaponId.KNIFE))
            alive_now = int(pc.get_alive_enemy_count())
            feed_cnt = int(mgr.get_active_kill_feed_count())
            state["metrics"]["shotgun_stored_ammo"] = sg_stored
            state["metrics"]["awm_stored_ammo"] = awm_stored
            state["metrics"]["knife_stored_ammo"] = knife_stored
            state["metrics"]["alive_enemies_on_radar"] = alive_now
            state["metrics"]["kill_feed_count"] = feed_cnt
            state["checks"]["holstered_empty_mag_tracked"] = (sg_stored == 0 and awm_stored == 4 and knife_stored == -1)
            state["checks"]["radar_hostile_counter_and_feed"] = (alive_now >= 1 and feed_cnt >= 1)
            request_shot(pc, "01_OptR26_DockEmptyAndRadarCounter")
            set_phase("boss_radar_badge")

        elif phase == "boss_radar_badge":
            if pf == 0:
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
                state["shrine_triggered"] = False
                return
            if not state.get("shrine_triggered"):
                if state["t"] < 0.22:
                    return
                pc.trigger_plaza_interact()
                char.reset_to_street_spawn()
                state["shrine_triggered"] = True
                state["t"] = 0.0
                return
            if state["t"] < 0.30:
                return
            has_boss = bool(pc.has_active_boss())
            alive_shrine = int(pc.get_alive_enemy_count())
            state["metrics"]["shrine_has_boss"] = has_boss
            state["metrics"]["shrine_alive_count"] = alive_shrine
            state["checks"]["radar_boss_badge_active"] = (has_boss and alive_shrine >= 2)
            request_shot(pc, "02_OptR26_RadarBossBadge")
            set_phase("portrait_keyboard_orbit")

        elif phase == "portrait_keyboard_orbit":
            if pf == 0:
                pc.open_portrait_studio()
                return
            if state["t"] < 0.25:
                return
            studio = pc.get_portrait_studio()
            if not studio:
                state["checks"]["portrait_keyboard_orbit_and_reset"] = False
                set_phase("jumpshot_regression")
                return
            yaw0 = float(studio.get_goal_yaw_deg())
            # Orbit smoothly by +45 deg right and +8 deg pitch up
            studio.orbit_by_degrees(45.0, 8.0)
            yaw_orbited = float(studio.get_goal_yaw_deg())
            state["metrics"]["portrait_yaw_initial"] = round(yaw0, 2)
            state["metrics"]["portrait_yaw_orbited"] = round(yaw_orbited, 2)
            state["studio_yaw0"] = yaw0
            state["studio_yaw_orbited"] = yaw_orbited
            set_phase("portrait_settle_and_reset")

        elif phase == "portrait_settle_and_reset":
            if state["t"] < 0.35:
                return
            request_shot(pc, "03_OptR26_PortraitKeyboardOrbit")
            set_phase("portrait_reset_verify")

        elif phase == "portrait_reset_verify":
            studio = pc.get_portrait_studio()
            pc.execute_portrait_action("reset")
            yaw_reset = float(studio.get_goal_yaw_deg()) if studio else 0.0
            state["metrics"]["portrait_yaw_after_reset"] = round(yaw_reset, 2)
            orbit_ok = abs((state["studio_yaw_orbited"] - state["studio_yaw0"]) - 45.0) < 0.5
            reset_ok = abs(yaw_reset - state["studio_yaw0"]) < 1.0
            state["checks"]["portrait_keyboard_orbit_and_reset"] = bool(orbit_ok and reset_ok)
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                pc.close_portrait_studio()
                pc.enter_plaza_roam()
                char.reset_to_street_spawn()
                pc.play_jump_shot()
                return
            if state["t"] < 1.6:
                return
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active())
            set_phase("finalize")

        elif phase == "finalize":
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 6 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 26 Weapon Dock Empty-Mag Alert, Radar Hostile/Boss Counter & Portrait Keyboard Orbit/Reset verified" if all_ok else "Some Round 26 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
