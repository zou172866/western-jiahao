"""Optimization Round 19 PIE automated verification:
- Interacting with Plaza Props (LootChest + JumpPad) spawns color-coded 3D ShockwaveRing & ImpactSpark VFX (GetPropVfxSpawnedCount() >= 2)
- Frontier Slide surges camera FOV above DefaultFovDeg (76.0 -> >=78.5 deg)
- JumpPad launch & touchdown triggers Landing Weapon Dip (GetLandDipAlpha() > 0.15)
- Key-4 Jiahao 6-second JumpShot regression."""
from pathlib import Path
import json
import math
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "OptR19Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "opt_round19_prop_vfx_report.json"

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
    "peak_slide_fov": 0.0,
    "peak_land_dip": 0.0,
    "was_airborne": False,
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
    ue.log("OPT_R19_PROP_VFX_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}, ensure_ascii=False))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("OPT_R19_PHASE " + name)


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
    pm = pc.get_prop_manager()
    if not pm:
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
            pc.enter_plaza_roam()
            chest = pm.find_prop_by_kind(ue.FrontierPropKind.LOOT_CHEST)
            if chest:
                cloc = chest.get_actor_location()
                cfwd = chest.get_actor_forward_vector()
                char.snap_to_ground_and_reset(
                    ue.Vector(cloc.x + cfwd.x * 190.0, cloc.y + cfwd.y * 190.0, cloc.z + 80.0),
                    ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                )
                look_at(pc, char, cloc + ue.Vector(0.0, 0.0, 48.0))
            set_phase("chest_vfx")

        elif phase == "chest_vfx":
            chest = pm.find_prop_by_kind(ue.FrontierPropKind.LOOT_CHEST)
            if chest:
                look_at(pc, char, chest.get_actor_location() + ue.Vector(0.0, 0.0, 48.0))
            if state["t"] < 0.25:
                return
            vfx_before = int(pm.get_prop_vfx_spawned_count())
            ok = bool(pc.trigger_plaza_interact())
            vfx_after = int(pm.get_prop_vfx_spawned_count())
            state["metrics"]["chest_vfx_delta"] = vfx_after - vfx_before
            state["checks"]["chest_burst_vfx_spawned"] = bool(ok and (vfx_after - vfx_before) >= 1)
            request_shot(pc, "01_OptR19_LootChestVfxBurst")
            set_phase("slide_fov")

        elif phase == "slide_fov":
            if pf == 0:
                char.reset_to_street_spawn()
                char.set_sprinting(True)
                char.trigger_frontier_slide()
                return
            fov = float(char.get_active_fov_deg())
            if fov > state["peak_slide_fov"]:
                state["peak_slide_fov"] = fov
            if state["t"] >= 0.35:
                char.set_sprinting(False)
                state["metrics"]["peak_slide_fov_deg"] = round(state["peak_slide_fov"], 2)
                state["checks"]["slide_fov_surge_active"] = (state["peak_slide_fov"] >= 78.5)
                set_phase("jumppad_land_dip")

        elif phase == "jumppad_land_dip":
            if pf == 0:
                pad = pm.find_prop_by_kind(ue.FrontierPropKind.JUMP_PAD)
                if pad:
                    ploc = pad.get_actor_location()
                    char.snap_to_ground_and_reset(
                        ue.Vector(ploc.x, ploc.y, ploc.z + 40.0),
                        ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0),
                    )
                state["was_airborne"] = False
                return
            if not char.is_grounded_on_floor():
                state["was_airborne"] = True
            dip = float(char.get_land_dip_alpha())
            if dip > state["peak_land_dip"]:
                state["peak_land_dip"] = dip
            if (state["was_airborne"] and char.is_grounded_on_floor() and state["peak_land_dip"] > 0.15) or state["t"] > 3.2:
                state["metrics"]["peak_land_dip_alpha"] = round(state["peak_land_dip"], 3)
                state["metrics"]["total_prop_vfx"] = int(pm.get_prop_vfx_spawned_count())
                state["checks"]["jumppad_vfx_spawned"] = (int(pm.get_prop_vfx_spawned_count()) >= 2)
                state["checks"]["landing_weapon_dip_triggered"] = (state["peak_land_dip"] > 0.15)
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
            finish(all_ok, "Opt Round 19 Prop Burst VFX, Slide FOV Surge & Landing Weapon Dip verified" if all_ok else "Some Round 19 checks failed")

    except Exception as exc:
        state["errors"].append(traceback.format_exc())
        finish(False, f"Exception: {exc}")


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
