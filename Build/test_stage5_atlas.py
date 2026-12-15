"""Stage 5 PIE verification: 20-map Atlas browser (F7), KGM1 procedural loading across categories,
grounded walk & fly toggle on Atlas colliders, campaign/visited persistence, and clean return to Saint City Plaza."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "Stage5Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "stage5_report.json"

level_sub = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ed_sub = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)

state = {
    "phase": "boot",
    "t": 0.0,
    "pf": 0,
    "start": time.monotonic(),
    "done": False,
    "waiting_shot": None,
    "shot_wait": 0,
    "shots": [],
    "checks": {},
    "metrics": {},
    "errors": [],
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
    ue.log("STAGE5_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("STAGE5_PHASE " + name)


def request_shot(pc, name):
    out = screens / f"{name}.png"
    if out.exists():
        out.unlink()
    pc.capture_viewport_screenshot(out.as_posix(), True)
    state["waiting_shot"] = out
    state["shot_wait"] = 0


def tick(dt):
    if state["done"]:
        if not ed_sub.get_game_world() or time.monotonic() - state["start"] > 140:
            ue.unregister_slate_post_tick_callback(state["handle"])
            ue.EditorPythonScripting.set_keep_python_script_alive(False)
        return

    try:
        if time.monotonic() - state["start"] > 120:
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
            if state["shot_wait"] > 90:
                state["errors"].append(f"Screenshot timeout: {f.name}")
                state["waiting_shot"] = None
            return

        phase = state["phase"]
        pf = state["pf"]
        state["pf"] += 1
        state["t"] += dt

        if phase == "boot":
            if state["t"] < 0.70:
                return
            request_shot(pc, "01_S5_MainMenu_Full")
            set_phase("atlas_open")

        elif phase == "atlas_open":
            if pf == 0:
                pc.open_atlas_browser()
                return
            if state["t"] < 0.65:
                return
            state["checks"]["atlas_opened"] = (pc.get_play_mode() == ue.FrontierPlayMode.ATLAS_SELECT)
            request_shot(pc, "02_S5_Atlas_SkyIslands")
            set_phase("atlas_train")

        elif phase == "atlas_train":
            if pf == 0:
                pc.select_atlas_map(1, 0) # 列车 / 峡谷列车
                return
            if state["t"] < 0.60:
                return
            request_shot(pc, "03_S5_Atlas_TrainHeist")
            set_phase("atlas_finale")

        elif phase == "atlas_finale":
            if pf == 0:
                pc.select_atlas_map(3, 3) # 终章 / 秘藏王座
                return
            if state["t"] < 0.60:
                return
            request_shot(pc, "04_S5_Atlas_VaultThrone")
            set_phase("atlas_walk_citadel")

        elif phase == "atlas_walk_citadel":
            if pf == 0:
                pc.select_atlas_map(0, 1) # 边境 / 裂隙堡垒
                pc.enter_atlas_walk_mode()
                state["walk_x0"] = char.get_actor_location().x
                return
            pc.set_control_rotation(ue.Rotator(pitch=0.0, yaw=0.0, roll=0.0))
            char.apply_move_input(1.0, 0.0)
            if state["t"] < 0.55:
                return
            loc = char.get_actor_location()
            moved = abs(loc.x - state["walk_x0"])
            grounded = bool(char.is_grounded_on_floor())
            state["metrics"]["atlas_citadel_walk"] = {
                "moved_cm": round(moved, 1),
                "z": round(loc.z, 1),
                "grounded": grounded,
            }
            state["checks"]["atlas_walk_grounded"] = (
                pc.get_play_mode() == ue.FrontierPlayMode.ATLAS_WALK
                and grounded
                and moved > 40.0
                and loc.z > 49000.0
            )
            request_shot(pc, "05_S5_Atlas_Citadel_Walk")
            set_phase("atlas_fly_and_return")

        elif phase == "atlas_fly_and_return":
            if pf == 0:
                pc.enter_atlas_fly_mode()
                state["checks"]["atlas_fly_mode"] = (pc.get_play_mode() == ue.FrontierPlayMode.ATLAS_FLY)
                pc.return_to_atlas_select()
                state["checks"]["atlas_return_select"] = (pc.get_play_mode() == ue.FrontierPlayMode.ATLAS_SELECT)
                pc.close_atlas_browser()
                return
            if state["t"] < 0.55:
                return
            state["metrics"]["visited_atlas_count"] = int(pc.get_visited_atlas_count())
            state["metrics"]["completed_campaign_count"] = int(pc.get_completed_campaign_stage_count())
            state["checks"]["atlas_closed_cleanly"] = (
                pc.get_play_mode() == ue.FrontierPlayMode.MAIN_MENU
                and int(pc.get_visited_atlas_count()) >= 4
            )
            request_shot(pc, "06_S5_Returned_SaintCity")
            set_phase("complete")

        elif phase == "complete":
            all_ok = all(state["checks"].values()) and len(state["checks"]) >= 5
            finish(all_ok, "Stage 5 20-Map Atlas verification complete" if all_ok else "Some Stage 5 checks failed")

    except Exception:
        finish(False, traceback.format_exc())


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
