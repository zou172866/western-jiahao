"""Phase 2 PIE automated verification:
- Outer-plaza interactive props (JumpPad, LootChest, SupplyCrate, SlotMachine, UpgradeForge,
  ShrineBlood, ShrineMountain, VaultPortal, and 4 GrappleAnchors) loaded & floor-snapped
- Fixed Thumbs-Down (倒赞) visual framing check
- JumpPad vertical launch (>220 cm rise)
- GrappleAnchor crosshair lock [Q] & zip pull (>320 cm displacement)
- [E] interaction prompts, toasts, and feedback across all 7 ground interactables
- Atlas F7 hide/restore isolation
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "Phase2Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "phase2_props_report.json"

level_sub = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed_sub = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)

INTERACT_CASES = [
    ("LootChest", ue.FrontierPropKind.LOOT_CHEST, "05_P2_LootChest_Open"),
    ("SupplyCrate", ue.FrontierPropKind.SUPPLY_CRATE, None),
    ("SlotMachine", ue.FrontierPropKind.SLOT_MACHINE, "06_P2_SlotMachine"),
    ("UpgradeForge", ue.FrontierPropKind.UPGRADE_FORGE, None),
    ("ShrineBlood", ue.FrontierPropKind.SHRINE_BLOOD, "07_P2_ShrineBlood"),
    ("ShrineMountain", ue.FrontierPropKind.SHRINE_MOUNTAIN, None),
    ("VaultPortal", ue.FrontierPropKind.VAULT_PORTAL, None),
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
    "metrics": {"interactions": {}},
    "errors": [],
    "pad_base_z": 0.0,
    "pad_peak_z": -9999.0,
    "grapple_start_loc": None,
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
    ue.log("PHASE2_PROPS_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("PHASE2_PHASE " + name)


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
        pm = pc.get_prop_manager()

        if phase == "boot":
            if state["t"] < 0.5:
                return
            pc.enter_plaza_roam()
            count = int(pm.get_spawned_prop_count()) if pm else 0
            all_loaded = bool(pm.are_all_props_loaded()) if pm else False
            max_gap = float(pm.get_max_ground_floor_gap_cm()) if pm else 999.0
            state["metrics"]["prop_count"] = count
            state["metrics"]["max_floor_gap_cm"] = round(max_gap, 2)
            state["checks"]["all_props_spawned_and_grounded"] = (count >= 13 and all_loaded and max_gap < 5.0)
            set_phase("thumbs_down_recheck")

        elif phase == "thumbs_down_recheck":
            if pf == 0:
                pc.trigger_thumbs_down_gesture()
                return
            if state["t"] < 0.72:
                return
            request_shot(pc, "00_P2_ThumbsDown_Fixed")
            set_phase("bay_overviews")

        elif phase == "bay_overviews":
            if pf == 0:
                char.cancel_hand_gesture()
                char.snap_to_ground_and_reset(ue.Vector(-1420.0, -420.0, 120.0), ue.Rotator(pitch=0.0, yaw=-26.0, roll=0.0))
                return
            if state["t"] < 0.28:
                return
            if pf < 1000:
                request_shot(pc, "01_P2_WestBay")
                state["pf"] = 1000
                state["t"] = 0.0
                return
            if pf == 1001:
                char.snap_to_ground_and_reset(ue.Vector(-1180.0, 480.0, 120.0), ue.Rotator(pitch=0.0, yaw=36.0, roll=0.0))
                return
            if state["t"] < 0.28:
                return
            request_shot(pc, "02_P2_EastShrines")
            set_phase("test_jump_pad")

        elif phase == "test_jump_pad":
            pad = pm.find_prop_by_kind(ue.FrontierPropKind.JUMP_PAD)
            if pf == 0:
                loc = pad.get_actor_location()
                state["pad_base_z"] = float(loc.z)
                state["pad_peak_z"] = float(loc.z)
                char.snap_to_ground_and_reset(ue.Vector(loc.x, loc.y, loc.z + 40.0), ue.Rotator(pitch=0.0, yaw=20.0, roll=0.0))
                return
            cur_z = float(char.get_actor_location().z)
            if cur_z > state["pad_peak_z"]:
                state["pad_peak_z"] = cur_z
            if state["t"] > 0.35 and pf < 1000:
                request_shot(pc, "03_P2_JumpPad_Airborne")
                state["pf"] = 1000
            if state["t"] > 0.65:
                rise = state["pad_peak_z"] - (state["pad_base_z"] + 91.0)
                launches = int(pm.get_jump_pad_launch_count())
                state["metrics"]["jump_pad_rise_cm"] = round(rise, 1)
                state["metrics"]["jump_pad_launches"] = launches
                state["checks"]["jump_pad_launch"] = (launches >= 1 and rise > 220.0)
                set_phase("test_grapple")

        elif phase == "test_grapple":
            anchor = pm.find_prop_by_kind(ue.FrontierPropKind.GRAPPLE_ANCHOR)
            aloc = anchor.get_actor_location()
            if pf == 0:
                char.snap_to_ground_and_reset(ue.Vector(aloc.x - 950.0, aloc.y + 420.0, 120.0), ue.Rotator(0.0, 0.0, 0.0))
                look_at(pc, char, aloc)
                state["grapple_start_loc"] = char.get_actor_location()
                return
            if pf < 1000:
                look_at(pc, char, aloc)
                if state["t"] < 0.25:
                    return
                locked = bool(pm.has_grapple_lock())
                state["metrics"]["grapple_locked"] = locked
                request_shot(pc, "04_P2_GrappleLock")
                grappled = bool(pc.trigger_plaza_grapple())
                state["metrics"]["grapple_triggered"] = grappled
                state["pf"] = 1000
                state["t"] = 0.0
                return
            if state["t"] > 0.55:
                dist_moved = (char.get_actor_location() - state["grapple_start_loc"]).length()
                uses = int(pm.get_grapple_use_count())
                state["metrics"]["grapple_displacement_cm"] = round(float(dist_moved), 1)
                state["checks"]["grapple_lock_and_pull"] = (
                    bool(state["metrics"].get("grapple_locked", False))
                    and bool(state["metrics"].get("grapple_triggered", False))
                    and uses >= 1
                    and dist_moved > 320.0
                )
                set_phase("test_interactables")

        elif phase == "test_interactables":
            if state["idx"] >= len(INTERACT_CASES):
                all_int = all(v.get("ok", False) for v in state["metrics"]["interactions"].values())
                state["checks"]["all_7_ground_props_interactive"] = (all_int and len(state["metrics"]["interactions"]) == len(INTERACT_CASES))
                set_phase("test_atlas_isolation")
                return

            label, kind, shot_name = INTERACT_CASES[state["idx"]]
            prop = pm.find_prop_by_kind(kind)
            ploc = prop.get_actor_location()
            if pf == 0:
                fwd = prop.get_actor_forward_vector()
                stand = ue.Vector(ploc.x + fwd.x * 220.0, ploc.y + fwd.y * 220.0, ploc.z + 80.0)
                if kind == ue.FrontierPropKind.VAULT_PORTAL:
                    stand = ue.Vector(ploc.x - 240.0, ploc.y + 180.0, ploc.z + 80.0)
                char.snap_to_ground_and_reset(stand, ue.Rotator(0.0, 0.0, 0.0))
                look_at(pc, char, ploc + ue.Vector(0.0, 0.0, 80.0))
                return
            if state["t"] < 0.20:
                look_at(pc, char, ploc + ue.Vector(0.0, 0.0, 80.0))
                return
            prompt = str(pc.get_prop_interact_prompt())
            interacted = bool(pc.trigger_plaza_interact())
            toast = str(pc.get_prop_toast_text())
            ok = (len(prompt) > 0 and interacted and len(toast) > 0)
            state["metrics"]["interactions"][label] = {
                "ok": ok,
                "prompt": prompt,
                "toast": toast,
                "prop_z": round(float(ploc.z), 1),
            }
            if not ok:
                state["errors"].append(f"Interact failed {label}: prompt='{prompt}' interacted={interacted} toast='{toast}'")
            if shot_name:
                request_shot(pc, shot_name)
            state["idx"] += 1
            state["pf"] = 0
            state["t"] = 0.0

        elif phase == "test_atlas_isolation":
            if pf == 0:
                pc.enter_main_menu()
                pc.open_atlas_browser()
                return
            if state["t"] < 0.25:
                return
            chest = pm.find_prop_by_kind(ue.FrontierPropKind.LOOT_CHEST)
            hidden_in_atlas = bool(chest.is_prop_hidden()) if chest else False
            pc.close_atlas_browser()
            visible_after = (not bool(chest.is_prop_hidden())) if chest else False
            state["checks"]["atlas_hide_restore"] = hidden_in_atlas and visible_after
            set_phase("jumpshot_regression")

        elif phase == "jumpshot_regression":
            if pf == 0:
                pc.enter_plaza_roam()
                state["jumpshot_start_loc"] = char.get_actor_location()
                pc.play_jump_shot()
                return
            if state["t"] < 2.2:
                return
            vt = pc.get_view_target()
            poseable = vt.get_component_by_class(ue.PoseableMeshComponent) if vt else None
            bones = int(poseable.get_num_bones()) if poseable else 0
            state["checks"]["key4_jumpshot_active"] = (bool(pc.is_jump_shot_active()) and vt != char and bones >= 16)
            set_phase("jumpshot_finish")

        elif phase == "jumpshot_finish":
            if state["t"] < 4.4:
                return
            loc_dist = (char.get_actor_location() - state["jumpshot_start_loc"]).length()
            state["checks"]["key4_jumpshot_returned"] = ((not bool(pc.is_jump_shot_active())) and pc.get_view_target() == char and loc_dist < 2.0)
            all_ok = all(state["checks"].values()) and len(state["checks"]) >= 7
            finish(all_ok, "Phase 2 Interactive Props PIE verification complete" if all_ok else "Some Phase 2 checks failed")

    except Exception:
        finish(False, traceback.format_exc())


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
