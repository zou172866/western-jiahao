"""Opt Round 32 PIE automated verification:
- Authentic Western impact SFX (Hit flesh <=0.12s, HitArmor, HitMelee, HeadshotCrit brass dink,
  EnemyDeath rimshot thump, PlayerHit, ShieldBreak) replacing old 430ms ringing sine chimes.
- Material-aware hit audio routing (Flesh -> Hit, Mech/Armor -> HitArmor, Knife -> HitMelee, Headshot -> HeadshotCrit).
- Ported WesternHumanoidMotion world-space foot-locked 2-Bone Leg IK + Two-Handed Grip Arm IK + Weaver glide:
  * Zero knee/ankle dislocation (GetMaxJointContinuityErrorCm() < 0.25 cm across all walking humanoids)
  * Real alternating foot lift during stride (GetCurrentFootLiftCm() > 1.5 cm)
  * Rifleman hands locked onto Grip (GetHandToGripMaxErrorCm() < 1.0 cm)
  * Clean ground contact & visual multi-frame close-up walking verification + Key-4 JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR32Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round32_hitsfx_walk_report.json"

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
    "metrics": {
        "max_joint_err_cm": 0.0,
        "max_foot_lift_cm": 0.0,
        "max_hand_grip_err_cm": 0.0,
        "max_floor_gap_cm": 0.0,
        "median_floor_gap_cm": 0.0,
        "max_anim_deg": 0.0,
        "sampled_humanoids": 0,
        "audio_durations": {},
    },
    "floor_gaps": [],
    "errors": [],
    "jumpshot_start_loc": None,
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
    ue.log("OPT_R32_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R32_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def look_at(pc, char, target_pos):
    eye = char.get_actor_location() + ue.Vector(0.0, 0.0, 64.0)
    rot = ue.MathLibrary.find_look_at_rotation(eye, target_pos)
    rot.roll = 0.0
    pc.set_control_rotation(rot)


def find_enemy_by_mesh(mgr, substr):
    for e in mgr.get_active_enemies_list():
        if e and e.is_enemy_alive() and substr in str(e.get_loaded_mesh_name()).lower():
            return e
    return None


def sample_humanoids(mgr):
    for e in mgr.get_active_enemies_list():
        if not e or not e.is_enemy_alive():
            continue
        mesh = str(e.get_loaded_mesh_name()).lower()
        if mesh in ("archon", "leviathan", "pulsar", "tesseract"):
            continue
        state["metrics"]["sampled_humanoids"] += 1
        state["metrics"]["max_joint_err_cm"] = round(
            max(state["metrics"]["max_joint_err_cm"], float(e.get_max_joint_continuity_error_cm())), 4
        )
        state["metrics"]["max_foot_lift_cm"] = round(
            max(state["metrics"]["max_foot_lift_cm"], float(e.get_current_foot_lift_cm())), 3
        )
        state["metrics"]["max_hand_grip_err_cm"] = round(
            max(state["metrics"]["max_hand_grip_err_cm"], float(e.get_hand_to_grip_max_error_cm())), 4
        )
        gap_val = float(e.get_floor_gap_cm())
        state["floor_gaps"].append(gap_val)
        state["metrics"]["max_floor_gap_cm"] = round(
            max(state["metrics"]["max_floor_gap_cm"], gap_val), 3
        )
        state["metrics"]["max_anim_deg"] = round(
            max(state["metrics"]["max_anim_deg"], float(e.get_last_procedural_bone_angle_deg())), 2
        )


def tick(dt):
    if state["done"]:
        if not ed_sub.get_game_world() or time.monotonic() - state["start"] > 130:
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return

    try:
        if time.monotonic() - state["start"] > 115:
            return finish(False, f"Timeout in phase {state['phase']}")

        game = ed_sub.get_game_world()
        if not game:
            return
        pc = ue.GameplayStatics.get_player_controller(game, 0)
        char = ue.GameplayStatics.get_player_character(game, 0)
        if not pc or not char:
            return
        mgr = pc.get_challenge_manager()
        audio = mgr.get_audio_synth() if mgr else None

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
            if state["t"] < 1.05:
                return
            set_phase("verify_audio_durations")

        elif phase == "verify_audio_durations":
            cue_count = int(audio.get_cue_count()) if audio else 0
            dur_hit = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.HIT)) if audio else 0.0
            dur_armor = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.HIT_ARMOR)) if audio else 0.0
            dur_melee = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.HIT_MELEE)) if audio else 0.0
            dur_hs = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.HEADSHOT_CRIT)) if audio else 0.0
            dur_death = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.ENEMY_DEATH)) if audio else 0.0
            dur_hurt = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.PLAYER_HIT)) if audio else 0.0
            dur_shield = float(audio.get_cue_duration_sec(ue.FrontierSfxCue.SHIELD_BREAK)) if audio else 0.0

            state["metrics"]["cue_count"] = cue_count
            state["metrics"]["audio_durations"] = {
                "hit": round(dur_hit, 3),
                "hit_armor": round(dur_armor, 3),
                "hit_melee": round(dur_melee, 3),
                "headshot_crit": round(dur_hs, 3),
                "enemy_death": round(dur_death, 3),
                "player_hit": round(dur_hurt, 3),
                "shield_break": round(dur_shield, 3),
            }
            state["checks"]["cue_count_and_bank_ok"] = bool(
                cue_count >= 47
                and audio
                and audio.is_real_audio_bank_loaded()
                and int(audio.get_loaded_real_clip_count()) == 29
            )
            state["checks"]["crisp_hit_no_ringing_bell"] = (
                0.055 <= dur_hit <= 0.120
                and 0.065 <= dur_armor <= 0.140
                and 0.110 <= dur_melee <= 0.200
            )
            state["checks"]["crisp_headshot_kill_hurt_durations"] = (
                0.140 <= dur_hs <= 0.230
                and 0.170 <= dur_death <= 0.260
                and 0.110 <= dur_hurt <= 0.190
                and 0.200 <= dur_shield <= 0.300
            )
            set_phase("wave1_walk_setup")

        elif phase == "wave1_walk_setup":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                pc.enter_enemy_wave_challenge()
                char.snap_to_ground_and_reset(ue.Vector(-520.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                return
            sample_humanoids(mgr)
            goblin = find_enemy_by_mesh(mgr, "goblin")
            if goblin:
                look_at(pc, char, goblin.get_actor_location() + ue.Vector(0.0, 0.0, 95.0))
            if state["t"] < 0.75:
                return
            set_phase("wave1_shot_a")

        elif phase == "wave1_shot_a":
            sample_humanoids(mgr)
            # Clean frame without mutating state
            request_shot(pc, "01_OptR32_GoblinWalkCloseA")
            set_phase("wave1_walk_wait_b")

        elif phase == "wave1_walk_wait_b":
            sample_humanoids(mgr)
            goblin = find_enemy_by_mesh(mgr, "goblin")
            if goblin:
                look_at(pc, char, goblin.get_actor_location() + ue.Vector(0.0, 0.0, 95.0))
            if state["t"] < 0.42:
                return
            set_phase("wave1_shot_b")

        elif phase == "wave1_shot_b":
            sample_humanoids(mgr)
            request_shot(pc, "02_OptR32_GoblinWalkCloseB")
            set_phase("wave1_raider_closeup")

        elif phase == "wave1_raider_closeup":
            sample_humanoids(mgr)
            raider = find_enemy_by_mesh(mgr, "raider") or find_enemy_by_mesh(mgr, "trooper")
            if pf == 0 and raider:
                rloc = raider.get_actor_location()
                fwd = raider.get_actor_forward_vector()
                cam_pos = rloc + fwd * 300.0 + ue.Vector(0.0, 0.0, 45.0)
                char.snap_to_ground_and_reset(cam_pos, ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                look_at(pc, char, rloc + ue.Vector(0.0, 0.0, 105.0))
                return
            if raider:
                look_at(pc, char, raider.get_actor_location() + ue.Vector(0.0, 0.0, 105.0))
            if state["t"] < 0.35:
                return
            set_phase("wave1_raider_shot")

        elif phase == "wave1_raider_shot":
            sample_humanoids(mgr)
            request_shot(pc, "03_OptR32_RaiderTrooperGunIK")
            set_phase("test_hit_routing")

        elif phase == "test_hit_routing":
            sample_humanoids(mgr)
            # Sub-step 1: Body hit on flesh enemy (goblin) -> HIT
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                flesh = find_enemy_by_mesh(mgr, "goblin")
                if flesh:
                    floc = flesh.get_actor_location()
                    char.snap_to_ground_and_reset(floc + ue.Vector(-320.0, 0.0, 40.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                    look_at(pc, char, floc + ue.Vector(0.0, 0.0, 82.0))
                return
            if state["t"] >= 0.45 and "flesh_body_hit_routes_hit" not in state["checks"]:
                flesh = find_enemy_by_mesh(mgr, "goblin")
                if flesh:
                    look_at(pc, char, flesh.get_actor_location() + ue.Vector(0.0, 0.0, 82.0))
                fired = bool(pc.fire_weapon_shot())
                cue = audio.get_last_cue_requested() if audio else None
                state["metrics"]["flesh_hit_cue"] = str(cue)
                state["checks"]["flesh_body_hit_routes_hit"] = bool(fired and cue == ue.FrontierSfxCue.HIT)
                # Reposition in front of Trooper for armored body hit test
                trooper = find_enemy_by_mesh(mgr, "trooper")
                if trooper:
                    tloc = trooper.get_actor_location()
                    char.snap_to_ground_and_reset(tloc + ue.Vector(-340.0, 0.0, 40.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                    look_at(pc, char, tloc + ue.Vector(0.0, 0.0, 96.0))
                return
            # Sub-step 2: Wait >= 0.55s for Revolver cooldown, then body hit armored enemy (trooper) -> HIT_ARMOR
            if state["t"] >= 1.05 and "armored_body_hit_routes_hit_armor" not in state["checks"]:
                trooper = find_enemy_by_mesh(mgr, "trooper")
                if trooper:
                    look_at(pc, char, trooper.get_actor_location() + ue.Vector(0.0, 0.0, 96.0))
                fired = bool(pc.fire_weapon_shot())
                cue = audio.get_last_cue_requested() if audio else None
                state["metrics"]["armor_hit_cue"] = str(cue)
                state["checks"]["armored_body_hit_routes_hit_armor"] = bool(fired and cue == ue.FrontierSfxCue.HIT_ARMOR)
                # Switch to Knife and step right in front of uninjured Raider for non-lethal HIT_MELEE test
                pc.select_weapon_by_id(ue.FrontierWeaponId.KNIFE)
                raider = find_enemy_by_mesh(mgr, "raider") or find_enemy_by_mesh(mgr, "trooper")
                if raider:
                    rloc = raider.get_actor_location()
                    char.snap_to_ground_and_reset(rloc + ue.Vector(-140.0, 0.0, 40.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                    look_at(pc, char, rloc + ue.Vector(0.0, 0.0, 92.0))
                return
            # Sub-step 3: Knife LMB slash on uninjured enemy -> HIT_MELEE
            if state["t"] >= 1.45 and "knife_slash_hit_routes_melee" not in state["checks"]:
                raider = find_enemy_by_mesh(mgr, "raider") or find_enemy_by_mesh(mgr, "trooper")
                if raider:
                    look_at(pc, char, raider.get_actor_location() + ue.Vector(0.0, 0.0, 92.0))
                fired = bool(pc.fire_weapon_shot())
                cue = audio.get_last_cue_requested() if audio else None
                state["metrics"]["melee_hit_cue"] = str(cue)
                state["checks"]["knife_slash_hit_routes_melee"] = bool(
                    fired and cue == ue.FrontierSfxCue.HIT_MELEE
                )
                set_phase("clear_to_wave2")

        elif phase == "clear_to_wave2":
            sample_humanoids(mgr)
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
                char.snap_to_ground_and_reset(ue.Vector(-840.0, 0.0, 120.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                return
            wave = int(pc.get_challenge_wave_index())
            if wave >= 1 and int(pc.get_alive_enemy_count()) > 0:
                set_phase("wave2_inspect")
                return
            if pf % 6 == 0 and int(pc.get_alive_enemy_count()) > 0:
                if pc.aim_at_first_active_enemy(True):
                    pc.fire_weapon_shot()

        elif phase == "wave2_inspect":
            sample_humanoids(mgr)
            loader = find_enemy_by_mesh(mgr, "loader") or find_enemy_by_mesh(mgr, "weaver")
            if pf == 0 and loader:
                lloc = loader.get_actor_location()
                fwd = loader.get_actor_forward_vector()
                char.snap_to_ground_and_reset(lloc + fwd * 430.0 + ue.Vector(0.0, 0.0, 50.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                look_at(pc, char, lloc + ue.Vector(0.0, 0.0, 120.0))
                return
            if loader:
                look_at(pc, char, loader.get_actor_location() + ue.Vector(0.0, 0.0, 120.0))
            if state["t"] < 0.70:
                return
            set_phase("wave2_shot")

        elif phase == "wave2_shot":
            sample_humanoids(mgr)
            request_shot(pc, "04_OptR32_Wave2_LoaderWeaverWalk")
            set_phase("boss_shrine_walk")

        elif phase == "boss_shrine_walk":
            pm = pc.get_prop_manager()
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.REVOLVER)
                pc.enter_plaza_roam()
                shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
                mloc = shrine_m.get_actor_location()
                mfwd = shrine_m.get_actor_forward_vector()
                char.snap_to_ground_and_reset(ue.Vector(mloc.x + mfwd.x * 220.0, mloc.y + mfwd.y * 220.0, mloc.z + 80.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                look_at(pc, char, mloc + ue.Vector(0.0, 0.0, 120.0))
                return
            if pf == 5:
                shrine_m = pm.find_prop_by_kind(ue.FrontierPropKind.SHRINE_MOUNTAIN)
                look_at(pc, char, shrine_m.get_actor_location() + ue.Vector(0.0, 0.0, 120.0))
                pc.trigger_plaza_interact()
                return
            sample_humanoids(mgr)
            boss = find_enemy_by_mesh(mgr, "boss")
            if pf == 10 and boss:
                bloc = boss.get_actor_location()
                bfwd = boss.get_actor_forward_vector()
                char.snap_to_ground_and_reset(bloc + bfwd * 520.0 + ue.Vector(0.0, 0.0, 60.0), ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
                look_at(pc, char, bloc + ue.Vector(0.0, 0.0, 185.0))
                return
            if boss:
                look_at(pc, char, boss.get_actor_location() + ue.Vector(0.0, 0.0, 185.0))
            if state["t"] < 1.10:
                return
            set_phase("boss_walk_shot")

        elif phase == "boss_walk_shot":
            sample_humanoids(mgr)
            request_shot(pc, "05_OptR32_BossWalkClose")
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                char.reset_to_street_spawn()
                state["jumpshot_start_loc"] = char.get_actor_location()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            vt = pc.get_view_target()
            poseable = vt.get_component_by_class(ue.PoseableMeshComponent) if vt else None
            bones = int(poseable.get_num_bones()) if poseable else 0
            state["checks"]["key4_jumpshot_active"] = bool(pc.is_jump_shot_active() and vt != char and bones >= 16)
            request_shot(pc, "06_OptR32_Key4_JumpShot")
            set_phase("jumpshot_finish")

        elif phase == "jumpshot_finish":
            if state["t"] < 4.4:
                return
            loc_dist = (char.get_actor_location() - state["jumpshot_start_loc"]).length()
            state["checks"]["key4_jumpshot_returned_cleanly"] = bool(
                (not pc.is_jump_shot_active())
                and pc.get_view_target() == char
                and loc_dist < 2.0
            )
            # Final IK structural assertions
            state["checks"]["zero_joint_dislocation_ik"] = (
                state["metrics"]["sampled_humanoids"] >= 20
                and state["metrics"]["max_joint_err_cm"] < 0.25
            )
            state["checks"]["real_foot_lift_stride"] = (state["metrics"]["max_foot_lift_cm"] > 1.5)
            state["checks"]["hands_locked_to_weapon_grip"] = (state["metrics"]["max_hand_grip_err_cm"] < 1.0)
            gaps = sorted(state["floor_gaps"])
            med_gap = gaps[len(gaps) // 2] if gaps else 999.0
            state["metrics"]["median_floor_gap_cm"] = round(med_gap, 3)
            state["checks"]["ground_contact_and_anim_ok"] = (
                med_gap < 3.0
                and state["metrics"]["max_anim_deg"] > 5.0
            )
            all_ok = all(state["checks"].values()) and len(state["checks"]) >= 12
            finish(all_ok, "Opt Round 32 Hit SFX & Enemy Foot-Locked IK Walk verified" if all_ok else "Some Round 32 checks failed")

    except Exception:
        finish(False, traceback.format_exc())


ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
level_sub.editor_request_begin_play()
