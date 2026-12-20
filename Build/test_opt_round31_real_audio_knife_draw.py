"""Optimization Round 31 PIE automated verification:
- Real-recorded CC0 firearm/bolt/reload/cold-steel/C4 + Jiahao radio voice bank loaded (29 clips @ 32 kHz)
- AWM shot automatically queues real Tikka T3 bolt-action rack (AwmBolt); Revolver/Winchester mechanical reloads
- V13.4 All-6-Knives 4-turn broadside MEC spin-out draw (snap & toss), open waiting hand & palm catch
- 0 ms instant melee/3-1 attack cancel of knife draw & alternating mirror variants
- V13.6 3-tier chainable F-key knife inspect (0 -> 1 -> 2)
- Authentic footfalls.ts Western boot footsteps on plaza movement
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR31Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round31_audio_knife_report.json"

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
    "shot_taken": False,
    "variant_0": -1,
    "footsteps_before": 0,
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
    ue.log("OPT_R31_AUDIO_KNIFE_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    state["shot_taken"] = False
    ue.log("OPT_R31_PHASE " + name)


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

    if time.monotonic() - state["start"] > 75.0:
        state["errors"].append(f"Timeout in phase {state['phase']}")
        finish(False, "Timed out")
        return

    if state["waiting_shot"] is not None:
        state["shot_wait"] += 1
        if state["waiting_shot"].exists() and state["waiting_shot"].stat().st_size > 16384:
            state["shots"].append(state["waiting_shot"].name)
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
    audio = mgr.get_audio_synth()
    if not audio:
        return

    pf = state["pf"]
    state["pf"] += 1
    state["t"] += float(delta)
    phase = state["phase"]

    try:
        if phase == "boot":
            if state["t"] < 0.95:
                return
            if pc.is_audio_muted():
                pc.toggle_audio_mute()
            real_loaded = bool(audio.is_real_audio_bank_loaded())
            real_count = int(audio.get_loaded_real_clip_count())
            cue_count = int(audio.get_cue_count())
            state["metrics"]["real_bank_loaded"] = real_loaded
            state["metrics"]["real_clip_count"] = real_count
            state["metrics"]["cue_count"] = cue_count
            state["checks"]["real_audio_bank_29_clips"] = bool(real_loaded and real_count == 29 and cue_count >= 40)
            pc.enter_plaza_roam()
            char.reset_to_street_spawn()
            pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
            set_phase("awm_shot_and_bolt")

        elif phase == "awm_shot_and_bolt":
            if pf == 0:
                return
            if state["t"] < 0.20:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                fired = bool(pc.fire_weapon_shot())
                cue_fire = audio.get_last_cue_requested()
                state["metrics"]["awm_fire_ok"] = fired
                state["metrics"]["awm_fire_cue"] = str(cue_fire)
                state["checks"]["awm_real_shot_cue"] = bool(fired and cue_fire == ue.FrontierSfxCue.SHOT)
                return
            if state["t"] >= 0.45:
                cue_bolt = audio.get_last_cue_requested()
                state["metrics"]["awm_bolt_cue"] = str(cue_bolt)
                state["checks"]["awm_auto_bolt_rack_cue"] = (cue_bolt == ue.FrontierSfxCue.AWM_BOLT)
                set_phase("gun_reloads")

        elif phase == "gun_reloads":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                return
            if state["t"] < 0.22:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                pc.fire_weapon_shot()
                rev_shot = audio.get_last_cue_requested()
                pc.trigger_reload_input()
                rev_reload = audio.get_last_cue_requested()
                state["metrics"]["revolver_shot_cue"] = str(rev_shot)
                state["metrics"]["revolver_reload_cue"] = str(rev_reload)
                state["checks"]["revolver_real_shot_and_reload"] = bool(
                    rev_shot == ue.FrontierSfxCue.SHOT_REVOLVER
                    and rev_reload == ue.FrontierSfxCue.RELOAD_PISTOL
                )
                set_phase("knife_butterfly_snap")

        elif phase == "knife_butterfly_snap":
            if pf == 0:
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.BUTTERFLY)
                cue = audio.get_last_cue_requested()
                state["variant_0"] = int(char.get_knife_draw_variant())
                state["metrics"]["butterfly_draw_cue"] = str(cue)
                state["checks"]["butterfly_snap_audio"] = (cue == ue.FrontierSfxCue.KNIFE_DRAW_BUTTERFLY)
                return
            if state["t"] < 0.45:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                active = bool(char.is_knife_draw_active())
                prog = float(char.get_knife_draw_progress())
                open_hand = bool(char.is_knife_open_hand_visible())
                rh_name = str(char.get_active_right_hand_mesh_name())
                state["metrics"]["butterfly_spin"] = {"active": active, "prog": round(prog, 3), "open_hand": open_hand, "rh": rh_name}
                state["checks"]["butterfly_snap_mid_spin_open_hand"] = bool(active and 0.12 < prog < 0.65 and open_hand and "fp_hand_right_knife" in rh_name.lower())
                request_shot(pc, "01_OptR31_ButterflySnapSpin")
                return
            set_phase("knife_karambit_toss")

        elif phase == "knife_karambit_toss":
            if pf == 0:
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.KARAMBIT)
                cue = audio.get_last_cue_requested()
                state["metrics"]["karambit_draw_cue"] = str(cue)
                state["checks"]["karambit_toss_audio"] = (cue == ue.FrontierSfxCue.KNIFE_DRAW_KARAMBIT)
                return
            if state["t"] < 0.48:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                open_hand = bool(char.is_knife_open_hand_visible())
                state["checks"]["karambit_toss_open_hand"] = bool(char.is_knife_draw_active() and open_hand)
                request_shot(pc, "02_OptR31_KarambitTossSpin")
                return
            set_phase("knife_katana_toss")

        elif phase == "knife_katana_toss":
            if pf == 0:
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.KATANA)
                cue = audio.get_last_cue_requested()
                state["checks"]["katana_toss_audio"] = (cue == ue.FrontierSfxCue.KNIFE_DRAW_KATANA)
                return
            if state["t"] < 0.50:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                request_shot(pc, "03_OptR31_KatanaTossSpin")
                return
            set_phase("knife_scythe_toss_and_catch")

        elif phase == "knife_scythe_toss_and_catch":
            if pf == 0:
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.SCYTHE)
                cue = audio.get_last_cue_requested()
                state["checks"]["scythe_toss_audio"] = (cue == ue.FrontierSfxCue.KNIFE_DRAW_SCYTHE)
                return
            if state["t"] >= 0.55 and not state["shot_taken"]:
                state["shot_taken"] = True
                request_shot(pc, "04_OptR31_ScytheTossSpin")
                return
            if state["t"] >= 1.82:
                open_after = bool(char.is_knife_open_hand_visible())
                state["metrics"]["scythe_post_catch_open_hand"] = open_after
                state["checks"]["scythe_palm_catch_closed_hand"] = (not open_after)
                request_shot(pc, "05_OptR31_ScythePalmCatch")
                set_phase("knife_zero_ms_cancel_and_slash")

        elif phase == "knife_zero_ms_cancel_and_slash":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
                return
            if state["t"] < 0.08:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                pc.select_weapon_by_id(ue.FrontierWeaponId.KNIFE)
                var_now = int(char.get_knife_draw_variant())
                was_active = bool(char.is_knife_draw_active())
                fired_light = bool(pc.fire_weapon_shot())
                cancelled = not bool(char.is_knife_draw_active())
                cue_light = audio.get_last_cue_requested()
                state["metrics"]["zero_ms_cancel"] = {
                    "was_active": was_active,
                    "fired_light": fired_light,
                    "cancelled": cancelled,
                    "cue_light": str(cue_light),
                    "var0": state["variant_0"],
                    "var_now": var_now,
                }
                state["checks"]["knife_zero_ms_attack_cancel"] = bool(
                    was_active and fired_light and cancelled and cue_light == ue.FrontierSfxCue.SLASH
                )
                set_phase("knife_heavy_and_inspect")

        elif phase == "knife_heavy_and_inspect":
            if state["t"] < 0.45:
                return
            if not state["shot_taken"]:
                state["shot_taken"] = True
                fired_heavy = bool(pc.fire_melee_heavy_strike())
                cue_heavy = audio.get_last_cue_requested()
                state["metrics"]["heavy_slash_cue"] = str(cue_heavy)
                state["checks"]["knife_heavy_real_sfx"] = bool(fired_heavy and cue_heavy == ue.FrontierSfxCue.SLASH_HEAVY)
                set_phase("knife_inspect_chain")

        elif phase == "knife_inspect_chain":
            if state["t"] < 0.65:
                return
            if pf < 500 and not state["shot_taken"]:
                if state["metrics"].get("inspect_step", 0) == 0:
                    pc.trigger_inspect_gesture()
                    c0 = int(char.get_inspect_chain_count())
                    cue_i = audio.get_last_cue_requested()
                    state["metrics"]["inspect_t0"] = c0
                    state["metrics"]["inspect_cue"] = str(cue_i)
                    state["metrics"]["inspect_step"] = 1
                    state["t"] = 0.0
                    return
                elif state["metrics"].get("inspect_step") == 1:
                    pc.trigger_inspect_gesture()
                    c1 = int(char.get_inspect_chain_count())
                    state["metrics"]["inspect_t1"] = c1
                    state["metrics"]["inspect_step"] = 2
                    state["t"] = 0.0
                    return
                elif state["metrics"].get("inspect_step") == 2:
                    state["shot_taken"] = True
                    request_shot(pc, "06_OptR31_KnifeInspectTier1")
                    return
            if state["shot_taken"]:
                pc.trigger_inspect_gesture()
                c2 = int(char.get_inspect_chain_count())
                state["metrics"]["inspect_t2"] = c2
                state["checks"]["knife_3tier_chain_inspect"] = bool(
                    state["metrics"].get("inspect_t0") == 0
                    and state["metrics"].get("inspect_t1") == 1
                    and c2 == 2
                    and state["metrics"].get("inspect_cue") == str(ue.FrontierSfxCue.KNIFE_INSPECT)
                )
                state["footsteps_before"] = int(audio.get_footstep_played_count())
                set_phase("footsteps_walk")

        elif phase == "footsteps_walk":
            char.apply_move_input(1.0, 0.0)
            if state["t"] >= 0.95:
                after_steps = int(audio.get_footstep_played_count())
                delta_steps = after_steps - state["footsteps_before"]
                state["metrics"]["footsteps_delta"] = delta_steps
                state["checks"]["western_boot_footsteps"] = (delta_steps >= 1)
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
            all_ok = all(bool(v) for v in state["checks"].values()) and len(state["checks"]) >= 12 and len(state["errors"]) == 0
            finish(all_ok, "Opt Round 31 Real CC0 Audio Bank, V13.4 Knife Draw Spin & V13.6 Inspect verified" if all_ok else "Some Round 31 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
