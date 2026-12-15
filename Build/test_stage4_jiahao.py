"""Stage 4 PIE verification: Jiahao 3D Portrait Studio (F6), 4 framings,
head-neck-shoulder & upright proportions inspection, travel kit toggle, artwork comparison,
and non-destructive round-trip from an active Challenge run."""
from pathlib import Path
import json
import time
import traceback
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
saved = root / "Saved" / "Plaza"
screens = saved / "Stage4Screens"
screens.mkdir(parents=True, exist_ok=True)
report_path = saved / "stage4_report.json"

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
    ue.log("STAGE4_VERIFY " + json.dumps({"success": ok, "summary": summary, "checks": state["checks"]}))
    state["done"] = True
    if ed_sub.get_game_world():
        level_sub.editor_request_end_play()


def set_phase(name):
    state["phase"] = name
    state["pf"] = 0
    state["t"] = 0.0
    ue.log("STAGE4_PHASE " + name)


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
        if time.monotonic() - state["start"] > 110:
            return finish(False, f"Timeout during phase {state['phase']}")

        game = ed_sub.get_game_world()
        if not game:
            return
        pc = ue.GameplayStatics.get_player_controller(game, 0)
        if not pc:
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
            if state["t"] < 0.65:
                return
            request_shot(pc, "01_S4_MenuEntry")
            set_phase("open_studio_bust")

        elif phase == "open_studio_bust":
            if pf == 0:
                pc.open_portrait_studio()
                return
            if state["t"] < 0.85:
                return
            state["checks"]["studio_opened"] = (pc.get_play_mode() == ue.FrontierPlayMode.PORTRAIT_STUDIO)
            request_shot(pc, "02_S4_Bust_Default")
            set_phase("preset_closeup")

        elif phase == "preset_closeup":
            if pf == 0:
                pc.execute_portrait_action("0")
                return
            if state["t"] < 0.75:
                return
            request_shot(pc, "03_S4_Closeup_Face")
            set_phase("preset_full")

        elif phase == "preset_full":
            if pf == 0:
                pc.execute_portrait_action("2")
                return
            if state["t"] < 0.75:
                return
            request_shot(pc, "04_S4_FullBody_Standing")
            set_phase("preset_back_kit")

        elif phase == "preset_back_kit":
            if pf == 0:
                pc.execute_portrait_action("kit")
                pc.execute_portrait_action("3")
                return
            if state["t"] < 0.85:
                return
            request_shot(pc, "05_S4_Back_KitOn")
            set_phase("reference_art")

        elif phase == "reference_art":
            if pf == 0:
                pc.execute_portrait_action("art")
                return
            if state["t"] < 0.35:
                return
            request_shot(pc, "06_S4_ReferenceArt")
            set_phase("roundtrip_challenge")

        elif phase == "roundtrip_challenge":
            if pf == 0:
                # Esc out of art -> then Esc out of studio back to MainMenu
                pc.toggle_pause()
                pc.toggle_pause()
                state["checks"]["returned_to_menu"] = (pc.get_play_mode() == ue.FrontierPlayMode.MAIN_MENU)
                # Start Challenge, wait 0.5s, open F6 for 1.0s, verify elapsed clock freezes while in F6, then close F6
                pc.enter_plaza_challenge()
                state["rt_step"] = "wait_run"
                state["rt_t"] = 0.0
                return
            state["rt_t"] += dt
            if state["rt_step"] == "wait_run" and state["rt_t"] >= 0.45:
                state["elapsed_before_f6"] = float(pc.get_challenge_elapsed_sec())
                pc.open_portrait_studio()
                state["rt_step"] = "inside_f6"
                state["rt_t"] = 0.0
            elif state["rt_step"] == "inside_f6" and state["rt_t"] >= 0.75:
                elapsed_during = float(pc.get_challenge_elapsed_sec())
                pc.close_portrait_studio()
                state["metrics"]["challenge_clock_freeze"] = {
                    "before": round(state["elapsed_before_f6"], 3),
                    "during": round(elapsed_during, 3),
                }
                state["checks"]["challenge_preserved_across_f6"] = (
                    abs(elapsed_during - state["elapsed_before_f6"]) < 0.05
                    and pc.get_play_mode() == ue.FrontierPlayMode.CHALLENGE
                )
                set_phase("complete")

        elif phase == "complete":
            all_ok = all(state["checks"].values()) and len(state["checks"]) >= 3
            finish(all_ok, "Stage 4 Jiahao 3D Studio verification complete" if all_ok else "Some Stage 4 checks failed")

    except Exception:
        finish(False, traceback.format_exc())


assert level_sub.load_level("/Game/SaintCity/Maps/L_CopperSun")
level_sub.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = ue.register_slate_post_tick_callback(tick)
