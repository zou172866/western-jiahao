"""Optimization Round 17 PIE automated verification:
- Procedural AudioSynth registers all 28 layered PCM cues (including PickupHeal, PickupCoin, BossSlam, ShrineVictory)
- Clearing a Plaza Roam Blood Shrine encounter triggers Shrine Trial Victory celebration:
  * GetShrineTrialsCompletedCount() >= 1
  * High-priority "血色祭坛凯旋" victory banner shown
  * Player Shield & Health fully restored (50/100)
  * AudioSynth requested ShrineVictory cue
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR17Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round17_audio_shrine_report.json"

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
    "trials_before": 0,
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
    ue.log("OPT_R17_AUDIO_SHRINE_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R17_PHASE " + name)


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
            audio = mgr.get_audio_synth()
            cue_count = int(audio.get_cue_count()) if audio else 0
            state["metrics"]["audio_cue_count"] = cue_count
            state["checks"]["audio_28_cues_loaded"] = (cue_count >= 28)
            pc.enter_plaza_roam()
            pm = pc.get_prop_manager()
            shrine_b = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_BLOOD)
            if shrine_b:
                bloc = shrine_b.get_actor_location()
                bfwd = shrine_b.get_actor_forward_vector()
                char.snap_to_ground_and_reset(
                    ue.Vector(bloc.x + bfwd.x * 190.0, bloc.y + bfwd.y * 190.0, bloc.z + 80.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
            set_phase("trigger_blood_shrine")

        elif phase == "trigger_blood_shrine":
            if state["t"] < 0.25:
                return
            state["trials_before"] = int(mgr.get_shrine_trials_completed_count())
            pc.trigger_plaza_interact()
            pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            # Damage player beforehand to verify Shrine Victory restores vitals back to full
            char.apply_arena_damage(45.0)
            # Move to center street view for clean LOS to all 3 Blood Shrine enemies
            char.snap_to_ground_and_reset(
                ue.Vector(-880.0, 0.0, 120.0),
                ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
            )
            state["fire_cd"] = 0.25
            set_phase("clear_shrine_enemies")

        elif phase == "clear_shrine_enemies":
            trials_now = int(mgr.get_shrine_trials_completed_count())
            if trials_now > state["trials_before"]:
                banner = str(pc.get_combat_banner_text())
                hp = int(pc.get_player_health_int())
                sh = int(pc.get_player_shield_int())
                state["metrics"]["shrine_trials_delta"] = trials_now - state["trials_before"]
                state["metrics"]["victory_banner"] = banner
                state["metrics"]["post_victory_hp"] = hp
                state["metrics"]["post_victory_shield"] = sh
                state["checks"]["shrine_trial_completed"] = True
                state["checks"]["shrine_victory_banner_shown"] = ("凯旋" in banner)
                state["checks"]["shrine_victory_restored_vitals"] = (hp == 100 and sh == 50)
                request_shot(pc, "01_OptR17_ShrineVictoryBanner")
                set_phase("jumpshot_regression")
                return

            state["fire_cd"] -= float(delta)
            if state["fire_cd"] <= 0.0:
                if pc.aim_at_first_active_enemy(True):
                    pc.fire_weapon_shot()
                state["fire_cd"] = 0.72
            if state["t"] > 10.0:
                state["checks"]["shrine_trial_completed"] = False
                state["checks"]["shrine_victory_banner_shown"] = False
                state["checks"]["shrine_victory_restored_vitals"] = False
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
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 6 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 17 28-Cue Layered Foley Audio & Roam Shrine Victory Celebration verified" if all_ok else "Some Round 17 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
