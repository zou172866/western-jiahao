"""Sequential GRAND full-regression runner for Frontier UE 5.9.
Runs ALL 17 PIE verification suites (Stages 1-5, Phases 1-3, Opt Rounds 1-5 & 7-11)
plus standalone -JiahaoShotCheck (18 total suites), clearing each report JSON before execution."""
import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(r"E:\kong\kairos-fps-western\unreal18\Frontier")
UE_CMD = Path(r"D:\ue\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
UE_GUI = Path(r"D:\ue\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe")
UPROJECT = ROOT / "Frontier.uproject"
SAVED = ROOT / "Saved" / "Plaza"

SUITES = [
    ("stage1", "test_stage1.py", "stage1_report.json"),
    ("stage2_3", "test_stage2_3.py", "stage2_3_report.json"),
    ("stage4_jiahao", "test_stage4_jiahao.py", "stage4_report.json"),
    ("stage5_atlas", "test_stage5_atlas.py", "stage5_report.json"),
    ("phase1_arsenal", "test_phase1_arsenal.py", "phase1_arsenal_report.json"),
    ("phase2_props", "test_phase2_props.py", "phase2_props_report.json"),
    ("phase3_enemies", "test_phase3_enemies.py", "phase3_enemies_report.json"),
    ("opt_r1_vfx", "test_opt_round1_vfx.py", "opt_round1_vfx_report.json"),
    ("opt_r2_combat", "test_opt_round2_combat.py", "opt_round2_combat_report.json"),
    ("opt_r3_move", "test_opt_round3_movement.py", "opt_round3_movement_report.json"),
    ("opt_r4_feel", "test_opt_round4_feel.py", "opt_round4_feel_report.json"),
    ("opt_r5_atmos", "test_opt_round5_atmosphere.py", "opt_round5_atmosphere_report.json"),
    ("opt_r7_hud", "test_opt_round7_hud.py", "opt_round7_hud_report.json"),
    ("opt_r8_polish", "test_opt_round8_polish.py", "opt_round8_polish_report.json"),
    ("opt_r9_barrels", "test_opt_round9_barrels.py", "opt_round9_barrels_report.json"),
    ("opt_r10_juice", "test_opt_round10_ai_juice.py", "opt_round10_ai_juice_report.json"),
    ("opt_r11_pickup", "test_opt_round11_pickups.py", "opt_round11_pickups_report.json"),
    ("opt_r14_combat", "test_opt_round14_combat_polish.py", "opt_round14_combat_polish_report.json"),
    ("opt_r15_killfeed", "test_opt_round15_killfeed_boss.py", "opt_round15_killfeed_boss_report.json"),
    ("opt_r16_soak", "test_opt_round16_quality_soak.py", "opt_round16_quality_soak_report.json"),
    ("opt_r17_audio", "test_opt_round17_audio_shrine.py", "opt_round17_audio_shrine_report.json"),
    ("opt_r18_menu", "test_opt_round18_menu_settings.py", "opt_round18_menu_settings_report.json"),
    ("opt_r19_prop_vfx", "test_opt_round19_prop_vfx_kinesthetics.py", "opt_round19_prop_vfx_report.json"),
    ("opt_r20_telegraph", "test_opt_round20_telegraph_readability.py", "opt_round20_telegraph_report.json"),
    ("opt_r21_sprint", "test_opt_round21_sprint_pace.py", "opt_round21_sprint_pace_report.json"),
    ("opt_r22_melee", "test_opt_round22_heavy_melee.py", "opt_round22_heavy_melee_report.json"),
    ("opt_r23_weapons", "test_opt_round23_weapon_signature.py", "opt_round23_weapon_signature_report.json"),
    ("opt_r24_atlas", "test_opt_round24_atlas_scatter.py", "opt_round24_atlas_scatter_report.json"),
    ("opt_r25_combat", "test_opt_round25_combat_feel.py", "opt_round25_combat_feel_report.json"),
    ("opt_r26_hud", "test_opt_round26_hud_portrait.py", "opt_round26_hud_portrait_report.json"),
    ("opt_r27_perf", "test_opt_round27_polish_perf.py", "opt_round27_polish_perf_report.json"),
    ("opt_r28_deflect", "test_opt_round28_deflect_dodge.py", "opt_round28_deflect_dodge_report.json"),
    ("opt_r29_air", "test_opt_round29_air_scope_speed.py", "opt_round29_air_scope_speed_report.json"),
    ("opt_r30_rank", "test_opt_round30_rank_combo.py", "opt_round30_rank_combo_report.json"),
    ("opt_r31_audio_knife", "test_opt_round31_real_audio_knife_draw.py", "opt_round31_audio_knife_report.json"),
    ("opt_r32_hitsfx_walk", "test_opt_round32_hitsfx_enemy_walk.py", "opt_round32_hitsfx_walk_report.json"),
]


def main():
    results = []
    all_ok = True

    for name, script, report_name in SUITES:
        report_file = SAVED / report_name
        if report_file.exists():
            report_file.unlink()
        t0 = time.monotonic()
        cmd = [
            str(UE_CMD),
            str(UPROJECT),
            f"-ExecutePythonScript={ROOT / 'Build' / script}",
            "-unattended",
            "-NoP4",
            "-NoSplash",
            "-NoSound",
            "-NoLiveCoding",
            "-NoAutoSave",
            "-ResX=1280",
            "-ResY=720",
        ]
        proc = subprocess.run(cmd, cwd=str(ROOT), capture_output=True, text=True, timeout=240)
        elapsed = round(time.monotonic() - t0, 1)
        data = None
        if report_file.exists():
            try:
                data = json.loads(report_file.read_text(encoding="utf-8"))
            except Exception as exc:
                data = {"success": False, "summary": f"Invalid JSON: {exc}"}
        passed = bool(proc.returncode == 0 and data and data.get("success") is True)
        if not passed:
            all_ok = False
        entry = {
            "suite": name,
            "passed": passed,
            "exit_code": proc.returncode,
            "elapsed_sec": elapsed,
            "summary": (data or {}).get("summary", "No report written"),
            "failed_checks": [k for k, v in (data or {}).get("checks", {}).items() if not v],
        }
        results.append(entry)
        print(f"[{'PASS' if passed else 'FAIL'}] {name:16s} ({elapsed:5.1f}s) -> {entry['summary']}"
              + (f" failed={entry['failed_checks']}" if entry['failed_checks'] else ""), flush=True)

    t0 = time.monotonic()
    shot_cmd = [
        str(UE_GUI),
        str(UPROJECT),
        "/Game/SaintCity/Maps/L_CopperSun",
        "-game",
        "-windowed",
        "-ResX=1280",
        "-ResY=720",
        "-unattended",
        "-NoSplash",
        "-NoSound",
        "-NoLiveCoding",
        "-NoP4",
        "-JiahaoShotCheck",
        "-log=ShotCheckGrandRegression.log",
    ]
    shot_proc = subprocess.run(shot_cmd, cwd=str(ROOT), timeout=180)
    shot_elapsed = round(time.monotonic() - t0, 1)
    shot_ok = (shot_proc.returncode == 0)
    if not shot_ok:
        all_ok = False
    results.append({
        "suite": "standalone_jiahao",
        "passed": shot_ok,
        "exit_code": shot_proc.returncode,
        "elapsed_sec": shot_elapsed,
        "summary": "Standalone -JiahaoShotCheck passed" if shot_ok else "Standalone -JiahaoShotCheck failed",
        "failed_checks": [],
    })
    print(f"[{'PASS' if shot_ok else 'FAIL'}] {'standalone_jiahao':16s} ({shot_elapsed:5.1f}s)", flush=True)

    summary_path = SAVED / "full_regression_summary.json"
    summary_path.write_text(json.dumps({"all_passed": all_ok, "passed_count": sum(1 for r in results if r["passed"]), "total_count": len(results), "results": results}, indent=2, ensure_ascii=False), encoding="utf-8")
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
