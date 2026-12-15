"""Optimization Round 14 PIE automated verification:
- Ballistic firearms eject brass shells (CoachShotgun x2, Revolver x1), Knife ejects 0
- Quick-swap weapon switch clamps cooldown (~0.14s) so Revolver fires immediately after CoachShotgun
- Switching weapons cancels an active reload cleanly without losing target weapon ammo
- Headshot triggers HeadshotStaggerAlpha > 0.75 on Boss/Humanoid rig
- Killing an enemy spawns expanding ShockwaveRing death burst (GetDeathBurstsSpawnedCount() >= 1)
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR14Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round14_combat_polish_report.json"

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
    "shells_0": 0,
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
    ue.log("OPT_R14_COMBAT_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R14_PHASE " + name)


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
            set_phase("knife_no_shell")

        elif phase == "knife_no_shell":
            if pf == 0:
                state["shells_0"] = int(mgr.get_shell_ejects_spawned_count())
                pc.select_weapon_by_id(ue.FrontierWeaponId.KNIFE)
                return
            if state["t"] < 0.22:
                return
            pc.fire_weapon_shot()
            after = int(mgr.get_shell_ejects_spawned_count())
            state["checks"]["knife_no_shells"] = (after == state["shells_0"])
            pc.select_weapon_by_id(ue.FrontierWeaponId.COACH_SHOTGUN)
            set_phase("shotgun_and_quickswap")

        elif phase == "shotgun_and_quickswap":
            if state["t"] < 0.22:
                return
            before = int(mgr.get_shell_ejects_spawned_count())
            fired = bool(pc.fire_weapon_shot())
            after = int(mgr.get_shell_ejects_spawned_count())
            state["metrics"]["shotgun_shells_delta"] = after - before
            state["checks"]["shotgun_double_shells"] = bool(fired and (after - before) == 2)
            # CoachShotgun has 0.62s cooldown; quick-swap to Revolver and fire in 0.18s!
            pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
            set_phase("quickswap_revolver")

        elif phase == "quickswap_revolver":
            if state["t"] < 0.18:
                return
            before = int(mgr.get_shell_ejects_spawned_count())
            fired = bool(pc.fire_weapon_shot())
            after = int(mgr.get_shell_ejects_spawned_count())
            state["metrics"]["quickswap_elapsed_s"] = round(state["t"], 3)
            state["checks"]["quickswap_under_old_cooldown"] = bool(fired and (after - before) == 1)
            # Trigger reload on Revolver, swap to AWM to verify clean reload cancel (TryShoot requires ReloadRemaining==0)
            was_reloading = bool(pc.trigger_reload_input())
            pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
            state["was_reloading"] = was_reloading
            set_phase("verify_reload_cancel")

        elif phase == "verify_reload_cancel":
            if state["t"] < 0.18:
                return
            awm_full = (int(pc.get_challenge_ammo()) == 5)
            awm_fired = bool(pc.fire_weapon_shot())
            state["checks"]["weapon_switch_cancels_reload"] = bool(state["was_reloading"] and awm_full and awm_fired)
            # Trigger Mountain Shrine via real Plaza Interact to summon Boss (750 HP) + Loader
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
            set_phase("summon_boss_shrine")

        elif phase == "summon_boss_shrine":
            if state["t"] < 0.25:
                return
            pc.trigger_plaza_interact()
            pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
            set_phase("headshot_stagger_setup")

        elif phase == "headshot_stagger_setup":
            if state["t"] < 0.30:
                return
            boss = mgr.get_active_boss_enemy()
            if not boss:
                state["checks"]["headshot_stagger_boss"] = False
                set_phase("kill_shockwave_setup")
                return
            bloc = boss.get_actor_location()
            char.snap_to_ground_and_reset(
                ue.Vector(bloc.x - 420.0, bloc.y - 30.0, bloc.z + 20.0),
                ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
            )
            set_phase("headshot_stagger_fire")

        elif phase == "headshot_stagger_fire":
            if state["t"] < 0.22:
                return
            pc.aim_at_first_active_enemy(True)
            fired = bool(pc.fire_weapon_shot())
            boss = mgr.get_active_boss_enemy()
            stagger = float(boss.get_headshot_stagger_alpha()) if boss else 0.0
            hs = int(mgr.get_last_shot_headshots())
            state["metrics"]["boss_headshot_stagger_alpha"] = round(stagger, 3)
            state["metrics"]["last_shot_headshots"] = hs
            state["checks"]["headshot_stagger_boss"] = bool(fired and hs >= 1 and stagger > 0.75)
            request_shot(pc, "01_OptR14_HeadshotStaggerAndShell")
            set_phase("kill_shockwave_setup")

        elif phase == "kill_shockwave_setup":
            if pf == 0:
                pc.enter_enemy_wave_challenge()
                pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
                return
            if state["t"] < 0.28:
                return
            target = mgr.get_first_alive_enemy()
            if target:
                tloc = target.get_actor_location()
                char.snap_to_ground_and_reset(
                    ue.Vector(tloc.x - 460.0, tloc.y, tloc.z + 20.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
            set_phase("kill_shockwave_fire")

        elif phase == "kill_shockwave_fire":
            if state["t"] < 0.20:
                return
            before = int(mgr.get_death_bursts_spawned_count())
            pc.aim_at_first_active_enemy(True)
            fired = bool(pc.fire_weapon_shot())
            after = int(mgr.get_death_bursts_spawned_count())
            state["metrics"]["death_bursts_delta"] = after - before
            state["checks"]["kill_shockwave_ring"] = bool(fired and (after - before) >= 1)
            request_shot(pc, "02_OptR14_KillShockwaveRing")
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
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 7 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 14 Headshot Stagger, Brass Shell Ejects, Death Shockwave Rings & Quick-Swap verified" if all_ok else "Some Round 14 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
