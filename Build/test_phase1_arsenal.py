"""Phase 1 PIE automated verification:
- All 7 firearms (AWM + revolver, winchester, coach_shotgun, gatling, rail_rifle, plunger_detonator)
- Plunger Detonator 2-bone handle depression + fp_hand_left_plunger
- All 6 V1 Sundown knife skins + fp_hand_right_knife + fp_hand_left_open + slash
- First-person Thumbs-Down gesture (fp_hand_right_thumb) + clean auto-return
- Live Challenge combat kills using imported firearms
- Key-4 Jiahao 6-second JumpShot regression check while holding imported weapons/knives."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "Phase1Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "phase1_arsenal_report.json"

level_sub = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed_sub = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)

FIREARM_CASES = [
    ("AWM", ue.FrontierWeaponId.AWM, "awm_clean", "fp_hand_left", "fp_hand_right", 5, "01_P1_AWM"),
    ("Revolver", ue.FrontierWeaponId.REVOLVER, "revolver", "fp_hand_left_open", "fp_hand_right", 6, "02_P1_Revolver"),
    ("Winchester", ue.FrontierWeaponId.WINCHESTER, "winchester", "fp_hand_left", "fp_hand_right", 8, "03_P1_Winchester"),
    ("CoachShotgun", ue.FrontierWeaponId.COACH_SHOTGUN, "coach_shotgun", "fp_hand_left", "fp_hand_right", 2, "04_P1_CoachShotgun"),
    ("Gatling", ue.FrontierWeaponId.GATLING, "gatling", "fp_hand_left", "fp_hand_right", 40, "05_P1_Gatling"),
    ("RailRifle", ue.FrontierWeaponId.RAIL_RIFLE, "rail_rifle", "fp_hand_left", "fp_hand_right", 4, "06_P1_RailRifle"),
    ("PlungerDetonator", ue.FrontierWeaponId.PLUNGER_DETONATOR, "plunger_detonator", "fp_hand_left_plunger", "fp_hand_right_open", 3, "07_P1_PlungerDetonator"),
]

KNIFE_CASES = [
    ("Butterfly", ue.FrontierKnifeSkinId.BUTTERFLY, "butterfly", "08a_P1_Knife_Butterfly"),
    ("Karambit", ue.FrontierKnifeSkinId.KARAMBIT, "karambit", "08b_P1_Knife_Karambit"),
    ("Katana", ue.FrontierKnifeSkinId.KATANA, "katana", "08c_P1_Knife_Katana"),
    ("Kunai", ue.FrontierKnifeSkinId.KUNAI, "kunai", None),
    ("Phase", ue.FrontierKnifeSkinId.PHASE, "phase", None),
    ("Scythe", ue.FrontierKnifeSkinId.SCYTHE, "scythe", "08d_P1_Knife_Scythe"),
]

state = {
    "phase": "boot",
    "pf": 0,
    "t": 0.0,
    "idx": 0,
    "start": time.monotonic(),
    "done": False,
    "waiting_shot": None,
    "shot_wait": 0,
    "shots": [],
    "checks": {},
    "metrics": {"firearms": {}, "knives": {}},
    "errors": [],
    "fire_cd": 0.0,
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
    ue.log("PHASE1_ARSENAL_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("PHASE1_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def tick(dt):
    if state["done"]:
        if not ed_sub.get_game_world() or time.monotonic() - state["start"] > 150:
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return

    try:
        if time.monotonic() - state["start"] > 130:
            return finish(False, f"Timeout during phase {state['phase']}")

        game = ed_sub.get_game_world()
        if not game:
            return
        pc = ue.GameplayStatics.get_player_controller(game, 0)
        char = ue.GameplayStatics.get_player_character(game, 0)
        if not pc or not char:
            return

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
            if state["t"] < 0.5:
                return
            pc.enter_plaza_roam()
            set_phase("firearms")

        elif phase == "firearms":
            if state["idx"] >= len(FIREARM_CASES):
                all_guns = all(v.get("ok", False) for v in state["metrics"]["firearms"].values())
                state["checks"]["all_7_firearms_loaded"] = all_guns and len(state["metrics"]["firearms"]) == 7
                state["idx"] = 0
                set_phase("knives")
                return

            label, wid, exp_mesh, exp_lh, exp_rh, exp_mag, shot_name = FIREARM_CASES[state["idx"]]
            if pf == 0:
                pc.select_weapon_by_id(wid)
                return
            if state["t"] < 0.28:
                return
            if wid == ue.FrontierWeaponId.PLUNGER_DETONATOR and pf < 1000:
                fired = bool(pc.fire_weapon_shot())
                depress = float(char.get_plunger_depress_alpha())
                state["metrics"]["plunger_fired"] = fired
                state["metrics"]["plunger_depress_alpha"] = round(depress, 3)
                state["checks"]["plunger_handle_depress"] = fired and depress > 0.5
                state["pf"] = 1000

            mesh_name = str(char.get_active_weapon_mesh_name())
            lh_name = str(char.get_active_left_hand_mesh_name())
            rh_name = str(char.get_active_right_hand_mesh_name())
            max_ammo = int(pc.get_active_weapon_max_ammo())
            ok = (
                bool(char.has_loaded_active_weapon_mesh())
                and exp_mesh in mesh_name.lower()
                and exp_lh in lh_name.lower()
                and exp_rh in rh_name.lower()
                and max_ammo == exp_mag
            )
            state["metrics"]["firearms"][label] = {
                "ok": ok,
                "mesh": mesh_name,
                "left_hand": lh_name,
                "right_hand": rh_name,
                "max_ammo": max_ammo,
            }
            if not ok:
                state["errors"].append(f"Firearm mismatch {label}: mesh={mesh_name} lh={lh_name} rh={rh_name} mag={max_ammo}")
            request_shot(pc, shot_name)
            state["idx"] += 1
            state["pf"] = 0
            state["t"] = 0.0

        elif phase == "knives":
            if state["idx"] >= len(KNIFE_CASES):
                all_knives = all(v.get("ok", False) for v in state["metrics"]["knives"].values())
                state["checks"]["all_6_v1_knives_loaded"] = all_knives and len(state["metrics"]["knives"]) == 6
                set_phase("thumbs_down")
                return

            label, sid, exp_mesh, shot_name = KNIFE_CASES[state["idx"]]
            if pf == 0:
                pc.select_knife_skin_by_id(sid)
                return
            if state["t"] < 0.25:
                return
            if state["idx"] == 0:
                pc.fire_weapon_shot()  # trigger melee slash
            mesh_name = str(char.get_active_weapon_mesh_name())
            lh_name = str(char.get_active_left_hand_mesh_name())
            rh_name = str(char.get_active_right_hand_mesh_name())
            ok = (
                bool(pc.is_active_weapon_melee())
                and bool(char.has_loaded_active_weapon_mesh())
                and exp_mesh in mesh_name.lower()
                and "fp_hand_left_open" in lh_name.lower()
                and "fp_hand_right_knife" in rh_name.lower()
            )
            state["metrics"]["knives"][label] = {
                "ok": ok,
                "mesh": mesh_name,
                "left_hand": lh_name,
                "right_hand": rh_name,
            }
            if not ok:
                state["errors"].append(f"Knife mismatch {label}: mesh={mesh_name} lh={lh_name} rh={rh_name}")
            if shot_name:
                request_shot(pc, shot_name)
            state["idx"] += 1
            state["pf"] = 0
            state["t"] = 0.0

        elif phase == "thumbs_down":
            if pf == 0:
                pc.trigger_thumbs_down_gesture()
                return
            if state["t"] < 0.72:
                return
            gest = pc.get_active_hand_gesture()
            rh = str(char.get_active_right_hand_mesh_name())
            lh = str(char.get_active_left_hand_mesh_name())
            state["checks"]["thumbs_down_active"] = (
                gest == ue.FrontierHandGesture.THUMBS_DOWN
                and "fp_hand_right_thumb" in rh.lower()
                and "fp_hand_left_open" in lh.lower()
            )
            state["metrics"]["thumbs_down"] = {"right_hand": rh, "left_hand": lh}
            request_shot(pc, "09_P1_ThumbsDown")
            set_phase("thumbs_down_return")

        elif phase == "thumbs_down_return":
            if state["t"] < 1.1:
                return
            gest = pc.get_active_hand_gesture()
            rh = str(char.get_active_right_hand_mesh_name())
            state["checks"]["thumbs_down_restored"] = (
                gest == ue.FrontierHandGesture.NONE
                and "fp_hand_right_knife" in rh.lower()
            )
            set_phase("combat_multiweapon")

        elif phase == "combat_multiweapon":
            if pf == 0:
                pc.select_weapon_by_id(ue.FrontierWeaponId.WINCHESTER)
                pc.enter_plaza_challenge()
                state["fire_cd"] = 0.25
                return
            cleared = int(pc.get_challenge_cleared())
            if cleared >= 3:
                state["checks"]["imported_weapons_hit_birds"] = True
                state["metrics"]["combat_cleared_with_new_guns"] = cleared
                set_phase("jumpshot_regression")
                return
            if cleared == 1 and pc.get_equipped_weapon_id() != ue.FrontierWeaponId.RAIL_RIFLE:
                pc.select_weapon_by_id(ue.FrontierWeaponId.RAIL_RIFLE)
            elif cleared == 2 and pc.get_equipped_weapon_id() != ue.FrontierWeaponId.PLUNGER_DETONATOR:
                pc.select_weapon_by_id(ue.FrontierWeaponId.PLUNGER_DETONATOR)

            state["fire_cd"] -= dt
            if state["fire_cd"] <= 0.0:
                if pc.aim_at_first_active_drone() and pc.fire_weapon_shot():
                    state["fire_cd"] = 0.78
            if state["t"] > 14.0:
                state["checks"]["imported_weapons_hit_birds"] = False
                state["errors"].append(f"Combat check only cleared {cleared}/3 birds")
                set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                pc.enter_plaza_roam()
                pc.select_knife_skin_by_id(ue.FrontierKnifeSkinId.KATANA)
                state["jumpshot_start_loc"] = char.get_actor_location()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            vt = pc.get_view_target()
            poseable = vt.get_component_by_class(ue.PoseableMeshComponent) if vt else None
            bones = int(poseable.get_num_bones()) if poseable else 0
            state["checks"]["key4_jumpshot_active_from_new_weapon"] = (
                bool(pc.is_jump_shot_active())
                and vt is not None
                and vt != char
                and bones >= 16
            )
            state["metrics"]["jumpshot_bones"] = bones
            request_shot(pc, "10_P1_Key4_JumpShot")
            set_phase("jumpshot_finish")

        elif phase == "jumpshot_finish":
            if state["t"] < 4.4:
                return
            loc_after = char.get_actor_location()
            loc_dist = (loc_after - state["jumpshot_start_loc"]).length()
            state["checks"]["key4_jumpshot_returned_cleanly"] = (
                (not bool(pc.is_jump_shot_active()))
                and pc.get_view_target() == char
                and loc_dist < 2.0
                and pc.get_equipped_weapon_id() == ue.FrontierWeaponId.KNIFE
            )
            pc.select_weapon_by_id(ue.FrontierWeaponId.AWM)
            all_ok = all(state["checks"].values()) and len(state["checks"]) >= 7
            finish(all_ok, "Phase 1 Arsenal & Gesture PIE verification complete" if all_ok else "Some Phase 1 checks failed")

    except Exception:
        finish(False, traceback.format_exc())


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
